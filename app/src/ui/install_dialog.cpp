// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/install_dialog.h"

#include <map>

#include "ui/cell_layout.h"
#include "ui/dialog_window.h"
#include "ui/label.h"
#include "ui/scroll_view.h"
#include "ui/segmented_control.h"
#include "ui/theme.h"
#include "ui/metrics.h"
#include "ui/widgets.h"
#include "font_database.h"

using namespace cutefish::ui;

namespace fm {

InstallDialog::InstallDialog(Window* parent, std::vector<std::string> fontFiles, Scope initialScope)
    : m_files(std::move(fontFiles))
    , m_scope(initialScope)
{
    m_dialog = std::make_unique<DialogWindow>(parent, "Install Fonts", 460);
    m_dialog->setCloseVisible(false);

    auto root = std::make_unique<ColumnLayout>();
    root->setSpacing(metrics::dialogSpacing);

    // Scope selector: [ User | System ]
    auto* scopeRow = root->addChild<RowLayout>();
    scopeRow->setSpacing(metrics::m);
    scopeRow->setLayoutHints({.fillWidth = true});

    auto* scopeTitle = scopeRow->addChild<Label>("Install for");
    scopeTitle->setWeight(500);
    scopeTitle->setVerticallyCentered(true);
    scopeTitle->setLayoutHints({.fillWidth = true});

    m_scopeControl = scopeRow->addChild<SegmentedControl>(std::vector<std::string>{"User", "System"});
    m_scopeControl->setCurrentIndex(m_scope == Scope::User ? 0 : 1, false);
    const double segW = std::max(168.0, m_scopeControl->sizeHint().width + 24.0);
    m_scopeControl->setLayoutHints({.preferredWidth = segW, .minimumWidth = segW});
    m_scopeControl->onCurrentChanged = [this](int idx) {
        m_scope = idx == 0 ? Scope::User : Scope::System;
        rebuildSummary();
    };

    // Group files by family name for preview.
    const auto items = Installer::preview(m_files, m_scope);
    std::map<std::string, int> familyCounts;
    for (const auto& item : items)
        familyCounts[item.family] += 1;

    auto* listCard = root->addChild<Card>(Card::Style::List);
    auto* scroll = listCard->addChild<ScrollView>();
    scroll->setCornerRadius(Theme::current().bigRadius);
    scroll->setLayoutHints({.fillWidth = true, .preferredHeight = std::min(220.0, std::max(44.0, familyCounts.size() * metrics::rowHeight))});

    auto* listCol = scroll->setContent<ColumnLayout>();
    listCol->setSpacing(0);
    size_t idx = 0;
    for (const auto& [family, count] : familyCounts) {
        const std::string countText = std::to_string(count) + (count == 1 ? " file" : " files");
        listCol->addChild<DetailRow>(family, countText, idx + 1 < familyCounts.size());
        ++idx;
    }

    m_targetLabel = root->addChild<Label>();
    m_targetLabel->setWrap(true);
    m_targetLabel->setFontSize(Theme::current().smallFontSize());
    m_targetLabel->setColor(ColorId::DisabledText);
    m_targetLabel->setLayoutHints({.fillWidth = true});

    m_statusLabel = root->addChild<Label>();
    m_statusLabel->setWrap(true);
    m_statusLabel->setFontSize(Theme::current().smallFontSize());
    m_statusLabel->setColor(ColorId::DestructiveAction);
    m_statusLabel->setVisible(false);
    m_statusLabel->setLayoutHints({.fillWidth = true});

    // Footer: Cancel at start, Install (primary) at end, 8px apart.
    auto* footer = root->addChild<RowLayout>();
    footer->setSpacing(metrics::dialogButtonSpacing);
    footer->setLayoutHints({.fillWidth = true});

    m_cancelButton = footer->addChild<DialogButton>("Cancel", false);
    m_cancelButton->onClicked = [this] {
        if (!m_installing)
            m_dialog->close();
    };

    auto* spacer = footer->addChild<View>();
    spacer->setLayoutHints({.fillWidth = true});

    m_installButton = footer->addChild<DialogButton>("Install", true);
    m_installButton->setEnabled(!m_files.empty());
    m_installButton->onClicked = [this] { startInstall(); };

    rebuildSummary();
    m_dialog->setContentView(std::move(root));
}

InstallDialog::~InstallDialog() = default;

void InstallDialog::show()
{
    m_dialog->show();
}

void InstallDialog::rebuildSummary()
{
    const std::string baseDir = m_scope == Scope::User ? userFontDirectory() : systemFontDirectory();
    if (m_scope == Scope::User) {
        m_targetLabel->setText("Fonts will be placed in " + baseDir + "/<Family>/ for your user account.");
    } else {
        m_targetLabel->setText("Fonts will be placed in " + baseDir + "/<Family>/ for all users (requires administrator authentication).");
    }
}

void InstallDialog::startInstall()
{
    if (m_installing || m_files.empty())
        return;
    m_installing = true;
    m_installButton->setEnabled(false);
    m_cancelButton->setEnabled(false);
    m_scopeControl->setEnabled(false);
    m_statusLabel->setVisible(false);

    Installer::install(m_files, m_scope, [this](const InstallOutcome& outcome) {
        m_installing = false;
        if (!outcome.ok) {
            m_installButton->setEnabled(true);
            m_cancelButton->setEnabled(true);
            m_scopeControl->setEnabled(true);
            m_statusLabel->setText(outcome.error.empty() ? "Installation failed." : outcome.error);
            m_statusLabel->setVisible(true);
            return;
        }
        auto cb = std::move(onInstalled);
        m_dialog->close();
        if (cb)
            cb(outcome);
    });
}

} // namespace fm
