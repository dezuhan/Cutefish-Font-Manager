// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/thread_pool.h"
#include "font_database.h"
#include "font_installer.h"
#include "font_preview_cache.h"
#include "font_repository.h"

namespace cutefish::ui {
class ConfirmDialog;
class DialogWindow;
class FileChooser;
class Menu;
class Toast;
class Window;
}

namespace fm {

class InstallDialog;

class FontManagerWindow
{
public:
    explicit FontManagerWindow(std::vector<std::string> initialFiles = {});
    ~FontManagerWindow();

    FontManagerWindow(const FontManagerWindow&) = delete;
    FontManagerWindow& operator=(const FontManagerWindow&) = delete;

    void show();
    void openInstallFiles(const std::vector<std::string>& paths);

    cutefish::ui::Window& window() { return *m_window; }

private:
    class RootView;
    class Sidebar;
    class FontListPane;
    class PreviewPane;

    void rescanDatabase(const std::string& selectFamily = {});
    void applyFilter();
    void selectFamily(int filteredIndex);
    void selectFace(int faceIndex);
    void setMode(int modeIndex);

    void openFilePicker();
    void handleDroppedUrls(const std::vector<std::string>& urls);
    void confirmUninstall(const Family& family);
    void performUninstall(const Family& family, Scope scope);
    void confirmMoveScope(const Family& family);
    void performMoveScope(const Family& family, Scope targetScope);
    void openAddRepoDialog();
    void confirmRemoveRepo(int repoIdx);

    void updateBackground();
    void showToast(const std::string& message);

    std::unique_ptr<cutefish::ui::Window> m_window;
    std::unique_ptr<cutefish::ui::Toast> m_toast;
    std::unique_ptr<cutefish::ui::FileChooser> m_fileChooser;
    std::unique_ptr<InstallDialog> m_installDialog;
    std::unique_ptr<cutefish::ui::ConfirmDialog> m_confirmDialog;
    std::unique_ptr<cutefish::ui::DialogWindow> m_addRepoDialog;
    std::unique_ptr<cutefish::ui::Menu> m_filterMenu;
    std::unique_ptr<FontPreviewCache> m_previewCache;

    cutefish::base::ThreadPool m_pool;
    cutefish::base::Job m_scanJob;

    Database m_database;
    std::vector<size_t> m_filteredIndices;
    int m_selectedFiltered = -1;
    int m_selectedFace = 0;
    std::string m_pendingSelectFamily;

    RootView* m_root = nullptr;
    bool m_scanning = false;
};

} // namespace fm
