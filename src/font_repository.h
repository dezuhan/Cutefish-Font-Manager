// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace fm {

struct RepoSource
{
    enum class Kind {
        GoogleFonts,
        GitHub,
    };

    std::string id;
    std::string name;
    std::string spec; // "google-fonts" or "owner/repo"
    Kind kind = Kind::GitHub;
    bool builtIn = false;
};

struct RepoFontItem
{
    std::string id;
    std::string name;
    std::string category;
    std::string detail; // e.g. "12 styles" or "Release v2.304"
    // Download URLs (either a single .zip or individual font file raw URLs).
    std::vector<std::string> urls;
    // Direct .ttf/.otf URL or Google Fonts CSS2 URL for live list preview.
    std::string previewUrl;
    bool isArchive = false;
};

struct RepoFetchResult
{
    bool ok = false;
    std::string error;
    std::vector<RepoFontItem> items;
};

struct RepoDownloadResult
{
    bool ok = false;
    std::string error;
    std::vector<std::string> fontFiles;
};

class FontRepository
{
public:
    // Built-in sources + user-added GitHub repositories from config.
    static std::vector<RepoSource> loadSources();
    static void saveCustomSources(const std::vector<RepoSource>& sources);
    // Parses "owner/repo" or "https://github.com/owner/repo". Returns empty if invalid.
    static std::string normalizeGitHubSpec(const std::string& input);

    // Fetches catalog asynchronously on EventLoop via curl.
    static void fetchCatalog(const RepoSource& source, std::function<void(RepoFetchResult)> done);

    // Downloads and extracts (if zip) into cache directory, returning local font file paths.
    static void downloadItem(const RepoSource& source,
                             const RepoFontItem& item,
                             std::function<void(RepoDownloadResult)> done);
};

} // namespace fm
