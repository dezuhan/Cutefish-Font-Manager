// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fm {

// Downloads font files for live preview in the Repositories tab and caches
// them locally under ~/.cache/cutefish-font-manager/previews/.
class FontPreviewCache
{
public:
    enum class Status {
        NotStarted,
        Downloading,
        Ready,
        Failed,
    };

    struct Entry {
        Status status = Status::NotStarted;
        std::string localPath;
    };

    FontPreviewCache();
    ~FontPreviewCache();

    FontPreviewCache(const FontPreviewCache&) = delete;
    FontPreviewCache& operator=(const FontPreviewCache&) = delete;

    // Returns the current cache entry. If not cached yet and previewUrl is
    // non-empty, enqueues an asynchronous download and invokes `onReady` on the
    // UI event loop when finished.
    Entry request(const std::string& fontId,
                  const std::string& previewUrl,
                  std::function<void()> onReady = {});

    Status status(const std::string& fontId) const;
    std::string localPath(const std::string& fontId) const;

    // Drops cached preview files older than the given age, so the cache does
    // not grow without bound between runs.
    static void pruneCache(int maxAgeDays);

private:
    struct PendingRequest {
        std::string fontId;
        std::string previewUrl;
        std::string destPath;
    };

    void pumpQueue();
    void startDownload(PendingRequest req);
    void finishDownload(const std::string& fontId, bool ok, const std::string& localPath);

    std::map<std::string, Entry> m_cache;
    std::map<std::string, std::vector<std::function<void()>>> m_waiters;
    std::deque<PendingRequest> m_queue;
    int m_activeDownloads = 0;
    std::shared_ptr<bool> m_alive;
};

} // namespace fm
