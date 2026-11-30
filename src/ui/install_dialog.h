// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "font_installer.h"

namespace cutefish::ui {
class DialogButton;
class DialogWindow;
class Label;
class SegmentedControl;
class Window;
}

namespace fm {

// Modal dialog for installing one or more font files (or dropped family folders)
// into User or System font directories, organized per family folder.
class InstallDialog
{
public:
    InstallDialog(cutefish::ui::Window* parent,
                  std::vector<std::string> fontFiles,
                  Scope initialScope = Scope::User);
    ~InstallDialog();

    InstallDialog(const InstallDialog&) = delete;
    InstallDialog& operator=(const InstallDialog&) = delete;

    void show();

    std::function<void(const InstallOutcome&)> onInstalled;

private:
    void rebuildSummary();
    void startInstall();

    std::vector<std::string> m_files;
    Scope m_scope = Scope::User;
    std::unique_ptr<cutefish::ui::DialogWindow> m_dialog;
    cutefish::ui::SegmentedControl* m_scopeControl = nullptr;
    cutefish::ui::Label* m_targetLabel = nullptr;
    cutefish::ui::Label* m_statusLabel = nullptr;
    cutefish::ui::DialogButton* m_cancelButton = nullptr;
    cutefish::ui::DialogButton* m_installButton = nullptr;
    bool m_installing = false;
};

} // namespace fm
