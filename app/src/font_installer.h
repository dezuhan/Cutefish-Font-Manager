// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace fm {

// Whose fonts the install changes.
enum class Scope {
    User,
    System,
};

const char* scopeName(Scope scope);

struct InstallOutcome
{
    bool ok = false;
    std::string error;
    // The families the files hold, in the order they were read.
    std::vector<std::string> families;
    // The files as placed in the font directories.
    std::vector<std::string> installed;
    // The files already were where they belong.
    bool unchanged = false;
};

using InstallDone = std::function<void(const InstallOutcome& outcome)>;

struct InstallPreviewItem
{
    std::string source;
    std::string family;
    std::string targetDirectory;
    std::string destination;
    int faceCount = 0;
};

// Places font files into the font directories, one folder per family, and
// refreshes fontconfig's cache: <data>/fonts/<Family>/<file>, or
// /usr/share/fonts/<Family>/<file> through pkexec for the whole system.
class Installer
{
public:
    // A TrueType or OpenType font or collection the toolkit can read.
    static bool isFontFile(const std::string& path);
    // Expands files and directories (recursively) into valid, deduplicated font files.
    static std::vector<std::string> collectFontFiles(const std::vector<std::string>& paths);
    // Resolves family names and target folders for each font file before installing.
    static std::vector<InstallPreviewItem> preview(const std::vector<std::string>& sources, Scope scope);
    // Installs each of the files; on the loop, when the cache is refreshed.
    static void install(const std::vector<std::string>& sources, Scope scope, InstallDone done);
    // Removes font files from their folders, and the folder when it is left
    // empty, then refreshes the cache.
    static void remove(const std::vector<std::string>& files, Scope scope, InstallDone done);
    // Moves font files between User and System font directories, removing the
    // source files and empty folders, then refreshes the cache.
    static void move(const std::vector<std::string>& files, Scope targetScope, InstallDone done);
};

} // namespace fm
