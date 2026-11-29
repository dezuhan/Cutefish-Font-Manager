// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "font_installer.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <string_view>
#include <system_error>

#include "base/paths.h"
#include "base/process.h"
#include "ui/application.h"
#include "ui/font_file.h"

#include "font_database.h"

namespace fs = std::filesystem;

namespace fm {

namespace {

constexpr const char* kPkexec = "pkexec";

bool hasExtension(const std::string& path)
{
    std::string extension = fs::path(path).extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char character) { return char(std::tolower(character)); });
    return extension == ".ttf" || extension == ".otf" || extension == ".ttc" || extension == ".otc";
}

// A file holds a family, or several when it is a collection: the one with the
// most faces names the folder it goes in.
std::string dominantFamily(const std::vector<ui::FontFace>& faces)
{
    std::map<std::string, int> counts;
    std::string first;
    for (const ui::FontFace& face : faces) {
        if (face.family.empty())
            continue;
        if (first.empty())
            first = face.family;
        ++counts[face.family];
    }
    std::string best = first;
    int bestCount = 0;
    for (const auto& [family, count] : counts) {
        if (count > bestCount) {
            best = family;
            bestCount = count;
        }
    }
    return best;
}

bool sameFile(const std::string& left, const std::string& right)
{
    std::error_code error;
    if (!fs::exists(left, error) || !fs::exists(right, error))
        return false;
    return fs::equivalent(left, right, error) && !error;
}

// Runs programs one after the other on the loop, with what their errors say.
class Runner : public std::enable_shared_from_this<Runner>
{
public:
    using Done = std::function<void(bool ok, const std::string& error)>;

    explicit Runner(base::EventLoop* loop)
        : m_loop(loop)
    {
    }

    void add(std::vector<std::string> command)
    {
        if (!command.empty())
            m_commands.push_back(std::move(command));
    }
    bool isEmpty() const { return m_commands.empty(); }

    void start(Done done)
    {
        m_done = std::move(done);
        runNext();
    }

private:
    void runNext()
    {
        if (m_commands.empty()) {
            Done done = std::move(m_done);
            m_done = nullptr;
            if (done)
                done(m_error.empty(), m_error);
            return;
        }

        std::vector<std::string> command = std::move(m_commands.front());
        m_commands.erase(m_commands.begin());

        auto process = std::make_shared<base::Process>(m_loop);
        m_process = process;
        process->onStandardError = [this](std::string_view text) {
            if (m_error.size() < 4000)
                m_error += text;
        };
        process->onFinished = [this, self = shared_from_this()](int exitCode, bool crashed) {
            if (exitCode != 0) {
                if (m_error.empty())
                    m_error = crashed ? std::string("The program was interrupted.")
                                      : "The program exited with code " + std::to_string(exitCode) + ".";
            }
            runNext();
        };

        std::vector<std::string> arguments(command.begin() + 1, command.end());
        if (!process->start(command.front(), arguments)) {
            m_error = "Cannot run " + command.front() + ".";
            runNext();
        }
    }

    base::EventLoop* m_loop;
    std::vector<std::vector<std::string>> m_commands;
    std::shared_ptr<base::Process> m_process;
    Done m_done;
    std::string m_error;
};

struct Placement
{
    std::string source;
    std::string directory;
    std::string destination;
};

std::string trimError(std::string error)
{
    while (!error.empty() && (error.back() == '\n' || error.back() == ' '))
        error.pop_back();
    // The first line is the one that says what went wrong.
    const size_t line = error.find('\n');
    if (line != std::string::npos)
        error.erase(line);
    return error;
}

void addUnique(std::vector<std::string>& list, const std::string& value)
{
    if (!value.empty() && std::find(list.begin(), list.end(), value) == list.end())
        list.push_back(value);
}

void refreshUserCaches(Runner& runner, const std::vector<std::string>& directories)
{
    for (const std::string& dir : directories) {
        std::error_code ec;
        const std::string target = fs::exists(dir, ec) ? dir : fs::path(dir).parent_path().string();
        if (!target.empty())
            runner.add({"fc-cache", "-f", target});
    }
}

// Combines all privileged install + fc-cache commands into a single pkexec call
// so polkit only prompts for authentication once even for bulk installs.
std::vector<std::string> buildPkexecInstallCommand(const std::vector<Placement>& placements,
                                                   const std::vector<std::string>& directories)
{
    static constexpr const char* kScript =
        "set -e\n"
        "while [ \"$#\" -gt 0 ]; do\n"
        "  case \"$1\" in\n"
        "    --cache) shift; break ;;\n"
        "    *) src=\"$1\"; dst=\"$2\"; shift 2; install -D -m 644 -- \"$src\" \"$dst\" ;;\n"
        "  esac\n"
        "done\n"
        "for d in \"$@\"; do\n"
        "  if [ -d \"$d\" ]; then fc-cache -f \"$d\"; else fc-cache -f \"$(dirname \"$d\")\"; fi\n"
        "done\n";

    std::vector<std::string> cmd = {kPkexec, "sh", "-c", kScript, "_"};
    for (const Placement& p : placements) {
        cmd.push_back(p.source);
        cmd.push_back(p.destination);
    }
    cmd.push_back("--cache");
    for (const std::string& d : directories)
        cmd.push_back(d);
    return cmd;
}

// Combines all privileged rm + rmdir + fc-cache commands into a single pkexec call.
std::vector<std::string> buildPkexecRemoveCommand(const std::vector<std::string>& files,
                                                  const std::vector<std::string>& directories)
{
    static constexpr const char* kScript =
        "set -e\n"
        "while [ \"$#\" -gt 0 ]; do\n"
        "  case \"$1\" in\n"
        "    --dirs) shift; break ;;\n"
        "    *) rm -f -- \"$1\"; shift ;;\n"
        "  esac\n"
        "done\n"
        "while [ \"$#\" -gt 0 ]; do\n"
        "  case \"$1\" in\n"
        "    --cache) shift; break ;;\n"
        "    *) rmdir --ignore-fail-on-non-empty -- \"$1\" 2>/dev/null || true; shift ;;\n"
        "  esac\n"
        "done\n"
        "for d in \"$@\"; do\n"
        "  if [ -d \"$d\" ]; then fc-cache -f \"$d\"; else fc-cache -f \"$(dirname \"$d\")\"; fi\n"
        "done\n";

    std::vector<std::string> cmd = {kPkexec, "sh", "-c", kScript, "_"};
    for (const std::string& f : files)
        cmd.push_back(f);
    cmd.push_back("--dirs");
    for (const std::string& d : directories)
        cmd.push_back(d);
    cmd.push_back("--cache");
    for (const std::string& d : directories)
        cmd.push_back(d);
    return cmd;
}

} // namespace

const char* scopeName(Scope scope)
{
    return scope == Scope::User ? "user" : "system";
}

bool Installer::isFontFile(const std::string& path)
{
    if (!hasExtension(path))
        return false;
    std::error_code error;
    if (!fs::is_regular_file(path, error) || error)
        return false;
    return !ui::readFontFaces(path).empty();
}

std::vector<std::string> Installer::collectFontFiles(const std::vector<std::string>& paths)
{
    std::vector<std::string> collected;
    auto addIfFont = [&](const fs::path& candidate) {
        std::error_code ec;
        const std::string norm = fs::weakly_canonical(candidate, ec).string();
        const std::string& p = ec ? candidate.string() : norm;
        if (isFontFile(p) && std::find(collected.begin(), collected.end(), p) == collected.end())
            collected.push_back(p);
    };

    for (const std::string& path : paths) {
        std::error_code ec;
        if (fs::is_regular_file(path, ec) && !ec) {
            addIfFont(path);
        } else if (fs::is_directory(path, ec) && !ec) {
            for (fs::recursive_directory_iterator it(path, fs::directory_options::skip_permission_denied, ec), end;
                 it != end && !ec; it.increment(ec)) {
                if (it->is_regular_file(ec) && !ec)
                    addIfFont(it->path());
            }
        }
    }
    std::sort(collected.begin(), collected.end());
    return collected;
}

std::vector<InstallPreviewItem> Installer::preview(const std::vector<std::string>& sources, Scope scope)
{
    std::vector<InstallPreviewItem> items;
    const std::string root = scope == Scope::User ? userFontDirectory() : systemFontDirectory();
    for (const std::string& source : sources) {
        std::error_code ec;
        if (!fs::is_regular_file(source, ec) || ec)
            continue;
        const std::vector<ui::FontFace> faces = ui::readFontFaces(source);
        if (faces.empty())
            continue;
        InstallPreviewItem item;
        item.source = source;
        item.family = dominantFamily(faces);
        item.targetDirectory = root + "/" + directoryNameForFamily(item.family);
        item.destination = fs::path(item.targetDirectory + "/" + fs::path(source).filename().string()).lexically_normal().string();
        item.faceCount = int(faces.size());
        items.push_back(std::move(item));
    }
    return items;
}

void Installer::install(const std::vector<std::string>& sources, Scope scope, InstallDone done)
{
    InstallOutcome outcome;
    std::vector<Placement> placements;
    std::vector<std::string> directories;

    for (const std::string& source : sources) {
        std::error_code error;
        if (!fs::is_regular_file(source, error) || error) {
            outcome.error = "Not a file: " + source;
            if (done)
                done(outcome);
            return;
        }
        const std::vector<ui::FontFace> faces = ui::readFontFaces(source);
        if (faces.empty()) {
            outcome.error = "Not a font: " + fs::path(source).filename().string();
            if (done)
                done(outcome);
            return;
        }

        const std::string family = dominantFamily(faces);
        outcome.families.push_back(family);

        const std::string root = scope == Scope::User ? userFontDirectory() : systemFontDirectory();
        Placement placement;
        placement.source = source;
        placement.directory = root + "/" + directoryNameForFamily(family);
        placement.destination = placement.directory + "/" + fs::path(source).filename().string();
        placement.destination = fs::path(placement.destination).lexically_normal().string();
        placements.push_back(placement);

        if (std::find(directories.begin(), directories.end(), placement.directory) == directories.end())
            directories.push_back(placement.directory);
    }

    auto runner = std::make_shared<Runner>(&ui::Application::instance()->loop());
    bool unchanged = true;

    if (scope == Scope::User) {
        for (const Placement& placement : placements) {
            if (sameFile(placement.source, placement.destination)) {
                outcome.installed.push_back(placement.destination);
                continue;
            }
            unchanged = false;
            std::error_code error;
            fs::create_directories(placement.directory, error);
            if (error) {
                outcome.error = "Cannot make " + placement.directory + ": " + error.message();
                if (done)
                    done(outcome);
                return;
            }
            fs::copy_file(placement.source, placement.destination, fs::copy_options::overwrite_existing, error);
            if (error) {
                outcome.error = "Cannot copy to " + placement.destination + ": " + error.message();
                if (done)
                    done(outcome);
                return;
            }
            fs::permissions(placement.destination, fs::perms::owner_read | fs::perms::owner_write
                                                       | fs::perms::group_read | fs::perms::others_read,
                            fs::perm_options::replace, error);
            outcome.installed.push_back(placement.destination);
        }
        if (!unchanged)
            refreshUserCaches(*runner, directories);
    } else {
        if (base::paths::findExecutable(kPkexec).empty()) {
            outcome.error = "Installing for all users needs pkexec (polkit).";
            if (done)
                done(outcome);
            return;
        }
        std::vector<Placement> toInstall;
        for (const Placement& placement : placements) {
            outcome.installed.push_back(placement.destination);
            if (sameFile(placement.source, placement.destination))
                continue;
            unchanged = false;
            toInstall.push_back(placement);
        }
        if (!toInstall.empty())
            runner->add(buildPkexecInstallCommand(toInstall, directories));
    }

    outcome.unchanged = unchanged;
    if (runner->isEmpty()) {
        outcome.ok = true;
        if (done)
            done(outcome);
        return;
    }
    runner->start([outcome, done](bool ok, const std::string& error) mutable {
        outcome.ok = ok;
        if (!ok)
            outcome.error = trimError(error);
        if (done)
            done(outcome);
    });
}

void Installer::remove(const std::vector<std::string>& files, Scope scope, InstallDone done)
{
    InstallOutcome outcome;
    auto runner = std::make_shared<Runner>(&ui::Application::instance()->loop());
    std::vector<std::string> targets;
    std::vector<std::string> directories;

    for (const std::string& file : files) {
        if (file.empty())
            continue;
        const std::string directory = fs::path(file).parent_path().string();
        addUnique(targets, file);
        addUnique(directories, directory);

        if (scope == Scope::User) {
            std::error_code error;
            fs::remove(file, error);
            if (error) {
                outcome.error = "Cannot remove " + file + ": " + error.message();
                if (done)
                    done(outcome);
                return;
            }
            fs::remove(directory, error);
        }
    }

    if (scope == Scope::System && !targets.empty()) {
        if (base::paths::findExecutable(kPkexec).empty()) {
            outcome.error = "Removing system fonts needs pkexec (polkit).";
            if (done)
                done(outcome);
            return;
        }
        runner->add(buildPkexecRemoveCommand(targets, directories));
    } else if (scope == Scope::User && !targets.empty()) {
        refreshUserCaches(*runner, directories);
    }

    if (runner->isEmpty()) {
        outcome.ok = true;
        if (done)
            done(outcome);
        return;
    }
    runner->start([outcome, done](bool ok, const std::string& error) mutable {
        outcome.ok = ok;
        if (!ok)
            outcome.error = trimError(error);
        if (done)
            done(outcome);
    });
}

void Installer::move(const std::vector<std::string>& files, Scope targetScope, InstallDone done)
{
    InstallOutcome outcome;
    if (files.empty()) {
        outcome.ok = true;
        if (done)
            done(outcome);
        return;
    }
    if (base::paths::findExecutable(kPkexec).empty()) {
        outcome.error = "Moving fonts between User and System requires pkexec (polkit).";
        if (done)
            done(outcome);
        return;
    }

    std::vector<Placement> placements;
    std::vector<std::string> srcFiles;
    std::vector<std::string> srcDirs;
    std::vector<std::string> dstDirs;
    const std::string root = targetScope == Scope::User ? userFontDirectory() : systemFontDirectory();

    for (const std::string& source : files) {
        std::error_code error;
        if (!fs::is_regular_file(source, error) || error) {
            outcome.error = "Not a file: " + source;
            if (done)
                done(outcome);
            return;
        }
        const std::vector<ui::FontFace> faces = ui::readFontFaces(source);
        if (faces.empty()) {
            outcome.error = "Not a font: " + fs::path(source).filename().string();
            if (done)
                done(outcome);
            return;
        }
        const std::string family = dominantFamily(faces);
        outcome.families.push_back(family);

        Placement placement;
        placement.source = source;
        placement.directory = root + "/" + directoryNameForFamily(family);
        placement.destination = fs::path(placement.directory + "/" + fs::path(source).filename().string())
                                    .lexically_normal()
                                    .string();
        if (!sameFile(placement.source, placement.destination))
            placements.push_back(placement);

        outcome.installed.push_back(placement.destination);
        addUnique(srcFiles, source);
        addUnique(srcDirs, fs::path(source).parent_path().string());
        addUnique(dstDirs, placement.directory);
    }

    if (placements.empty()) {
        outcome.ok = true;
        outcome.unchanged = true;
        if (done)
            done(outcome);
        return;
    }

    auto runner = std::make_shared<Runner>(&ui::Application::instance()->loop());

    if (targetScope == Scope::System) {
        // 1. Copy to /usr/share/fonts + fc-cache in a single pkexec call.
        // 2. Only after pkexec succeeds, remove the user source files and refresh user cache.
        runner->add(buildPkexecInstallCommand(placements, dstDirs));
        runner->start([outcome, srcFiles, srcDirs, done](bool ok, const std::string& error) mutable {
            if (!ok) {
                outcome.ok = false;
                outcome.error = trimError(error);
                if (done)
                    done(outcome);
                return;
            }
            for (const std::string& file : srcFiles) {
                std::error_code ec;
                fs::remove(file, ec);
            }
            for (const std::string& dir : srcDirs) {
                std::error_code ec;
                fs::remove(dir, ec);
            }
            auto cacheRunner = std::make_shared<Runner>(&ui::Application::instance()->loop());
            refreshUserCaches(*cacheRunner, srcDirs);
            if (cacheRunner->isEmpty()) {
                outcome.ok = true;
                if (done)
                    done(outcome);
                return;
            }
            cacheRunner->start([outcome, done](bool cacheOk, const std::string& cacheErr) mutable {
                outcome.ok = cacheOk;
                if (!cacheOk)
                    outcome.error = trimError(cacheErr);
                if (done)
                    done(outcome);
            });
        });
        return;
    }

    // targetScope == Scope::User:
    // 1. Copy to ~/.local/share/fonts first (unprivileged).
    std::vector<std::string> copiedFiles;
    for (const Placement& placement : placements) {
        std::error_code error;
        fs::create_directories(placement.directory, error);
        if (error) {
            outcome.error = "Cannot make " + placement.directory + ": " + error.message();
            if (done)
                done(outcome);
            return;
        }
        fs::copy_file(placement.source, placement.destination, fs::copy_options::overwrite_existing, error);
        if (error) {
            for (const std::string& f : copiedFiles) {
                std::error_code ec;
                fs::remove(f, ec);
            }
            outcome.error = "Cannot copy to " + placement.destination + ": " + error.message();
            if (done)
                done(outcome);
            return;
        }
        fs::permissions(placement.destination, fs::perms::owner_read | fs::perms::owner_write
                                                   | fs::perms::group_read | fs::perms::others_read,
                        fs::perm_options::replace, error);
        copiedFiles.push_back(placement.destination);
    }

    // 2. Remove system files + rmdir + fc-cache in a single pkexec call; roll back user copies if cancelled/failed.
    runner->add(buildPkexecRemoveCommand(srcFiles, srcDirs));
    runner->start([outcome, copiedFiles, dstDirs, done](bool ok, const std::string& error) mutable {
        if (!ok) {
            for (const std::string& f : copiedFiles) {
                std::error_code ec;
                fs::remove(f, ec);
                fs::remove(fs::path(f).parent_path(), ec);
            }
            outcome.ok = false;
            outcome.error = trimError(error);
            if (done)
                done(outcome);
            return;
        }
        auto cacheRunner = std::make_shared<Runner>(&ui::Application::instance()->loop());
        refreshUserCaches(*cacheRunner, dstDirs);
        if (cacheRunner->isEmpty()) {
            outcome.ok = true;
            if (done)
                done(outcome);
            return;
        }
        cacheRunner->start([outcome, done](bool cacheOk, const std::string& cacheErr) mutable {
            outcome.ok = cacheOk;
            if (!cacheOk)
                outcome.error = trimError(cacheErr);
            if (done)
                done(outcome);
        });
    });
}

} // namespace fm
