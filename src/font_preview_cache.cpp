// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "font_preview_cache.h"

#include <chrono>
#include <cctype>
#include <filesystem>
#include <system_error>
#include <utility>

#include "base/paths.h"
#include "base/process.h"
#include "ui/application.h"

namespace fs = std::filesystem;

namespace fm {

namespace {

constexpr int kMaxConcurrentDownloads = 4;

// Legacy Android WebKit User-Agent so Google Fonts CSS2 returns .ttf URLs
// instead of .woff2.
constexpr const char* kTtfUserAgent =
    "Mozilla/5.0 (Linux; U; Android 4.4.2; en-us; LGMS323 Build/KOT49I.MS32310c) "
    "AppleWebKit/537.36 (KHTML, like Gecko) Version/4.0 Chrome/30.0.0.0 Mobile Safari/537.36";

std::string previewCacheDirectory()
{
    return cutefish::base::paths::cacheHome() + "/cutefish-font-manager/previews";
}

std::string sanitizeId(const std::string& id)
{
    std::string out;
    out.reserve(id.size());
    for (unsigned char c : id) {
        if (std::isalnum(c) || c == '-' || c == '_')
            out += char(c);
        else
            out += '_';
    }
    return out.empty() ? std::string("font") : out;
}

bool isGoogleFontsCssUrl(const std::string& url)
{
    return url.rfind("https://fonts.googleapis.com/css", 0) == 0;
}

std::string extensionFromUrl(const std::string& url)
{
    std::string clean = url;
    if (const size_t q = clean.find('?'); q != std::string::npos)
        clean.erase(q);
    std::string ext = fs::path(clean).extension().string();
    for (char& c : ext)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".otc")
        return ext;
    return ".ttf";
}

// Extracts the first TrueType/OpenType font URL from a Google Fonts CSS response.
std::string extractFontUrlFromCss(const std::string& css)
{
    size_t pos = 0;
    std::string fallback;
    while ((pos = css.find("url(", pos)) != std::string::npos) {
        pos += 4;
        while (pos < css.size() && (css[pos] == ' ' || css[pos] == '\'' || css[pos] == '"'))
            ++pos;
        const size_t end = css.find_first_of(")'\"", pos);
        if (end == std::string::npos)
            break;
        const std::string candidate = css.substr(pos, end - pos);
        if (candidate.rfind("https://", 0) == 0 || candidate.rfind("http://", 0) == 0) {
            if (candidate.find(".ttf") != std::string::npos || candidate.find(".otf") != std::string::npos)
                return candidate;
            if (fallback.empty())
                fallback = candidate;
        }
        pos = end + 1;
    }
    return fallback;
}

void runCurlProcess(const std::vector<std::string>& args,
                    std::function<void(bool ok, const std::string& stdoutData)> done)
{
    auto* app = cutefish::ui::Application::instance();
    if (!app) {
        done(false, {});
        return;
    }
    auto proc = std::make_shared<cutefish::base::Process>(&app->loop());
    auto out = std::make_shared<std::string>();

    proc->onStandardOutput = [out](std::string_view chunk) {
        if (out->size() < 2 * 1024 * 1024)
            out->append(chunk);
    };
    proc->onFinished = [proc, out, done = std::move(done)](int exitCode, bool crashed) {
        done(!crashed && exitCode == 0, *out);
    };
    if (!proc->start("curl", args)) {
        done(false, {});
    }
}

} // namespace

FontPreviewCache::FontPreviewCache()
    : m_alive(std::make_shared<bool>(true))
{
    pruneCache(30);
}

void FontPreviewCache::pruneCache(int maxAgeDays)
{
    std::error_code ec;
    const fs::path directory(previewCacheDirectory());
    if (!fs::is_directory(directory, ec) || ec)
        return;

    const auto now = fs::file_time_type::clock::now();
    const auto maxAge = std::chrono::hours(24) * maxAgeDays;

    for (fs::directory_iterator it(directory, fs::directory_options::skip_permission_denied, ec), end;
         it != end && !ec; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc)
            continue;
        const auto modified = fs::last_write_time(it->path(), entryEc);
        if (entryEc || now - modified <= maxAge)
            continue;
        fs::remove(it->path(), entryEc);
    }
}

FontPreviewCache::~FontPreviewCache()
{
    if (m_alive)
        *m_alive = false;
}

FontPreviewCache::Entry FontPreviewCache::request(const std::string& fontId,
                                                  const std::string& previewUrl,
                                                  std::function<void()> onReady)
{
    if (fontId.empty())
        return {Status::Failed, {}};

    auto it = m_cache.find(fontId);
    if (it != m_cache.end()) {
        if (it->second.status == Status::Downloading && onReady)
            m_waiters[fontId].push_back(std::move(onReady));
        return it->second;
    }

    const std::string ext = isGoogleFontsCssUrl(previewUrl) ? std::string(".ttf") : extensionFromUrl(previewUrl);
    const std::string destPath = previewCacheDirectory() + "/" + sanitizeId(fontId) + ext;

    std::error_code ec;
    if (fs::exists(destPath, ec) && fs::file_size(destPath, ec) > 0) {
        Entry ready{Status::Ready, destPath};
        m_cache[fontId] = ready;
        return ready;
    }

    if (previewUrl.empty()) {
        Entry failed{Status::Failed, {}};
        m_cache[fontId] = failed;
        return failed;
    }

    Entry downloading{Status::Downloading, {}};
    m_cache[fontId] = downloading;
    if (onReady)
        m_waiters[fontId].push_back(std::move(onReady));

    m_queue.push_back({fontId, previewUrl, destPath});
    pumpQueue();
    return downloading;
}

FontPreviewCache::Status FontPreviewCache::status(const std::string& fontId) const
{
    const auto it = m_cache.find(fontId);
    return it == m_cache.end() ? Status::NotStarted : it->second.status;
}

std::string FontPreviewCache::localPath(const std::string& fontId) const
{
    const auto it = m_cache.find(fontId);
    return (it != m_cache.end() && it->second.status == Status::Ready) ? it->second.localPath : std::string();
}

void FontPreviewCache::pumpQueue()
{
    while (m_activeDownloads < kMaxConcurrentDownloads && !m_queue.empty()) {
        // LIFO so the most recently visible rows load first during fast scrolling.
        PendingRequest req = std::move(m_queue.back());
        m_queue.pop_back();
        startDownload(std::move(req));
    }
}

void FontPreviewCache::startDownload(PendingRequest req)
{
    std::error_code ec;
    fs::create_directories(previewCacheDirectory(), ec);
    if (ec) {
        finishDownload(req.fontId, false, {});
        return;
    }

    ++m_activeDownloads;
    std::weak_ptr<bool> aliveWeak = m_alive;

    auto downloadFontFile = [this, aliveWeak, fontId = req.fontId, destPath = req.destPath](const std::string& fileUrl) {
        const std::string tmpPath = destPath + ".tmp";
        std::error_code rmEc;
        fs::remove(tmpPath, rmEc);

        runCurlProcess({"-fsSL", "-L", "--max-time", "20",
                        "-H", "User-Agent: CutefishFontManager/1.0",
                        "-o", tmpPath,
                        fileUrl},
                       [this, aliveWeak, fontId, destPath, tmpPath](bool ok, const std::string&) {
                           const auto alive = aliveWeak.lock();
                           if (!alive || !*alive)
                               return;

                           std::error_code fsEc;
                           if (ok && fs::exists(tmpPath, fsEc) && fs::file_size(tmpPath, fsEc) > 0) {
                               fs::rename(tmpPath, destPath, fsEc);
                               if (!fsEc) {
                                   finishDownload(fontId, true, destPath);
                                   return;
                               }
                           }
                           fs::remove(tmpPath, fsEc);
                           finishDownload(fontId, false, {});
                       });
    };

    if (isGoogleFontsCssUrl(req.previewUrl)) {
        runCurlProcess({"-fsSL", "--max-time", "15",
                        "-A", kTtfUserAgent,
                        req.previewUrl},
                       [this, aliveWeak, fontId = req.fontId, downloadFontFile = std::move(downloadFontFile)](
                           bool ok, const std::string& css) {
                           const auto alive = aliveWeak.lock();
                           if (!alive || !*alive)
                               return;

                           if (!ok) {
                               finishDownload(fontId, false, {});
                               return;
                           }
                           const std::string ttfUrl = extractFontUrlFromCss(css);
                           if (ttfUrl.empty()) {
                               finishDownload(fontId, false, {});
                               return;
                           }
                           downloadFontFile(ttfUrl);
                       });
    } else {
        downloadFontFile(req.previewUrl);
    }
}

void FontPreviewCache::finishDownload(const std::string& fontId, bool ok, const std::string& localPath)
{
    if (m_activeDownloads > 0)
        --m_activeDownloads;

    m_cache[fontId] = ok ? Entry{Status::Ready, localPath} : Entry{Status::Failed, {}};

    auto wIt = m_waiters.find(fontId);
    if (wIt != m_waiters.end()) {
        auto callbacks = std::move(wIt->second);
        m_waiters.erase(wIt);
        if (ok) {
            for (const auto& cb : callbacks) {
                if (cb)
                    cb();
            }
        }
    }

    pumpQueue();
}

} // namespace fm
