// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "font_repository.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <system_error>

#include "base/json.h"
#include "base/paths.h"
#include "base/process.h"
#include "base/settings.h"
#include "base/url.h"
#include "ui/application.h"

#include "font_installer.h"

namespace fs = std::filesystem;
namespace json = cutefish::base::json;

namespace fm {

namespace {

std::string configPath()
{
    return cutefish::base::paths::cutefishConfig("font-manager");
}

std::string cacheDirectory()
{
    return cutefish::base::paths::cacheHome() + "/cutefish-font-manager/repos";
}

std::string sanitizeName(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_')
            out += char(c);
        else
            out += '_';
    }
    return out.empty() ? std::string("item") : out;
}

bool hasFontExt(const std::string& path)
{
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".otc";
}

bool hasZipExt(const std::string& path)
{
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".zip";
}

void runCurl(const std::vector<std::string>& args,
             std::function<void(bool ok, const std::string& stdoutData, const std::string& error)> done)
{
    auto* loop = &cutefish::ui::Application::instance()->loop();
    auto proc = std::make_shared<cutefish::base::Process>(loop);
    auto out = std::make_shared<std::string>();
    auto err = std::make_shared<std::string>();

    proc->onStandardOutput = [out](std::string_view chunk) {
        if (out->size() < 16 * 1024 * 1024)
            out->append(chunk);
    };
    proc->onStandardError = [err](std::string_view chunk) {
        if (err->size() < 4096)
            err->append(chunk);
    };
    proc->onFinished = [proc, out, err, done = std::move(done)](int exitCode, bool crashed) {
        const bool ok = !crashed && exitCode == 0;
        std::string errorMsg = *err;
        while (!errorMsg.empty() && (errorMsg.back() == '\n' || errorMsg.back() == '\r'))
            errorMsg.pop_back();
        if (!ok && errorMsg.empty())
            errorMsg = crashed ? "Download process was interrupted." : "Request failed (exit " + std::to_string(exitCode) + ").";
        done(ok, *out, errorMsg);
    };

    if (!proc->start("curl", args)) {
        done(false, {}, "Cannot start curl. Please install curl.");
    }
}

void parseGoogleFontsMetadata(const std::string& body, RepoFetchResult& result)
{
    // Google Fonts metadata sometimes starts with ")]}'\n" XSSI prefix.
    std::string_view view(body);
    if (view.starts_with(")]}'")) {
        const size_t nl = view.find('\n');
        if (nl != std::string_view::npos)
            view.remove_prefix(nl + 1);
    }
    const auto parsed = json::Value::parse(view);
    if (!parsed || !parsed->isObject()) {
        result.error = "Invalid JSON from Google Fonts.";
        return;
    }
    const json::Value& list = (*parsed)["familyMetadataList"];
    if (!list.isArray()) {
        result.error = "Missing familyMetadataList in Google Fonts metadata.";
        return;
    }

    for (size_t i = 0; i < list.size(); ++i) {
        const json::Value& entry = list[i];
        const std::string family = entry["family"].toString();
        if (family.empty())
            continue;
        RepoFontItem item;
        item.id = family;
        item.name = family;
        item.category = entry["category"].toString("Sans Serif");
        const json::Value& fontsObj = entry["fonts"];
        const size_t variants = fontsObj.size();
        item.detail = variants > 0 ? std::to_string(variants) + (variants == 1 ? " style" : " styles") : "Google Fonts";
        item.urls.push_back("https://fonts.google.com/download?family=" + cutefish::base::url::percentEncoded(family));

        // Build Google Fonts CSS2 URL for previewing a single weight/style.
        std::string cssFamily = cutefish::base::url::percentEncoded(family);
        if (fontsObj.isObject() && !fontsObj.contains("400") && !fontsObj.toObject().empty()) {
            std::string chosenKey;
            for (const char* preferred : {"300", "500", "600", "700", "400i"}) {
                if (fontsObj.contains(preferred)) {
                    chosenKey = preferred;
                    break;
                }
            }
            if (chosenKey.empty())
                chosenKey = fontsObj.toObject().front().first;

            if (!chosenKey.empty()) {
                if (chosenKey.back() == 'i' && chosenKey.size() > 1) {
                    cssFamily += ":ital,wght@1," + chosenKey.substr(0, chosenKey.size() - 1);
                } else {
                    cssFamily += ":wght@" + chosenKey;
                }
            }
        }
        item.previewUrl = "https://fonts.googleapis.com/css2?family=" + cssFamily;
        item.isArchive = true;
        result.items.push_back(std::move(item));
    }
    result.ok = true;
}

void parseGitHubReleaseAndTree(const std::string& spec,
                               const std::string& releaseBody,
                               const std::string& treeBody,
                               RepoFetchResult& result)
{
    // 1. Check latest release assets (.zip or font files).
    if (const auto rel = json::Value::parse(releaseBody); rel && rel->isObject()) {
        const std::string tag = (*rel)["tag_name"].toString();
        const json::Value& assets = (*rel)["assets"];
        if (assets.isArray()) {
            for (size_t i = 0; i < assets.size(); ++i) {
                const json::Value& asset = assets[i];
                const std::string name = asset["name"].toString();
                const std::string url = asset["browser_download_url"].toString();
                if (url.empty())
                    continue;
                if (hasZipExt(name) || hasFontExt(name)) {
                    RepoFontItem item;
                    item.id = "release:" + name;
                    item.name = fs::path(name).stem().string();
                    item.category = "Release";
                    item.detail = tag.empty() ? name : tag + " • " + name;
                    item.urls.push_back(url);
                    item.isArchive = hasZipExt(name);
                    result.items.push_back(std::move(item));
                }
            }
        }
    }

    // 2. Also scan repository tree for font files grouped by parent folder (or root).
    if (const auto tree = json::Value::parse(treeBody); tree && tree->isObject()) {
        const json::Value& entries = (*tree)["tree"];
        if (entries.isArray()) {
            std::map<std::string, std::vector<std::string>> grouped;
            for (size_t i = 0; i < entries.size(); ++i) {
                const json::Value& e = entries[i];
                if (e["type"].toString() != "blob")
                    continue;
                const std::string path = e["path"].toString();
                if (!hasFontExt(path))
                    continue;
                std::string group = fs::path(path).parent_path().filename().string();
                if (group.empty())
                    group = fs::path(spec).filename().string();
                const std::string rawUrl = "https://raw.githubusercontent.com/" + spec + "/HEAD/" +
                                           cutefish::base::url::percentEncoded(path, "/");
                grouped[group].push_back(rawUrl);
            }
            for (auto& [group, urls] : grouped) {
                RepoFontItem item;
                item.id = "tree:" + group;
                item.name = group;
                item.category = "Repository";
                item.detail = std::to_string(urls.size()) + (urls.size() == 1 ? " font file" : " font files");
                if (!urls.empty())
                    item.previewUrl = urls.front();
                item.urls = std::move(urls);
                item.isArchive = false;
                result.items.push_back(std::move(item));
            }
        }
    }

    if (result.items.empty()) {
        result.error = "No font files or release archives found in " + spec + ".";
        result.ok = false;
    } else {
        result.ok = true;
    }
}

void downloadSequentially(std::shared_ptr<std::vector<std::string>> urls,
                          size_t index,
                          const std::string& destDir,
                          std::shared_ptr<std::vector<std::string>> savedFiles,
                          std::function<void(bool ok, const std::string& error)> done)
{
    if (index >= urls->size()) {
        done(true, {});
        return;
    }

    const std::string& url = (*urls)[index];
    std::string filename = fs::path(url).filename().string();
    const size_t q = filename.find('?');
    if (q != std::string::npos)
        filename.erase(q);
    if (filename.empty() || filename == "download")
        filename = "font_" + std::to_string(index) + ".zip";
    filename = cutefish::base::url::percentDecoded(filename);

    const std::string outPath = (fs::path(destDir) / filename).string();
    std::vector<std::string> args = {
        "-fsSL", "-L", "--max-time", "60",
        "-H", "User-Agent: CutefishFontManager/1.0",
        "-o", outPath,
        url
    };

    runCurl(args, [urls, index, destDir, outPath, savedFiles, done = std::move(done)](
                      bool ok, const std::string&, const std::string& error) mutable {
        if (!ok) {
            done(false, error);
            return;
        }
        savedFiles->push_back(outPath);
        downloadSequentially(urls, index + 1, destDir, savedFiles, std::move(done));
    });
}

} // namespace

std::vector<RepoSource> FontRepository::loadSources()
{
    std::vector<RepoSource> sources = {
        {"google-fonts", "Google Fonts", "google-fonts", RepoSource::Kind::GoogleFonts, true},
    };

    const cutefish::base::Settings settings(configPath());
    const std::string raw = settings.stringValue("Repositories/custom", {});
    if (!raw.empty()) {
        size_t start = 0;
        while (start < raw.size()) {
            const size_t comma = raw.find(',', start);
            const std::string spec = normalizeGitHubSpec(
                comma == std::string::npos ? raw.substr(start) : raw.substr(start, comma - start));
            if (!spec.empty()) {
                const std::string id = "gh:" + spec;
                const bool exists = std::any_of(sources.begin(), sources.end(),
                                                [&](const RepoSource& s) { return s.id == id; });
                if (!exists)
                    sources.push_back({id, spec, spec, RepoSource::Kind::GitHub, false});
            }
            if (comma == std::string::npos)
                break;
            start = comma + 1;
        }
    }
    return sources;
}

void FontRepository::saveCustomSources(const std::vector<RepoSource>& sources)
{
    std::string joined;
    for (const RepoSource& s : sources) {
        if (s.builtIn || s.kind != RepoSource::Kind::GitHub)
            continue;
        if (!joined.empty())
            joined += ',';
        joined += s.spec;
    }
    cutefish::base::Settings settings(configPath());
    settings.setValue("Repositories/custom", joined);
}

std::string FontRepository::normalizeGitHubSpec(const std::string& input)
{
    std::string s = input;
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '/'))
        s.pop_back();

    const std::string httpsPrefix = "https://github.com/";
    const std::string httpPrefix = "http://github.com/";
    if (s.rfind(httpsPrefix, 0) == 0)
        s = s.substr(httpsPrefix.size());
    else if (s.rfind(httpPrefix, 0) == 0)
        s = s.substr(httpPrefix.size());

    if (s.size() > 4 && s.substr(s.size() - 4) == ".git")
        s.erase(s.size() - 4);

    const size_t slash = s.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= s.size())
        return {};
    const std::string owner = s.substr(0, slash);
    const std::string repo = s.substr(slash + 1);
    if (repo.find('/') != std::string::npos) {
        const size_t second = repo.find('/');
        return owner + "/" + repo.substr(0, second);
    }
    return owner + "/" + repo;
}

void FontRepository::fetchCatalog(const RepoSource& source, std::function<void(RepoFetchResult)> done)
{
    if (source.kind == RepoSource::Kind::GoogleFonts) {
        runCurl({"-fsSL", "--max-time", "20", "-H", "User-Agent: CutefishFontManager/1.0",
                 "https://fonts.google.com/metadata/fonts"},
                [done = std::move(done)](bool ok, const std::string& out, const std::string& err) {
                    RepoFetchResult res;
                    if (!ok) {
                        res.error = err;
                        done(std::move(res));
                        return;
                    }
                    parseGoogleFontsMetadata(out, res);
                    done(std::move(res));
                });
        return;
    }

    const std::string spec = source.spec;
    const std::string relUrl = "https://api.github.com/repos/" + spec + "/releases/latest";
    const std::string treeUrl = "https://api.github.com/repos/" + spec + "/git/trees/HEAD?recursive=1";

    runCurl({"-fsSL", "--max-time", "20", "-H", "User-Agent: CutefishFontManager/1.0",
             "-H", "Accept: application/vnd.github+json", relUrl},
            [spec, treeUrl, done = std::move(done)](bool, const std::string& relOut, const std::string&) mutable {
                runCurl({"-fsSL", "--max-time", "20", "-H", "User-Agent: CutefishFontManager/1.0",
                         "-H", "Accept: application/vnd.github+json", treeUrl},
                        [spec, relOut, done = std::move(done)](bool treeOk, const std::string& treeOut, const std::string& treeErr) {
                            RepoFetchResult res;
                            parseGitHubReleaseAndTree(spec, relOut, treeOk ? treeOut : std::string(), res);
                            if (!res.ok && !treeOk && res.error.empty())
                                res.error = treeErr;
                            done(std::move(res));
                        });
            });
}

void FontRepository::downloadItem(const RepoSource& source,
                                  const RepoFontItem& item,
                                  std::function<void(RepoDownloadResult)> done)
{
    if (item.urls.empty()) {
        done({false, "No download URL available for " + item.name, {}});
        return;
    }

    const std::string destDir = cacheDirectory() + "/" + sanitizeName(source.id) + "/" + sanitizeName(item.name);
    std::error_code ec;
    fs::remove_all(destDir, ec);
    fs::create_directories(destDir, ec);
    if (ec) {
        done({false, "Cannot create cache directory: " + ec.message(), {}});
        return;
    }

    auto urls = std::make_shared<std::vector<std::string>>(item.urls);
    auto saved = std::make_shared<std::vector<std::string>>();

    downloadSequentially(urls, 0, destDir, saved,
                         [destDir, isArchive = item.isArchive, saved, done = std::move(done)](
                             bool ok, const std::string& error) mutable {
                             if (!ok) {
                                 done({false, error, {}});
                                 return;
                             }

                             if (isArchive && !saved->empty()) {
                                 const std::string archivePath = saved->front();
                                 const std::string extractDir = destDir + "/extracted";
                                 std::error_code mkEc;
                                 fs::create_directories(extractDir, mkEc);

                                 auto* loop = &cutefish::ui::Application::instance()->loop();
                                 auto proc = std::make_shared<cutefish::base::Process>(loop);
                                 auto errStr = std::make_shared<std::string>();
                                 proc->onStandardError = [errStr](std::string_view chunk) {
                                     if (errStr->size() < 2048)
                                         errStr->append(chunk);
                                 };
                                 proc->onFinished = [proc, extractDir, errStr, done = std::move(done)](int exitCode, bool crashed) {
                                     if (crashed || exitCode != 0) {
                                         done({false, errStr->empty() ? "Failed to extract font archive." : *errStr, {}});
                                         return;
                                     }
                                     auto fonts = Installer::collectFontFiles({extractDir});
                                     if (fonts.empty()) {
                                         done({false, "No .ttf/.otf font files found inside archive.", {}});
                                         return;
                                     }
                                     done({true, {}, std::move(fonts)});
                                 };
                                 if (!proc->start("unzip", {"-oq", archivePath, "-d", extractDir})) {
                                     done({false, "Cannot run unzip. Please install unzip.", {}});
                                 }
                                 return;
                             }

                             auto fonts = Installer::collectFontFiles(*saved);
                             if (fonts.empty()) {
                                 done({false, "Downloaded file is not a valid TrueType/OpenType font.", {}});
                                 return;
                             }
                             done({true, {}, std::move(fonts)});
                         });
}

} // namespace fm
