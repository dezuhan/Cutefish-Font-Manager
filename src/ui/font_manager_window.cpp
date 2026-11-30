// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/font_manager_window.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include "base/event_loop.h"
#include "base/url.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/file_chooser.h"
#include "ui/file_drop_area.h"
#include "ui/header_backdrop.h"
#include "ui/header_button.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/list_view.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/progress_bar.h"
#include "ui/scroll_bar.h"
#include "ui/scroll_view.h"
#include "ui/search_field.h"
#include "ui/segmented_control.h"
#include "ui/slider.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window.h"
#include "ui/window_header.h"

#include "ui/colors.h"
#include "ui/glyph_grid.h"
#include "ui/install_dialog.h"
#include "ui/metrics.h"
#include "ui/preview_canvas.h"
#include "ui/widgets.h"

using namespace cutefish::ui;

namespace fm {

namespace {

std::string lowercased(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return text;
}

enum class CollectionId {
    All = 0,
    System,
    User,
    FixedWidth,
    Variable,
    SansSerif,
    Serif,
    Display,
    Script,
    Symbol,
    HandWritten,
    Other,
    Ttf,
    Otf,
    Ttc,
    LicensePersonal,
    LicenseCommercial,
    LicenseOpenFont,
};

enum class CategoryFilter {
    All = 0,
    SansSerif,
    Serif,
    Display,
    Script,
    Symbol,
    HandWritten,
    Monospace,
};

const char* categoryFilterName(CategoryFilter f)
{
    switch (f) {
    case CategoryFilter::All:
        return "All Categories";
    case CategoryFilter::SansSerif:
        return "Sans Serif";
    case CategoryFilter::Serif:
        return "Serif";
    case CategoryFilter::Display:
        return "Display";
    case CategoryFilter::Script:
        return "Script";
    case CategoryFilter::Symbol:
        return "Symbol";
    case CategoryFilter::HandWritten:
        return "Hand Written";
    case CategoryFilter::Monospace:
        return "Monospace";
    }
    return "All Categories";
}

bool matchesCollection(const Family& fam, CollectionId c)
{
    switch (c) {
    case CollectionId::All:
        return true;
    case CollectionId::System:
        return fam.anySystem();
    case CollectionId::User:
        return fam.anyUser();
    case CollectionId::FixedWidth:
        return fam.monospace;
    case CollectionId::Variable:
        return fam.variable;
    case CollectionId::SansSerif:
        return fam.category == Category::SansSerif;
    case CollectionId::Serif:
        return fam.category == Category::Serif;
    case CollectionId::Display:
        return fam.category == Category::Display;
    case CollectionId::Script:
        return fam.category == Category::Script;
    case CollectionId::Symbol:
        return fam.category == Category::Symbol;
    case CollectionId::HandWritten:
        return fam.category == Category::HandWritten;
    case CollectionId::Other:
        return fam.category == Category::Other;
    case CollectionId::Ttf:
        return fam.anyTtf();
    case CollectionId::Otf:
        return fam.anyOtf();
    case CollectionId::Ttc:
        return fam.anyTtc();
    case CollectionId::LicensePersonal:
        return fam.licenseGroup == LicenseGroup::Personal;
    case CollectionId::LicenseCommercial:
        return fam.licenseGroup == LicenseGroup::Commercial;
    case CollectionId::LicenseOpenFont:
        return fam.licenseGroup == LicenseGroup::OpenFont;
    }
    return true;
}

bool matchesCategoryFilter(const Family& fam, CategoryFilter cf)
{
    switch (cf) {
    case CategoryFilter::All:
        return true;
    case CategoryFilter::SansSerif:
        return fam.category == Category::SansSerif;
    case CategoryFilter::Serif:
        return fam.category == Category::Serif;
    case CategoryFilter::Display:
        return fam.category == Category::Display;
    case CategoryFilter::Script:
        return fam.category == Category::Script;
    case CategoryFilter::Symbol:
        return fam.category == Category::Symbol;
    case CategoryFilter::HandWritten:
        return fam.category == Category::HandWritten;
    case CategoryFilter::Monospace:
        return fam.monospace;
    }
    return true;
}

bool matchesRepoCategoryFilter(const RepoFontItem& item, CategoryFilter cf)
{
    if (cf == CategoryFilter::All)
        return true;
    const std::string cat = lowercased(item.category);
    switch (cf) {
    case CategoryFilter::SansSerif:
        return cat.find("sans") != std::string::npos;
    case CategoryFilter::Serif:
        return cat.find("serif") != std::string::npos && cat.find("sans") == std::string::npos;
    case CategoryFilter::Display:
        return cat.find("display") != std::string::npos;
    case CategoryFilter::Script:
        return cat.find("handwriting") != std::string::npos || cat.find("script") != std::string::npos;
    case CategoryFilter::Symbol:
        return cat.find("symbol") != std::string::npos;
    case CategoryFilter::Monospace:
        return cat.find("mono") != std::string::npos;
    case CategoryFilter::All:
        return true;
    }
    return true;
}

// 1:1 circular icon button for the filter action in the search bar row.
class CircleIconButton : public View
{
public:
    explicit CircleIconButton(std::string iconName, double size = 28)
        : m_size(size)
    {
        m_icon = addChild<Icon>(std::move(iconName), 14);
    }

    void setActiveFilter(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        m_icon->setColor(m_active ? ColorRecipe(ColorId::HighlightedText) : ColorRecipe(ColorId::Text));
        requestPaint();
    }

    SizeF sizeHint() const override { return {m_size, m_size}; }
    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const double s = 14;
        m_icon->setGeometry({std::round((geometry().width - s) / 2.0),
                             std::round((geometry().height - s) / 2.0), s, s});
    }

    void paint(Painter& painter) override
    {
        const double r = geometry().height / 2.0;
        Color bg = color(FmColor::StandardButtonBackground);
        if (m_active)
            bg = color(ColorId::Highlight);
        else if (m_pressed)
            bg = color(ColorId::ButtonBackgroundPressed);
        else if (m_hovered)
            bg = color(ColorId::ButtonBackgroundHovered);

        painter.drawRoundedRect(localRect(), {r, 0, Corners::Circular}, bg, 1, color(ColorId::Separator));
    }

    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; m_pressed = false; requestPaint(); }
    void pointerPress(const PointerEvent& e) override
    {
        if (e.button == MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const PointerEvent& e) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(e.position) && onClicked)
            onClicked();
    }

private:
    Icon* m_icon;
    double m_size;
    bool m_active = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

// Sidebar row item (for Installed collections or Repositories).
class SidebarRow : public View
{
public:
    SidebarRow(std::string iconName, std::string title, std::string countText = {})
    {
        m_icon = addChild<Icon>(std::move(iconName), 15);
        m_title = addChild<Label>(std::move(title));
        m_title->setFontSize(metrics::points(8.5));
        m_title->setVerticallyCentered(true);
        m_title->setElide(Label::Elide::Right);

        m_count = addChild<Label>(std::move(countText));
        m_count->setFontSize(Theme::current().smallFontSize());
        m_count->setTextAlignment(Label::TextAlignment::Right);
        m_count->setVerticallyCentered(true);

        m_removeIcon = addChild<Icon>("close", 12);
        m_removeIcon->setVisible(false);
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        updateTrailingVisibility();
        updateTextColors();
        requestPaint();
    }

    void setRemovable(bool removable)
    {
        if (m_removable == removable)
            return;
        m_removable = removable;
        updateTrailingVisibility();
        requestLayout();
    }

    void setCount(std::string countText)
    {
        m_count->setText(std::move(countText));
        requestLayout();
    }

    bool acceptsPointer() const override { return true; }
    SizeF sizeHint() const override { return {0, 32}; }

    std::function<void()> onClicked;
    std::function<void()> onRemove;

protected:
    void layout() override
    {
        updateTrailingVisibility();
        updateTextColors();
        const double w = geometry().width;
        const double h = geometry().height;
        const double pad = 10;
        const double iconSize = 15;
        m_icon->setGeometry({pad, std::round((h - iconSize) / 2.0), iconSize, iconSize});

        const double removeSize = 20;
        m_removeIcon->setGeometry({std::max(0.0, w - pad - removeSize + 2),
                                   std::round((h - removeSize) / 2.0), removeSize, removeSize});

        const double trailingW = m_removeIcon->isVisible()
                                     ? removeSize
                                     : (m_count->text().empty() ? 0.0
                                                                : std::min(48.0, std::ceil(m_count->sizeHint().width) + 4));
        m_count->setGeometry({std::max(0.0, w - pad - trailingW), 0, trailingW, h});
        const double titleX = pad + iconSize + 8;
        m_title->setGeometry({titleX, 0, std::max(0.0, w - titleX - pad - (trailingW > 0 ? trailingW + 4 : 0)), h});
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        if (m_selected || m_pressed || m_hovered) {
            Color bg = color(FmColor::SidebarItemHovered);
            if (m_selected)
                bg = color(FmColor::SidebarItemCurrent);
            else if (m_pressed)
                bg = color(ColorId::ItemPressed);
            painter.drawRoundedRect(localRect(), {theme.mediumRadius, 0, themeCorners()}, bg);
        }
    }

    void pointerEnter() override
    {
        m_hovered = true;
        updateTrailingVisibility();
        requestPaint();
    }
    void pointerLeave() override
    {
        m_hovered = false;
        m_pressed = false;
        updateTrailingVisibility();
        requestPaint();
    }
    void pointerPress(const PointerEvent& e) override
    {
        if (e.button == MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const PointerEvent& e) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (!localRect().contains(e.position))
            return;
        if (m_removeIcon->isVisible() && m_removeIcon->geometry().adjusted(-2, -4, 4, 4).contains(e.position)) {
            if (onRemove)
                onRemove();
            return;
        }
        if (onClicked)
            onClicked();
    }

private:
    void updateTrailingVisibility()
    {
        const bool showRemove = m_removable && (m_hovered || m_selected);
        m_removeIcon->setVisible(showRemove);
        m_count->setVisible(!showRemove);
    }

    void updateTextColors()
    {
        if (m_selected) {
            m_icon->setColor(ColorId::Highlight);
            m_title->setColor(ColorId::Highlight);
            m_count->setColor(ColorId::Highlight);
            m_removeIcon->setColor(ColorId::Highlight);
        } else {
            m_icon->setColor(ColorId::Text);
            m_title->setColor(ColorId::Text);
            m_count->setColor(ColorId::DisabledText);
            m_removeIcon->setColor(ColorId::DisabledText);
        }
    }

    Icon* m_icon;
    Label* m_title;
    Label* m_count;
    Icon* m_removeIcon;
    bool m_removable = false;
    bool m_selected = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

// Middle column list row (Font family or Repository font item).
class MiddleListRow : public View
{
public:
    MiddleListRow()
    {
        m_title = addChild<Label>();
        m_title->setWeight(500);
        m_title->setVerticallyCentered(true);
        m_title->setElide(Label::Elide::Right);

        m_meta = addChild<Label>();
        m_meta->setFontSize(Theme::current().smallFontSize());
        m_meta->setTextAlignment(Label::TextAlignment::Right);
        m_meta->setVerticallyCentered(true);
    }

    void bind(const std::string& title, const std::string& meta, bool selected, int index,
              const std::string& fontFile = {}, int faceIndex = 0)
    {
        m_index = index;
        m_selected = selected;
        m_titleText = title;

        if (!fontFile.empty()) {
            if (m_fontPath != fontFile || m_faceIndex != faceIndex || !m_sample) {
                m_fontPath = fontFile;
                m_faceIndex = faceIndex;
                m_sample = std::make_unique<FontSample>(fontFile, faceIndex);
            }
        } else {
            m_fontPath.clear();
            m_faceIndex = 0;
            m_sample.reset();
        }

        const bool hasLivePreview = m_sample && m_sample->isValid();
        m_title->setText(title);
        m_meta->setText(meta);

        if (hasLivePreview) {
            m_title->setFontSize(Theme::current().smallFontSize());
            m_title->setWeight(500);
            m_title->setVerticallyCentered(false);
            m_title->setColor(selected ? ColorRecipe(ColorId::HighlightedText) : ColorRecipe(ColorId::DisabledText));
        } else {
            m_title->setFontSize(Theme::current().fontSize());
            m_title->setWeight(500);
            m_title->setVerticallyCentered(true);
            m_title->setColor(selected ? ColorRecipe(ColorId::HighlightedText) : ColorRecipe(ColorId::Text));
        }

        m_meta->setVerticallyCentered(!hasLivePreview);
        m_meta->setColor(selected ? ColorRecipe(ColorId::HighlightedText) : ColorRecipe(ColorId::DisabledText));
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }
    std::function<void(int)> onClicked;

protected:
    void layout() override
    {
        const double w = geometry().width;
        const double h = geometry().height;
        const double pad = 12;
        const double metaW = m_meta->text().empty() ? 0.0 : std::min(96.0, std::ceil(m_meta->sizeHint().width) + 4);
        const bool hasLivePreview = m_sample && m_sample->isValid();
        if (hasLivePreview) {
            const double topH = 16;
            m_meta->setGeometry({std::max(0.0, w - pad - metaW), 6, metaW, topH});
            m_title->setGeometry({pad, 6, std::max(0.0, w - 2 * pad - (metaW > 0 ? metaW + 8 : 0)), topH});
        } else {
            m_meta->setGeometry({std::max(0.0, w - pad - metaW), 0, metaW, h});
            m_title->setGeometry({pad, 0, std::max(0.0, w - 2 * pad - (metaW > 0 ? metaW + 8 : 0)), h});
        }
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        if (m_selected || m_pressed || m_hovered) {
            Color bg = color(FmColor::SidebarItemHovered);
            if (m_selected)
                bg = color(ColorId::Highlight);
            else if (m_pressed)
                bg = color(ColorId::ItemPressed);
            painter.drawRoundedRect(localRect(), {theme.mediumRadius, 0, themeCorners()}, bg);
        }

        if (m_sample && m_sample->isValid() && !m_titleText.empty()) {
            const double pad = 12;
            const double w = geometry().width;
            const double h = geometry().height;
            const Color textColor = m_selected ? color(ColorId::HighlightedText) : color(ColorId::Text);
            painter.save();
            painter.clip({pad, 22, std::max(0.0, w - 2 * pad), std::max(0.0, h - 26)});
            m_sample->draw(painter, m_titleText, 17, {pad, 25}, textColor);
            painter.restore();
        }
    }

    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; m_pressed = false; requestPaint(); }
    void pointerPress(const PointerEvent& e) override
    {
        if (e.button == MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const PointerEvent& e) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(e.position) && onClicked)
            onClicked(m_index);
    }

private:
    Label* m_title;
    Label* m_meta;
    std::string m_titleText;
    std::string m_fontPath;
    int m_faceIndex = 0;
    std::unique_ptr<FontSample> m_sample;
    int m_index = -1;
    bool m_selected = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

class DropOverlay : public View
{
public:
    DropOverlay()
    {
        m_icon = addChild<Icon>("folder", 40);
        m_icon->setColor(ColorId::Highlight);

        m_title = addChild<Label>("Drop Font Files or Folders");
        m_title->setFontSize(18);
        m_title->setWeight(600);
        m_title->setTextAlignment(Label::TextAlignment::Center);

        m_subtitle = addChild<Label>("Supports .ttf, .otf, .ttc, .otc — families will be organized into folders");
        m_subtitle->setColor(ColorId::DisabledText);
        m_subtitle->setTextAlignment(Label::TextAlignment::Center);
    }

protected:
    void layout() override
    {
        const double w = geometry().width;
        const double h = geometry().height;
        const double cy = h / 2.0;
        m_icon->setGeometry({std::round((w - 40) / 2.0), std::round(cy - 54), 40, 40});
        const SizeF tSz = m_title->sizeHint();
        m_title->setGeometry({24, std::round(cy - 4), std::max(0.0, w - 48), std::ceil(tSz.height)});
        const SizeF sSz = m_subtitle->sizeHint();
        m_subtitle->setGeometry({24, std::round(cy + 26), std::max(0.0, w - 48), std::ceil(sSz.height)});
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        painter.fillRect(localRect(), theme.background.withAlpha(0.88));
        const RectF box = localRect().adjusted(16, 16, -16, -16);
        painter.drawRoundedRect(box, {theme.bigRadius, 0, themeCorners()},
                                color(FmColor::DropOverlayFill), 2, color(FmColor::DropOverlayBorder));
    }

private:
    Icon* m_icon;
    Label* m_title;
    Label* m_subtitle;
};

void drawVerticalHairline(Painter& painter, double x, double height)
{
    const double scale = painter.scale();
    const double devicePixels = std::max(1.0, std::round(0.5 * scale));
    const double lineWidth = devicePixels / scale;
    const Color sep = color(ColorId::HeaderSeparator);
    painter.drawRoundedRect({x - lineWidth, 0, lineWidth, height}, {0},
                            sep.withAlpha(sep.a / 255.0 * 0.5 * scale / devicePixels));
}

// A collapsible sidebar group title with a chevron on the right.
class SectionHeader : public View
{
public:
    SectionHeader(std::string title, bool expanded)
    {
        m_label = addChild<Label>(std::move(title));
        m_label->setFontSize(Theme::current().fontSize());
        m_label->setWeight(600);
        m_label->setColor(ColorId::DisabledText);
        m_label->setVerticallyCentered(true);
        m_label->setElide(Label::Elide::Right);

        m_arrow = addChild<Icon>(expanded ? "chevron-down" : "chevron-right", 12);
        m_arrow->setColor(ColorId::DisabledText);
    }

    void setExpanded(bool expanded)
    {
        m_arrow->setIconName(expanded ? "chevron-down" : "chevron-right");
    }

    bool acceptsPointer() const override { return true; }
    SizeF sizeHint() const override { return {0, 26}; }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const double h = geometry().height;
        const double iconSize = 12;
        const double right = 10;
        m_arrow->setGeometry({std::max(0.0, geometry().width - right - iconSize),
                              std::round((h - iconSize) / 2.0), iconSize, iconSize});
        m_label->setGeometry({10, 0, std::max(0.0, geometry().width - 10 - right - iconSize - 6), h});
    }

    void paint(Painter& painter) override
    {
        if (m_hovered || m_pressed) {
            const Color bg = color(FmColor::SidebarItemHovered);
            painter.drawRoundedRect(localRect(), {Theme::current().mediumRadius, 0, themeCorners()}, bg);
        }
    }

    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }
    void pointerLeave() override
    {
        m_hovered = false;
        m_pressed = false;
        requestPaint();
    }
    void pointerPress(const PointerEvent& e) override
    {
        if (e.button == MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const PointerEvent& e) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(e.position) && onClicked)
            onClicked();
    }

private:
    Label* m_label;
    Icon* m_arrow;
    bool m_hovered = false;
    bool m_pressed = false;
};

} // namespace

// --- Pane 1: Frosted Sidebar (ratio 1) ---

class FontManagerWindow::Sidebar : public View
{
public:
    Sidebar()
    {
        m_modeControl = addChild<SegmentedControl>(std::vector<std::string>{"Installed", "Repositories"});
        m_modeControl->setContentHeight(26);
        m_modeControl->onCurrentChanged = [this](int idx) {
            setMode(idx);
            if (onModeChanged)
                onModeChanged(idx);
        };

        m_scroll = addChild<ScrollView>();
        m_scroll->setBottomCornerRadius(Theme::current().windowRadius);

        m_col = m_scroll->setContent<ColumnLayout>();
        m_col->setPadding({metrics::s, metrics::xs, metrics::s, metrics::m});
        m_col->setSpacing(2);

        m_installBtn = addChild<Button>("Install Font...");
        m_installBtn->onClicked = [this] {
            if (onInstallFont)
                onInstallFont();
        };

        m_addRepoBtn = addChild<Button>("Add GitHub Repo...");
        m_addRepoBtn->setVisible(false);
        m_addRepoBtn->onClicked = [this] {
            if (onAddRepo)
                onAddRepo();
        };

        buildInstalledItems();
    }

    void setMode(int mode)
    {
        m_mode = mode;
        m_modeControl->setCurrentIndex(mode, false);
        m_installBtn->setVisible(mode == 0);
        m_addRepoBtn->setVisible(mode == 1);
        if (mode == 0)
            buildInstalledItems();
        else
            buildRepoItems();
        requestLayout();
    }

    void updateCounts(const Database& db)
    {
        m_counts.clear();
        const auto& fams = db.families();
        m_counts[int(CollectionId::All)] = fams.size();
        for (const Family& f : fams) {
            if (f.anySystem()) ++m_counts[int(CollectionId::System)];
            if (f.anyUser()) ++m_counts[int(CollectionId::User)];
            if (f.monospace) ++m_counts[int(CollectionId::FixedWidth)];
            if (f.variable) ++m_counts[int(CollectionId::Variable)];
            if (f.category == Category::SansSerif) ++m_counts[int(CollectionId::SansSerif)];
            if (f.category == Category::Serif) ++m_counts[int(CollectionId::Serif)];
            if (f.category == Category::Display) ++m_counts[int(CollectionId::Display)];
            if (f.category == Category::Script) ++m_counts[int(CollectionId::Script)];
            if (f.category == Category::Symbol) ++m_counts[int(CollectionId::Symbol)];
            if (f.category == Category::HandWritten) ++m_counts[int(CollectionId::HandWritten)];
            if (f.category == Category::Other) ++m_counts[int(CollectionId::Other)];
            if (f.anyTtf()) ++m_counts[int(CollectionId::Ttf)];
            if (f.anyOtf()) ++m_counts[int(CollectionId::Otf)];
            if (f.anyTtc()) ++m_counts[int(CollectionId::Ttc)];
            if (f.licenseGroup == LicenseGroup::Personal) ++m_counts[int(CollectionId::LicensePersonal)];
            if (f.licenseGroup == LicenseGroup::Commercial) ++m_counts[int(CollectionId::LicenseCommercial)];
            if (f.licenseGroup == LicenseGroup::OpenFont) ++m_counts[int(CollectionId::LicenseOpenFont)];
        }
        if (m_mode == 0)
            buildInstalledItems();
    }

    void setRepoSources(std::vector<RepoSource> sources, int activeIdx)
    {
        m_repos = std::move(sources);
        m_activeRepo = activeIdx;
        if (m_mode == 1)
            buildRepoItems();
    }

    CollectionId selectedCollection() const { return m_collection; }
    std::string selectedCollectionTitle() const
    {
        switch (m_collection) {
        case CollectionId::All: return "All Fonts";
        case CollectionId::System: return "System Fonts";
        case CollectionId::User: return "User Fonts";
        case CollectionId::FixedWidth: return "Fixed Width";
        case CollectionId::Variable: return "Variable";
        case CollectionId::SansSerif: return "Sans Serif";
        case CollectionId::Serif: return "Serif";
        case CollectionId::Display: return "Display";
        case CollectionId::Script: return "Script";
        case CollectionId::Symbol: return "Symbol";
        case CollectionId::HandWritten: return "Hand Written";
        case CollectionId::Other: return "Other";
        case CollectionId::Ttf: return "TTF Fonts";
        case CollectionId::Otf: return "OTF Fonts";
        case CollectionId::Ttc: return "TTC Collections";
        case CollectionId::LicensePersonal: return "Personal License";
        case CollectionId::LicenseCommercial: return "Commercial License";
        case CollectionId::LicenseOpenFont: return "Open Font / OFL";
        }
        return "All Fonts";
    }

    std::function<void(int)> onModeChanged;
    std::function<void(CollectionId)> onCollectionSelected;
    std::function<void(int)> onRepoSelected;
    std::function<void(int)> onRemoveRepo;
    std::function<void()> onInstallFont;
    std::function<void()> onAddRepo;

protected:
    void layout() override
    {
        const double w = geometry().width;
        const double h = geometry().height;
        const double pad = metrics::s;
        const double top = metrics::headerHeight + metrics::xs;
        const double segH = m_modeControl->sizeHint().height;
        m_modeControl->setGeometry({pad, top, std::max(0.0, w - 2 * pad), segH});

        const double listTop = top + segH + metrics::s;
        const double footerH = 44.0;
        m_scroll->setGeometry({0, listTop, w, std::max(0.0, h - listTop - footerH)});
        const RectF footerRect{pad, h - footerH + 4, std::max(0.0, w - 2 * pad), 32};
        if (m_installBtn->isVisible())
            m_installBtn->setGeometry(footerRect);
        if (m_addRepoBtn->isVisible())
            m_addRepoBtn->setGeometry(footerRect);
    }

    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), color(FmColor::SidebarBackground));
        drawVerticalHairline(painter, geometry().width, geometry().height);
    }

private:
    ColumnLayout* addSection(const std::string& title)
    {
        const bool collapsed = m_collapsed[title];
        auto* header = m_col->addChild<SectionHeader>(title, !collapsed);
        header->setLayoutHints({.fillWidth = true});

        auto* content = m_col->addChild<ColumnLayout>();
        content->setLayoutHints({.fillWidth = true});
        content->setSpacing(2);
        content->setVisible(!collapsed);

        header->onClicked = [this, title, header, content] {
            const bool nowCollapsed = !m_collapsed[title];
            m_collapsed[title] = nowCollapsed;
            header->setExpanded(!nowCollapsed);
            content->setVisible(!nowCollapsed);
            m_col->requestLayout();
            requestLayout();
        };
        return content;
    }

    void addCollectionRow(ColumnLayout* parent, CollectionId id, const std::string& icon,
                          const std::string& title)
    {
        const auto it = m_counts.find(int(id));
        const std::string cnt = it == m_counts.end() ? "0" : std::to_string(it->second);
        auto* row = parent->addChild<SidebarRow>(icon, title, cnt);
        row->setSelected(m_collection == id);
        row->setLayoutHints({.fillWidth = true});
        row->onClicked = [this, id] {
            // The callback lives on the row that the rebuild destroys, so run
            // it after the current pointer event has unwound.
            auto* loop = cutefish::base::EventLoop::current();
            if (!loop)
                return;
            loop->post([this, id] {
                m_collection = id;
                buildInstalledItems();
                if (onCollectionSelected)
                    onCollectionSelected(id);
            });
        };
    }

    void buildInstalledItems()
    {
        while (!m_col->children().empty())
            m_col->takeChild(m_col->children().front().get());

        addCollectionRow(m_col, CollectionId::All, "list", "All Fonts");

        auto* sources = addSection("Sources");
        addCollectionRow(sources, CollectionId::System, "info", "System");
        addCollectionRow(sources, CollectionId::User, "folder", "User");

        auto* collections = addSection("Collections");
        addCollectionRow(collections, CollectionId::FixedWidth, "grid", "Fixed Width");
        addCollectionRow(collections, CollectionId::Variable, "grid", "Variable");
        addCollectionRow(collections, CollectionId::SansSerif, "list", "Sans Serif");
        addCollectionRow(collections, CollectionId::Serif, "list", "Serif");
        addCollectionRow(collections, CollectionId::Display, "list", "Display");
        addCollectionRow(collections, CollectionId::Script, "list", "Script");
        addCollectionRow(collections, CollectionId::Symbol, "list", "Symbol");
        addCollectionRow(collections, CollectionId::HandWritten, "list", "Hand Written");
        addCollectionRow(collections, CollectionId::Other, "list", "Other");

        auto* types = addSection("File Types");
        addCollectionRow(types, CollectionId::Ttf, "folder", "TTF");
        addCollectionRow(types, CollectionId::Otf, "folder", "OTF");
        addCollectionRow(types, CollectionId::Ttc, "folder", "TTC");

        auto* license = addSection("License");
        addCollectionRow(license, CollectionId::LicensePersonal, "license", "Personal");
        addCollectionRow(license, CollectionId::LicenseCommercial, "license", "Commercial");
        addCollectionRow(license, CollectionId::LicenseOpenFont, "license", "Open Font / OFL");
    }

    void buildRepoItems()
    {
        while (!m_col->children().empty())
            m_col->takeChild(m_col->children().front().get());

        auto* repos = addSection("Open Repositories");
        for (size_t i = 0; i < m_repos.size(); ++i) {
            const RepoSource& s = m_repos[i];
            auto* row = repos->addChild<SidebarRow>("folder", s.name,
                                                    s.kind == RepoSource::Kind::GoogleFonts ? "Web" : "GH");
            row->setSelected(int(i) == m_activeRepo);
            row->setRemovable(!s.builtIn);
            row->setLayoutHints({.fillWidth = true});
            row->onClicked = [this, idx = int(i)] {
                // Deferred for the same reason as the collection rows: this
                // callback is destroyed by buildRepoItems().
                auto* loop = cutefish::base::EventLoop::current();
                if (!loop)
                    return;
                loop->post([this, idx] {
                    m_activeRepo = idx;
                    buildRepoItems();
                    if (onRepoSelected)
                        onRepoSelected(idx);
                });
            };
            if (!s.builtIn) {
                row->onRemove = [this, idx = int(i)] {
                    if (onRemoveRepo)
                        onRemoveRepo(idx);
                };
            }
        }
    }

    SegmentedControl* m_modeControl;
    ScrollView* m_scroll;
    ColumnLayout* m_col;
    Button* m_installBtn;
    Button* m_addRepoBtn;

    int m_mode = 0;
    CollectionId m_collection = CollectionId::All;
    std::map<int, size_t> m_counts;
    std::map<std::string, bool> m_collapsed;
    std::vector<RepoSource> m_repos;
    int m_activeRepo = 0;
};

// --- Pane 2: Middle Font List (ratio 2) ---

class FontManagerWindow::FontListPane : public View
{
public:
    FontListPane()
    {
        m_heading = addChild<Label>("All Fonts");
        m_heading->setFontSize(14);
        m_heading->setWeight(600);
        m_heading->setElide(Label::Elide::Right);

        m_subHeading = addChild<Label>("0 fonts");
        m_subHeading->setFontSize(Theme::current().smallFontSize());
        m_subHeading->setColor(ColorId::DisabledText);

        m_search = addChild<SearchField>("Search fonts");
        m_search->setIconMetrics(metrics::s, metrics::xs, metrics::xs);
        m_search->onTextChanged = [this] {
            if (onQueryChanged)
                onQueryChanged();
        };

        m_filterBtn = addChild<CircleIconButton>("filter", 28);
        m_filterBtn->setToolTip("Filter by Category");
        m_filterBtn->onClicked = [this] {
            if (onFilterButtonClicked)
                onFilterButtonClicked(m_filterBtn);
        };

        m_list = addChild<ListView>();
        m_list->setRowHeight(metrics::fontListRowHeight);
        m_list->setSpacing(2);
        m_list->setMargins({metrics::s, metrics::xs, metrics::s, metrics::m});
        m_list->createItem = [this] {
            auto row = std::make_unique<MiddleListRow>();
            row->onClicked = [this](int idx) {
                if (onRowSelected)
                    onRowSelected(idx);
            };
            return row;
        };
        m_list->bindItem = [this](View* item, size_t row) {
            auto* r = static_cast<MiddleListRow*>(item);
            if (m_mode == 0) {
                if (!m_db || !m_filtered || row >= m_filtered->size())
                    return;
                const Family& fam = m_db->families()[(*m_filtered)[row]];
                std::string file;
                int faceIndex = 0;
                if (!fam.faces.empty()) {
                    const FaceRef& face = fam.face(fam.defaultFace);
                    file = fam.fileOf(face);
                    faceIndex = face.index;
                }
                r->bind(fam.name, std::to_string(fam.faces.size()), int(row) == m_selected, int(row),
                        file, faceIndex);
            } else {
                if (!m_repoItems || row >= m_repoItems->size())
                    return;
                const RepoFontItem& it = *(*m_repoItems)[row];
                std::string previewFile;
                if (m_previewCache && !it.previewUrl.empty()) {
                    const auto entry = m_previewCache->request(it.id, it.previewUrl, [this] {
                        m_list->reload();
                        if (onPreviewCacheUpdated)
                            onPreviewCacheUpdated();
                    });
                    if (entry.status == FontPreviewCache::Status::Ready)
                        previewFile = entry.localPath;
                }
                r->bind(it.name, it.category, int(row) == m_selected, int(row), previewFile, 0);
            }
        };
    }

    void setMode(int mode) { m_mode = mode; }

    void setInstalledData(const std::string& heading,
                          const Database* db,
                          const std::vector<size_t>* filtered,
                          int selected)
    {
        m_mode = 0;
        m_db = db;
        m_filtered = filtered;
        m_selected = selected;
        m_heading->setText(heading);
        const size_t n = filtered ? filtered->size() : 0;
        m_subHeading->setText(std::to_string(n) + (n == 1 ? " font" : " fonts"));
        m_list->setRowCount(n);
        m_list->reload();
    }

    void setRepoData(const std::string& heading,
                     const std::string& subHeading,
                     const std::vector<const RepoFontItem*>* items,
                     int selected)
    {
        m_mode = 1;
        m_repoItems = items;
        m_selected = selected;
        m_heading->setText(heading);
        m_subHeading->setText(subHeading);
        m_list->setRowCount(items ? items->size() : 0);
        m_list->reload();
    }

    void setSelected(int selected)
    {
        m_selected = selected;
        m_list->reload();
        if (selected >= 0)
            m_list->scrollToRow(size_t(selected));
    }

    void setPreviewCache(FontPreviewCache* cache) { m_previewCache = cache; }
    void setCategoryFilterActive(bool active) { m_filterBtn->setActiveFilter(active); }
    void focusSearch() { m_search->setFocus(FocusReason::Keyboard); m_search->selectAll(); }
    std::string queryLower() const { return lowercased(m_search->text()); }

    std::function<void()> onQueryChanged;
    std::function<void(View*)> onFilterButtonClicked;
    std::function<void(int)> onRowSelected;
    std::function<void()> onPreviewCacheUpdated;

protected:
    void layout() override
    {
        const double w = geometry().width;
        const double h = geometry().height;
        const double pad = metrics::m;
        double y = metrics::headerHeight + metrics::xs;

        const double titleH = std::ceil(m_heading->sizeHint().height);
        m_heading->setGeometry({pad, y, std::max(0.0, w - 2 * pad), titleH});
        y += titleH + 2;

        const double subH = std::ceil(m_subHeading->sizeHint().height);
        m_subHeading->setGeometry({pad, y, std::max(0.0, w - 2 * pad), subH});
        y += subH + metrics::s;

        const double btnSize = 28;
        const double searchW = std::max(0.0, w - 2 * pad - btnSize - metrics::s);
        m_search->setGeometry({pad, y, searchW, btnSize});
        m_filterBtn->setGeometry({pad + searchW + metrics::s, y, btnSize, btnSize});
        y += btnSize + metrics::xs;

        m_list->setGeometry({0, y, w, std::max(0.0, h - y)});
    }

    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), Theme::current().background);
        drawVerticalHairline(painter, geometry().width, geometry().height);
    }

private:
    int m_mode = 0;
    const Database* m_db = nullptr;
    const std::vector<size_t>* m_filtered = nullptr;
    const std::vector<const RepoFontItem*>* m_repoItems = nullptr;
    FontPreviewCache* m_previewCache = nullptr;
    int m_selected = -1;

    Label* m_heading;
    Label* m_subHeading;
    SearchField* m_search;
    CircleIconButton* m_filterBtn;
    ListView* m_list;
};

// --- Pane 3: Right Font Preview & Repo Detail (ratio 3) ---

class FontManagerWindow::PreviewPane : public ScrollView
{
public:
    PreviewPane()
    {
        setVerticalBarPadding(metrics::headerHeight + ScrollBar::inset, ScrollBar::inset);
        setBottomCornerRadius(Theme::current().windowRadius);

        auto* wrapper = setContent<ColumnLayout>();
        wrapper->setPadding({metrics::pageMargin, metrics::headerHeight + metrics::pageTopMargin,
                             metrics::pageMargin, metrics::pageMargin});
        wrapper->setSpacing(metrics::sectionSpacing);

        m_emptyLabel = wrapper->addChild<Label>("Select a font from the list, or drop font files here to install.");
        m_emptyLabel->setColor(ColorId::DisabledText);
        m_emptyLabel->setWrap(true);
        m_emptyLabel->setLayoutHints({.fillWidth = true});

        // Installed font body
        m_installedBody = wrapper->addChild<ColumnLayout>();
        m_installedBody->setSpacing(metrics::sectionSpacing);
        m_installedBody->setLayoutHints({.fillWidth = true});
        m_installedBody->setVisible(false);

        // Header Card: Badges on top, Family Name + [Set System/Fixed Font] [Uninstall] below
        auto* headerCard = m_installedBody->addChild<Card>(Card::Style::Padded);

        auto* badgesRow = headerCard->addChild<RowLayout>();
        badgesRow->setSpacing(metrics::s);
        badgesRow->setLayoutHints({.fillWidth = true});
        m_userBadge = badgesRow->addChild<PillBadge>("User", FmColor::UserBadgeBackground, ColorId::Highlight);
        m_systemBadge = badgesRow->addChild<PillBadge>("System", FmColor::SystemBadgeBackground, ColorId::Text);
        m_categoryBadge = badgesRow->addChild<PillBadge>();
        m_categoryBadge->setTrailingIcon("pencil");
        m_categoryBadge->onClicked = [this] { openCategoryMenu(); };
        m_monoBadge = badgesRow->addChild<PillBadge>("Monospace");
        m_monoBadge->setTrailingIcon("pencil");
        m_monoBadge->onClicked = [this] { openMonoMenu(); };
        m_licenseBadge = badgesRow->addChild<PillBadge>();
        m_licenseBadge->setIcon("license");
        m_licenseBadge->setTrailingIcon("pencil");
        m_licenseBadge->setVisible(false);
        m_licenseBadge->onClicked = [this] { openLicenseMenu(); };
        badgesRow->addChild<View>()->setLayoutHints({.fillWidth = true});

        auto* titleActionRow = headerCard->addChild<RowLayout>();
        titleActionRow->setSpacing(metrics::s);
        titleActionRow->setLayoutHints({.fillWidth = true});

        m_familyTitle = titleActionRow->addChild<Label>();
        m_familyTitle->setFontSize(22);
        m_familyTitle->setWeight(600);
        m_familyTitle->setElide(Label::Elide::Right);
        m_familyTitle->setVerticallyCentered(true);
        m_familyTitle->setLayoutHints({.fillWidth = true});

        m_moveScopeBtn = titleActionRow->addChild<Button>("Move to System");
        m_moveScopeBtn->onClicked = [this] {
            if (onMoveScope)
                onMoveScope();
        };
        m_uninstallBtn = titleActionRow->addChild<Button>("Uninstall");
        m_uninstallBtn->onClicked = [this] {
            if (onUninstall)
                onUninstall();
        };

        // Preview Section
        auto* previewSection = m_installedBody->addChild<Section>("Preview");
        auto* previewCard = previewSection->addChild<Card>(Card::Style::Padded);

        auto* controlsRow = previewCard->addChild<RowLayout>();
        controlsRow->setSpacing(metrics::m);
        controlsRow->setLayoutHints({.fillWidth = true});

        m_faceCombo = controlsRow->addChild<ComboBox>();
        m_faceCombo->setLayoutHints({.preferredWidth = 190});
        m_faceCombo->onActivated = [this](int idx) {
            if (onFaceSelected)
                onFaceSelected(idx);
        };

        m_sizeSlider = controlsRow->addChild<Slider>();
        m_sizeSlider->setRange(12, 72);
        m_sizeSlider->setStepSize(1);
        m_sizeSlider->setValue(28);
        m_sizeSlider->setLayoutHints({.fillWidth = true});
        m_sizeSlider->onMoved = [this](double v) {
            const int px = int(std::lround(v));
            m_sizeLabel->setText(std::to_string(px) + " px");
            m_preview->setFontSize(px);
        };

        m_sizeLabel = controlsRow->addChild<Label>("28 px");
        m_sizeLabel->setColor(ColorId::DisabledText);
        m_sizeLabel->setTextAlignment(Label::TextAlignment::Right);
        m_sizeLabel->setLayoutHints({.preferredWidth = 44});

        m_sampleField = previewCard->addChild<TextField>("The quick brown fox jumps over the lazy dog");
        m_sampleField->setPlaceholder("Type preview text...");
        m_sampleField->setLayoutHints({.fillWidth = true});
        m_sampleField->onTextChanged = [this] { m_preview->setSampleText(m_sampleField->text()); };

        m_preview = previewCard->addChild<PreviewCanvas>();

        // Glyph Coverage Section
        auto* glyphSection = m_installedBody->addChild<Section>("Glyph Coverage");
        auto* glyphCard = glyphSection->addChild<Card>(Card::Style::Padded);
        m_glyphGrid = glyphCard->addChild<GlyphGrid>();

        // Face Details Section
        auto* detailsSection = m_installedBody->addChild<Section>("Face Details");
        auto* detailsCard = detailsSection->addChild<Card>(Card::Style::List);
        m_rowStyle = detailsCard->addChild<DetailRow>("Style");
        m_rowWeight = detailsCard->addChild<DetailRow>("Weight");
        m_rowSlant = detailsCard->addChild<DetailRow>("Slant");
        m_rowPostScript = detailsCard->addChild<DetailRow>("PostScript Name");
        m_rowVersion = detailsCard->addChild<DetailRow>("Version");
        m_rowCopyright = detailsCard->addChild<DetailRow>("Copyright");
        m_rowCopyright->setMultiline(true);
        m_rowManufacturer = detailsCard->addChild<DetailRow>("Manufacturer");
        m_rowManufacturer->setMultiline(true);
        m_rowDesigner = detailsCard->addChild<DetailRow>("Designer");
        m_rowDesigner->setMultiline(true);
        m_rowLicense = detailsCard->addChild<DetailRow>("License");
        m_rowLicense->setMultiline(true);
        m_rowGlyphs = detailsCard->addChild<DetailRow>("Glyphs");
        m_rowColorGlyphs = detailsCard->addChild<DetailRow>("Color Glyphs");
        m_rowLayoutFeatures = detailsCard->addChild<DetailRow>("Layout Features");
        m_rowLayoutFeatures->setMultiline(true);
        m_rowLocation = detailsCard->addChild<DetailRow>("File", std::string(), false);

        // Repository font detail body
        m_repoBody = wrapper->addChild<ColumnLayout>();
        m_repoBody->setSpacing(metrics::sectionSpacing);
        m_repoBody->setLayoutHints({.fillWidth = true});
        m_repoBody->setVisible(false);

        auto* repoCard = m_repoBody->addChild<Card>(Card::Style::Padded);
        auto* repoBadges = repoCard->addChild<RowLayout>();
        repoBadges->setSpacing(metrics::s);
        repoBadges->setLayoutHints({.fillWidth = true});
        m_repoCatBadge = repoBadges->addChild<PillBadge>();
        m_repoSrcBadge = repoBadges->addChild<PillBadge>("Repository", FmColor::UserBadgeBackground, ColorId::Highlight);
        repoBadges->addChild<View>()->setLayoutHints({.fillWidth = true});

        auto* repoTitleRow = repoCard->addChild<RowLayout>();
        repoTitleRow->setSpacing(metrics::s);
        repoTitleRow->setLayoutHints({.fillWidth = true});
        m_repoTitle = repoTitleRow->addChild<Label>();
        m_repoTitle->setFontSize(22);
        m_repoTitle->setWeight(600);
        m_repoTitle->setLayoutHints({.fillWidth = true});
        m_downloadBtn = repoTitleRow->addChild<Button>("Download & Install");
        m_downloadBtn->onClicked = [this] {
            if (onDownloadRepoItem)
                onDownloadRepoItem();
        };

        m_repoDetail = repoCard->addChild<Label>();
        m_repoDetail->setColor(ColorId::DisabledText);
        m_repoDetail->setWrap(true);
        m_repoDetail->setLayoutHints({.fillWidth = true});

        m_repoProgress = repoCard->addChild<ProgressBar>();
        m_repoProgress->setIndeterminate(true);
        m_repoProgress->setVisible(false);
        m_repoProgress->setLayoutHints({.fillWidth = true});

        m_repoPreviewSection = m_repoBody->addChild<Section>("Preview");
        auto* repoPreviewCard = m_repoPreviewSection->addChild<Card>(Card::Style::Padded);
        m_repoPreview = repoPreviewCard->addChild<PreviewCanvas>();
        m_repoPreviewSection->setVisible(false);
    }

    void showFamily(Database& db, const Family* family, int faceIndex)
    {
        m_repoBody->setVisible(false);
        if (!family || family->faces.empty()) {
            m_emptyLabel->setVisible(true);
            m_installedBody->setVisible(false);
            return;
        }
        m_emptyLabel->setVisible(false);
        m_installedBody->setVisible(true);

        m_categoryBadge->setText(categoryName(family->category));
        m_userBadge->setVisible(family->anyUser());
        m_systemBadge->setVisible(family->anySystem());
        m_monoBadge->setVisible(family->monospace);

        m_familyTitle->setText(family->name);
        m_currentFamily = family->name;
        m_currentCategory = family->category;
        m_currentLicenseGroup = family->licenseGroup;
        m_currentMonospace = family->monospace;
        m_hasCategoryOverride = db.categoryOverride(family->name).has_value();
        m_hasLicenseOverride = db.licenseOverride(family->name).has_value();
        m_hasMonoOverride = db.monoOverride(family->name).has_value();
        if (family->anyUser()) {
            m_moveScopeBtn->setText("Move to System");
            m_moveScopeBtn->setVisible(true);
        } else if (family->anySystem()) {
            m_moveScopeBtn->setText("Move to User");
            m_moveScopeBtn->setVisible(true);
        } else {
            m_moveScopeBtn->setVisible(false);
        }
        m_uninstallBtn->setEnabled(family->anyUser() || family->anySystem());

        std::vector<std::string> faceNames;
        faceNames.reserve(family->faces.size());
        for (const FaceRef& f : family->faces)
            faceNames.push_back(f.style + " (" + std::to_string(f.weight) + ")");
        m_faceCombo->setItems(std::move(faceNames));

        const int clamped = std::clamp(faceIndex, 0, int(family->faces.size()) - 1);
        m_faceCombo->setCurrentIndex(clamped);

        const FaceRef& face = family->faces[size_t(clamped)];
        m_preview->setFace(face.file, face.index);

        const FaceMetadata meta = readFaceMetadata(face.file, face.index);
        const std::string licenseBadgeText =
            m_hasLicenseOverride ? std::string(licenseGroupName(family->licenseGroup))
                                 : classifyLicense(meta);
        if (!licenseBadgeText.empty()) {
            m_licenseBadge->setText(licenseBadgeText);
            m_licenseBadge->setVisible(true);
        } else {
            m_licenseBadge->setVisible(false);
        }

        auto orDash = [](const std::string& s) { return s.empty() ? std::string("—") : s; };

        m_rowStyle->setValue(orDash(face.style));
        m_rowWeight->setValue(std::to_string(face.weight));
        m_rowSlant->setValue(face.italic ? "Italic" : "Upright");
        m_rowPostScript->setValue(orDash(face.postScriptName));
        m_rowVersion->setValue(orDash(meta.version));
        m_rowCopyright->setValue(orDash(meta.copyright));
        m_rowManufacturer->setValue(orDash(meta.manufacturer));
        m_rowDesigner->setValue(orDash(meta.designer));
        m_rowLicense->setValue(orDash(meta.license));

        const auto& parsed = db.facesOf(face.file);
        const FontFace* matched = nullptr;
        for (const FontFace& pf : parsed) {
            if ((!face.postScriptName.empty() && pf.postScriptName == face.postScriptName) || pf.index == face.index) {
                matched = &pf;
                break;
            }
        }
        if (!matched && !parsed.empty())
            matched = &parsed.front();

        std::size_t gCount = 0;
        if (matched) {
            for (const auto& [s, e] : matched->coverage)
                gCount += std::size_t(e - s) + 1;
        }
        m_rowGlyphs->setValue(std::to_string(gCount));
        m_rowColorGlyphs->setValue(meta.colorGlyphs ? "Yes" : "No");
        m_rowLayoutFeatures->setValue(orDash(meta.layoutFeatures));

        const FontLocation loc = locateFontFile(face.file);
        std::string locTag = loc.user ? "[User] " : (loc.system ? "[System] " : "");
        m_rowLocation->setValue(locTag + face.file);
        m_glyphGrid->setFont(face.file, face.index, matched);

        setScrollPosition({0, 0});
    }

    void showRepoItem(const RepoSource* source, const RepoFontItem* item, bool downloading,
                      const std::string& previewFontPath = {})
    {
        m_installedBody->setVisible(false);
        if (!source || !item) {
            m_emptyLabel->setVisible(true);
            m_repoBody->setVisible(false);
            return;
        }
        m_emptyLabel->setVisible(false);
        m_repoBody->setVisible(true);

        m_repoCatBadge->setText(item->category);
        m_repoSrcBadge->setText(source->name);
        m_repoTitle->setText(item->name);
        m_repoDetail->setText("Source: " + source->spec + "\nPackage: " + item->detail +
                              "\nFiles will be downloaded and organized into <Family>/ folders.");
        m_downloadBtn->setEnabled(!downloading);
        m_repoProgress->setVisible(downloading);

        if (!previewFontPath.empty()) {
            m_repoPreview->setFace(previewFontPath, 0);
            m_repoPreviewSection->setVisible(true);
        } else {
            m_repoPreviewSection->setVisible(false);
        }
    }

    std::function<void(int)> onFaceSelected;
    std::function<void()> onMoveScope;
    std::function<void()> onUninstall;
    std::function<void()> onDownloadRepoItem;
    std::function<void(LicenseGroup)> onLicenseChanged;
    std::function<void()> onLicenseReset;
    std::function<void(Category)> onCategoryChanged;
    std::function<void()> onCategoryReset;
    std::function<void(bool)> onMonoChanged;
    std::function<void()> onMonoReset;

protected:
    void paint(Painter& painter) override
    {
        painter.fillRect(localRect(), Theme::current().background);
    }

private:
    void openCategoryMenu()
    {
        if (m_currentFamily.empty())
            return;
        m_categoryMenu = std::make_unique<Menu>();

        static constexpr Category categories[] = {
            Category::SansSerif, Category::Serif,    Category::Display,
            Category::Script,    Category::Symbol,   Category::HandWritten,
        };
        for (Category category : categories) {
            const size_t index = m_categoryMenu->addItem(
                categoryName(category), [this, category] {
                    if (onCategoryChanged)
                        onCategoryChanged(category);
                });
            m_categoryMenu->setItemChecked(index, m_currentCategory == category);
        }
        if (m_hasCategoryOverride) {
            m_categoryMenu->addSeparator();
            m_categoryMenu->addItem("Reset to detected category", [this] {
                if (onCategoryReset)
                    onCategoryReset();
            });
        }
        m_categoryMenu->popupFor(m_categoryBadge);
    }

    void openMonoMenu()
    {
        if (m_currentFamily.empty())
            return;
        m_monoMenu = std::make_unique<Menu>();

        struct Choice
        {
            bool monospace;
            const char* label;
        };
        static constexpr Choice choices[] = {
            {true, "Fixed Width"},
            {false, "Proportional"},
        };
        for (const Choice& choice : choices) {
            const size_t index = m_monoMenu->addItem(choice.label, [this, value = choice.monospace] {
                if (onMonoChanged)
                    onMonoChanged(value);
            });
            m_monoMenu->setItemChecked(index, m_currentMonospace == choice.monospace);
        }
        if (m_hasMonoOverride) {
            m_monoMenu->addSeparator();
            m_monoMenu->addItem("Reset to detected spacing", [this] {
                if (onMonoReset)
                    onMonoReset();
            });
        }
        m_monoMenu->popupFor(m_monoBadge);
    }

    void openLicenseMenu()
    {
        if (m_currentFamily.empty())
            return;
        m_licenseMenu = std::make_unique<Menu>();

        struct Choice
        {
            LicenseGroup group;
            const char* label;
        };
        static constexpr Choice choices[] = {
            {LicenseGroup::Personal, "Personal Use"},
            {LicenseGroup::Commercial, "Commercial"},
            {LicenseGroup::OpenFont, "Open Font / OFL"},
            {LicenseGroup::Unknown, "Unknown"},
        };
        for (const Choice& choice : choices) {
            const size_t index = m_licenseMenu->addItem(choice.label, [this, group = choice.group] {
                if (onLicenseChanged)
                    onLicenseChanged(group);
            });
            m_licenseMenu->setItemChecked(index, m_currentLicenseGroup == choice.group);
        }
        if (m_hasLicenseOverride) {
            m_licenseMenu->addSeparator();
            m_licenseMenu->addItem("Reset to detected license", [this] {
                if (onLicenseReset)
                    onLicenseReset();
            });
        }
        m_licenseMenu->popupFor(m_licenseBadge);
    }

    Label* m_emptyLabel;
    ColumnLayout* m_installedBody;
    PillBadge* m_categoryBadge;
    PillBadge* m_userBadge;
    PillBadge* m_systemBadge;
    PillBadge* m_monoBadge;
    PillBadge* m_licenseBadge;
    Label* m_familyTitle;
    Button* m_moveScopeBtn;
    Button* m_uninstallBtn;
    std::unique_ptr<Menu> m_licenseMenu;
    std::unique_ptr<Menu> m_categoryMenu;
    std::unique_ptr<Menu> m_monoMenu;
    std::string m_currentFamily;
    Category m_currentCategory = Category::Other;
    LicenseGroup m_currentLicenseGroup = LicenseGroup::Unknown;
    bool m_currentMonospace = false;
    bool m_hasCategoryOverride = false;
    bool m_hasLicenseOverride = false;
    bool m_hasMonoOverride = false;
    ComboBox* m_faceCombo;
    Slider* m_sizeSlider;
    Label* m_sizeLabel;
    TextField* m_sampleField;
    PreviewCanvas* m_preview;
    DetailRow* m_rowStyle;
    DetailRow* m_rowWeight;
    DetailRow* m_rowSlant;
    DetailRow* m_rowPostScript;
    DetailRow* m_rowVersion;
    DetailRow* m_rowCopyright;
    DetailRow* m_rowManufacturer;
    DetailRow* m_rowDesigner;
    DetailRow* m_rowLicense;
    DetailRow* m_rowGlyphs;
    DetailRow* m_rowColorGlyphs;
    DetailRow* m_rowLayoutFeatures;
    DetailRow* m_rowLocation;
    GlyphGrid* m_glyphGrid;

    ColumnLayout* m_repoBody;
    PillBadge* m_repoCatBadge;
    PillBadge* m_repoSrcBadge;
    Label* m_repoTitle;
    Label* m_repoDetail;
    Button* m_downloadBtn;
    ProgressBar* m_repoProgress;
    Section* m_repoPreviewSection;
    PreviewCanvas* m_repoPreview;
};

// --- RootView: 3-pane [ 1 | 2 | 3 ] layout ---

class FontManagerWindow::RootView : public FileDropArea
{
public:
    RootView()
    {
        setClipsChildren(true);
        sidebar = addChild<Sidebar>();
        fontList = addChild<FontListPane>();
        previewPane = addChild<PreviewPane>();

        backdrop = addChild<HeaderBackdrop>(previewPane);
        header = addChild<WindowHeader>(metrics::headerHeight);
        auto* hRow = header->setContent<RowLayout>();
        hRow->setPadding({0, 0, metrics::m, 0});
        hRow->setSpacing(metrics::xs);
        hRow->addChild<View>()->setLayoutHints({.fillWidth = true});
        refreshBtn = hRow->addChild<HeaderButton>("", 28);
        refreshBtn->setGlyph("refresh", 14);
        refreshBtn->setToolTip("Rescan Fonts");

        dropOverlay = addChild<DropOverlay>();
        dropOverlay->setVisible(false);

        filter = [](const std::string& url) { return base::url::isLocalFile(url); };
        onContainsDragChanged = [this] {
            dropOverlay->setVisible(containsDrag());
            raiseChild(dropOverlay);
            requestPaint();
        };
    }

    // Every pane keeps a readable width; the window cannot be narrower than
    // their sum, so controls never spill outside it.
    static constexpr double kSidebarMinWidth = 210.0;
    static constexpr double kFontListMinWidth = 300.0;
    // Fits the badge row (scope, type, spacing, license) plus the title row.
    static constexpr double kPreviewMinWidth = 480.0;
    static constexpr double kMinimumWindowWidth =
        kSidebarMinWidth + kFontListMinWidth + kPreviewMinWidth;

    double pane1Width() const
    {
        const double w = geometry().width;
        return std::clamp(std::round(w * 0.22), kSidebarMinWidth, 300.0);
    }

    Sidebar* sidebar;
    FontListPane* fontList;
    PreviewPane* previewPane;
    HeaderBackdrop* backdrop;
    WindowHeader* header;
    HeaderButton* refreshBtn;
    DropOverlay* dropOverlay;

    int mode = 0; // 0 = Installed, 1 = Repositories
    CategoryFilter categoryFilter = CategoryFilter::All;

    std::vector<RepoSource> repoSources;
    int activeRepoIndex = 0;
    std::vector<RepoFontItem> repoAllItems;
    std::vector<const RepoFontItem*> repoFilteredItems;
    int selectedRepoItem = -1;
    bool repoFetching = false;
    bool repoDownloading = false;

    std::function<void()> onLayout;

protected:
    void layout() override
    {
        FileDropArea::layout();
        const double w = geometry().width;
        const double h = geometry().height;

        // Sidebar, then the font list at 1.5x its width, then the preview.
        // When the window is near its minimum, the font list gives way first
        // and the sidebar second, so the preview keeps its usable width.
        double w1 = pane1Width();
        double w2 = std::round(w1 * 1.5);
        double w3 = std::max(0.0, w - w1 - w2);

        if (w3 < kPreviewMinWidth) {
            const double fromList = std::min(w3 < kPreviewMinWidth ? kPreviewMinWidth - w3 : 0.0,
                                             std::max(0.0, w2 - kFontListMinWidth));
            w2 -= fromList;
            w3 += fromList;
            const double fromSidebar = std::min(std::max(0.0, kPreviewMinWidth - w3),
                                                std::max(0.0, w1 - kSidebarMinWidth));
            w1 -= fromSidebar;
            w3 += fromSidebar;
        }

        sidebar->setGeometry({0, 0, w1, h});
        fontList->setGeometry({w1, 0, w2, h});
        previewPane->setGeometry({w1 + w2, 0, w3, h});

        backdrop->setGeometry({w1, 0, std::max(0.0, w - w1), metrics::headerHeight});
        header->setGeometry({0, 0, w, metrics::headerHeight});
        dropOverlay->setGeometry(localRect());

        if (onLayout)
            onLayout();
    }
};

// --- FontManagerWindow ---

FontManagerWindow::FontManagerWindow(std::vector<std::string> initialFiles)
    : m_window(std::make_unique<Window>())
    , m_toast(std::make_unique<Toast>(m_window.get()))
    , m_previewCache(std::make_unique<FontPreviewCache>())
{
    m_window->setTitle("Font Manager");
    m_window->resize({1080, 680});
    m_window->setMinimumSize({RootView::kMinimumWindowWidth, 520});
    m_window->setRestoresSize("main");

    auto root = std::make_unique<RootView>();
    m_root = root.get();
    m_root->fontList->setPreviewCache(m_previewCache.get());
    m_root->repoSources = FontRepository::loadSources();
    m_root->sidebar->setRepoSources(m_root->repoSources, 0);
    m_window->setContentView(std::move(root));

    m_root->onLayout = [this] { updateBackground(); };
    m_window->onStatesChanged = [this] {
        updateBackground();
        m_root->requestLayout();
        m_root->requestPaint();
    };
    m_window->onActiveChanged = [this] {
        updateBackground();
        m_window->requestLayout();
        m_root->requestPaint();
    };

    m_window->addShortcut(ControlModifier, key::letter('f'), [this] { m_root->fontList->focusSearch(); });
    m_window->addShortcut(ControlModifier, key::letter('o'), [this] { openFilePicker(); });
    m_window->addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });

    m_root->refreshBtn->onClicked = [this] {
        if (m_root->mode == 0)
            rescanDatabase();
        else if (m_root->sidebar->onRepoSelected)
            m_root->sidebar->onRepoSelected(m_root->activeRepoIndex);
    };

    m_root->sidebar->onModeChanged = [this](int idx) { setMode(idx); };
    m_root->sidebar->onCollectionSelected = [this](CollectionId) { applyFilter(); };
    m_root->sidebar->onInstallFont = [this] { openFilePicker(); };
    m_root->sidebar->onAddRepo = [this] { openAddRepoDialog(); };
    m_root->sidebar->onRemoveRepo = [this](int repoIdx) { confirmRemoveRepo(repoIdx); };
    m_root->sidebar->onRepoSelected = [this](int repoIdx) {
        if (repoIdx < 0 || repoIdx >= int(m_root->repoSources.size()))
            return;
        m_root->activeRepoIndex = repoIdx;
        m_root->repoFetching = true;
        m_root->repoAllItems.clear();
        m_root->repoFilteredItems.clear();
        m_root->selectedRepoItem = -1;
        const RepoSource& src = m_root->repoSources[size_t(repoIdx)];
        m_root->fontList->setRepoData(src.name, "Fetching catalog...", &m_root->repoFilteredItems, -1);
        m_root->previewPane->showRepoItem(nullptr, nullptr, false);

        FontRepository::fetchCatalog(src, [this, repoIdx](RepoFetchResult res) {
            if (m_root->activeRepoIndex != repoIdx)
                return;
            m_root->repoFetching = false;
            if (!res.ok) {
                m_root->fontList->setRepoData(m_root->repoSources[size_t(repoIdx)].name,
                                              "Error: " + res.error, &m_root->repoFilteredItems, -1);
                showToast(res.error);
                return;
            }
            m_root->repoAllItems = std::move(res.items);
            applyFilter();
        });
    };

    m_root->fontList->onQueryChanged = [this] { applyFilter(); };
    m_root->fontList->onFilterButtonClicked = [this](View* anchor) {
        m_filterMenu = std::make_unique<Menu>();
        for (int i = 0; i <= int(CategoryFilter::Monospace); ++i) {
            const auto cf = CategoryFilter(i);
            m_filterMenu->addItem(categoryFilterName(cf), [this, cf] {
                m_root->categoryFilter = cf;
                m_root->fontList->setCategoryFilterActive(cf != CategoryFilter::All);
                applyFilter();
            });
        }
        m_filterMenu->popupFor(anchor);
    };
    m_root->fontList->onPreviewCacheUpdated = [this] {
        if (m_root->mode != 1 || m_root->selectedRepoItem < 0 ||
            m_root->selectedRepoItem >= int(m_root->repoFilteredItems.size()))
            return;
        const RepoFontItem* it = m_root->repoFilteredItems[size_t(m_root->selectedRepoItem)];
        const std::string previewPath = m_previewCache ? m_previewCache->localPath(it->id) : std::string();
        m_root->previewPane->showRepoItem(&m_root->repoSources[size_t(m_root->activeRepoIndex)],
                                        it, m_root->repoDownloading, previewPath);
    };
    m_root->fontList->onRowSelected = [this](int idx) {
        if (m_root->mode == 0) {
            selectFamily(idx);
        } else {
            if (idx < 0 || idx >= int(m_root->repoFilteredItems.size()))
                return;
            m_root->selectedRepoItem = idx;
            m_root->fontList->setSelected(idx);
            const RepoFontItem* it = m_root->repoFilteredItems[size_t(idx)];
            const std::string previewPath = m_previewCache ? m_previewCache->localPath(it->id) : std::string();
            m_root->previewPane->showRepoItem(&m_root->repoSources[size_t(m_root->activeRepoIndex)],
                                            it, m_root->repoDownloading, previewPath);
        }
    };

    m_root->previewPane->onFaceSelected = [this](int faceIdx) { selectFace(faceIdx); };
    m_root->previewPane->onMoveScope = [this] {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        confirmMoveScope(m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]]);
    };
    m_root->previewPane->onUninstall = [this] {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        confirmUninstall(m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]]);
    };
    m_root->previewPane->onLicenseChanged = [this](LicenseGroup group) {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_confirmDialog = std::make_unique<ConfirmDialog>(
            m_window.get(), "Change license category?",
        "Set the license category of \"" + name + "\" to \"" + licenseGroupName(group)
            + "\"?\n\nLicense information is important. This only changes how this app groups "
              "the font; it does not modify the font file or its actual license terms. Make "
              "sure this matches the font's real license.");
        m_confirmDialog->setConfirmText("Change");
        m_confirmDialog->onAccepted = [this, name, group] {
            m_database.setLicenseOverride(name, group);
            m_root->sidebar->updateCounts(m_database);
            m_pendingSelectFamily = name;
            applyFilter();
        };
        m_confirmDialog->show();
    };
    m_root->previewPane->onLicenseReset = [this] {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_database.clearLicenseOverride(name);
        m_root->sidebar->updateCounts(m_database);
        m_pendingSelectFamily = name;
        applyFilter();
    };
    m_root->previewPane->onCategoryChanged = [this](Category category) {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_confirmDialog = std::make_unique<ConfirmDialog>(
            m_window.get(), "Move to another collection?",
            "Move \"" + name + "\" to the \"" + categoryName(category)
                + "\" collection?\n\nThis only changes how this app organizes the font. It does "
                  "not modify the font file.");
        m_confirmDialog->setConfirmText("Move");
        m_confirmDialog->onAccepted = [this, name, category] {
            m_database.setCategoryOverride(name, category);
            m_root->sidebar->updateCounts(m_database);
            m_pendingSelectFamily = name;
            applyFilter();
        };
        m_confirmDialog->show();
    };
    m_root->previewPane->onCategoryReset = [this] {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_database.clearCategoryOverride(name);
        m_root->sidebar->updateCounts(m_database);
        m_pendingSelectFamily = name;
        applyFilter();
    };
    m_root->previewPane->onMonoChanged = [this](bool monospace) {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_confirmDialog = std::make_unique<ConfirmDialog>(
            m_window.get(), "Change fixed width?",
            "Mark \"" + name + "\" as " + (monospace ? "fixed width" : "proportional")
                + "?\n\nThis only changes how this app filters the font. It does not modify the "
                  "font file.");
        m_confirmDialog->setConfirmText("Change");
        m_confirmDialog->onAccepted = [this, name, monospace] {
            m_database.setMonoOverride(name, monospace);
            m_root->sidebar->updateCounts(m_database);
            m_pendingSelectFamily = name;
            applyFilter();
        };
        m_confirmDialog->show();
    };
    m_root->previewPane->onMonoReset = [this] {
        if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
            return;
        const std::string name =
            m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;
        m_database.clearMonoOverride(name);
        m_root->sidebar->updateCounts(m_database);
        m_pendingSelectFamily = name;
        applyFilter();
    };
    m_root->previewPane->onDownloadRepoItem = [this] {
        if (m_root->repoDownloading || m_root->selectedRepoItem < 0 ||
            m_root->selectedRepoItem >= int(m_root->repoFilteredItems.size()))
            return;
        const RepoSource& src = m_root->repoSources[size_t(m_root->activeRepoIndex)];
        const RepoFontItem item = *m_root->repoFilteredItems[size_t(m_root->selectedRepoItem)];
        m_root->repoDownloading = true;
        const std::string previewPath = m_previewCache ? m_previewCache->localPath(item.id) : std::string();
        m_root->previewPane->showRepoItem(&src, &item, true, previewPath);

        FontRepository::downloadItem(src, item, [this, item](RepoDownloadResult res) {
            m_root->repoDownloading = false;
            if (m_root->mode == 1 && m_root->selectedRepoItem >= 0 &&
                m_root->selectedRepoItem < int(m_root->repoFilteredItems.size())) {
                const RepoFontItem* cur = m_root->repoFilteredItems[size_t(m_root->selectedRepoItem)];
                const std::string curPreview = m_previewCache ? m_previewCache->localPath(cur->id) : std::string();
                m_root->previewPane->showRepoItem(&m_root->repoSources[size_t(m_root->activeRepoIndex)],
                                                cur, false, curPreview);
            }
            if (!res.ok) {
                showToast(res.error);
                return;
            }
            openInstallFiles(res.fontFiles);
        });
    };

    m_root->onDropped = [this](const std::vector<std::string>& urls) { handleDroppedUrls(urls); };

    rescanDatabase();
    if (!initialFiles.empty())
        openInstallFiles(initialFiles);
}

FontManagerWindow::~FontManagerWindow() = default;

void FontManagerWindow::show()
{
    m_window->show();
}

void FontManagerWindow::rescanDatabase(const std::string& selectFamilyName)
{
    if (m_scanning)
        return;
    m_scanning = true;
    if (!selectFamilyName.empty())
        m_pendingSelectFamily = selectFamilyName;
    else if (m_selectedFiltered >= 0 && m_selectedFiltered < int(m_filteredIndices.size()))
        m_pendingSelectFamily = m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]].name;

    m_scanJob = m_pool.run(
        [] {
            Database db;
            db.scan();
            return db;
        },
        [this](Database db) {
            m_scanning = false;
            m_database = std::move(db);
            m_root->sidebar->updateCounts(m_database);
            applyFilter();
        });
}

void FontManagerWindow::applyFilter()
{
    const std::string q = m_root->fontList->queryLower();
    if (m_root->mode == 0) {
        const CollectionId cid = m_root->sidebar->selectedCollection();
        const CategoryFilter cf = m_root->categoryFilter;

        m_filteredIndices.clear();
        const auto& families = m_database.families();
        for (size_t i = 0; i < families.size(); ++i) {
            const Family& fam = families[i];
            if (!matchesCollection(fam, cid) || !matchesCategoryFilter(fam, cf))
                continue;
            if (!q.empty() && lowercased(fam.name).find(q) == std::string::npos)
                continue;
            m_filteredIndices.push_back(i);
        }

        int nextSelect = m_filteredIndices.empty() ? -1 : 0;
        if (!m_pendingSelectFamily.empty()) {
            for (size_t i = 0; i < m_filteredIndices.size(); ++i) {
                if (families[m_filteredIndices[i]].name == m_pendingSelectFamily) {
                    nextSelect = int(i);
                    break;
                }
            }
            m_pendingSelectFamily.clear();
        }

        m_selectedFiltered = nextSelect;
        m_root->fontList->setInstalledData(m_root->sidebar->selectedCollectionTitle(),
                                           &m_database, &m_filteredIndices, m_selectedFiltered);
        selectFamily(m_selectedFiltered);
    } else {
        m_root->repoFilteredItems.clear();
        for (const RepoFontItem& item : m_root->repoAllItems) {
            if (!matchesRepoCategoryFilter(item, m_root->categoryFilter))
                continue;
            if (q.empty() || lowercased(item.name).find(q) != std::string::npos ||
                lowercased(item.category).find(q) != std::string::npos) {
                m_root->repoFilteredItems.push_back(&item);
            }
        }
        const int nextSel = m_root->repoFilteredItems.empty() ? -1 : 0;
        m_root->selectedRepoItem = nextSel;
        const RepoSource& src = m_root->repoSources[size_t(m_root->activeRepoIndex)];
        const std::string sub = std::to_string(m_root->repoFilteredItems.size()) + " fonts";
        m_root->fontList->setRepoData(src.name, sub, &m_root->repoFilteredItems, nextSel);
        const RepoFontItem* nextItem = nextSel >= 0 ? m_root->repoFilteredItems[size_t(nextSel)] : nullptr;
        const std::string previewPath = (nextItem && m_previewCache) ? m_previewCache->localPath(nextItem->id) : std::string();
        m_root->previewPane->showRepoItem(&src, nextItem, m_root->repoDownloading, previewPath);
    }
}

void FontManagerWindow::selectFamily(int filteredIndex)
{
    if (filteredIndex < 0 || filteredIndex >= int(m_filteredIndices.size())) {
        m_selectedFiltered = -1;
        m_root->fontList->setSelected(-1);
        m_root->previewPane->showFamily(m_database, nullptr, 0);
        return;
    }
    m_selectedFiltered = filteredIndex;
    m_root->fontList->setSelected(filteredIndex);
    const Family& fam = m_database.families()[m_filteredIndices[size_t(filteredIndex)]];
    m_selectedFace = fam.defaultFace;
    m_root->previewPane->showFamily(m_database, &fam, m_selectedFace);
}

void FontManagerWindow::selectFace(int faceIndex)
{
    if (m_selectedFiltered < 0 || m_selectedFiltered >= int(m_filteredIndices.size()))
        return;
    const Family& fam = m_database.families()[m_filteredIndices[size_t(m_selectedFiltered)]];
    m_selectedFace = faceIndex;
    m_root->previewPane->showFamily(m_database, &fam, m_selectedFace);
}

void FontManagerWindow::setMode(int modeIndex)
{
    m_root->mode = modeIndex;
    if (modeIndex == 1 && m_root->repoAllItems.empty() && !m_root->repoFetching) {
        if (m_root->sidebar->onRepoSelected)
            m_root->sidebar->onRepoSelected(m_root->activeRepoIndex);
    } else {
        applyFilter();
    }
}

void FontManagerWindow::openFilePicker()
{
    m_fileChooser = std::make_unique<FileChooser>(m_window.get());
    m_fileChooser->setMode(FileChooser::Mode::OpenFiles);
    m_fileChooser->setTitle("Select Font Files");
    m_fileChooser->setAcceptLabel("Install");
    m_fileChooser->setFilters({
        FileChooser::Filter::fromNameFilter("Font files (*.ttf *.otf *.ttc *.otc)"),
    });
    m_fileChooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) {
        openInstallFiles(paths);
    };
    m_fileChooser->open();
}

void FontManagerWindow::handleDroppedUrls(const std::vector<std::string>& urls)
{
    std::vector<std::string> localPaths;
    for (const std::string& url : urls) {
        if (const auto path = cutefish::base::url::toLocalFile(url))
            localPaths.push_back(*path);
    }
    openInstallFiles(localPaths);
}

void FontManagerWindow::openInstallFiles(const std::vector<std::string>& paths)
{
    const std::vector<std::string> fontFiles = Installer::collectFontFiles(paths);
    if (fontFiles.empty()) {
        showToast("No valid .ttf, .otf, .ttc, or .otc font files found.");
        return;
    }

    m_installDialog = std::make_unique<InstallDialog>(m_window.get(), fontFiles, Scope::User);
    m_installDialog->onInstalled = [this](const InstallOutcome& outcome) {
        const std::string focusFamily = outcome.families.empty() ? std::string() : outcome.families.front();
        const size_t n = outcome.installed.size();
        showToast("Installed " + std::to_string(n) + (n == 1 ? " font file." : " font files."));
        m_root->sidebar->setMode(0);
        m_root->mode = 0;
        rescanDatabase(focusFamily);
    };
    m_installDialog->show();
}

void FontManagerWindow::confirmUninstall(const Family& family)
{
    const bool hasUser = family.anyUser();
    const bool hasSystem = family.anySystem();
    if (!hasUser && !hasSystem)
        return;

    const Scope scope = hasUser ? Scope::User : Scope::System;
    const std::string scopeText = scope == Scope::User ? "your user fonts folder" : "the system fonts folder";

    m_confirmDialog = std::make_unique<ConfirmDialog>(
        m_window.get(),
        "Uninstall \"" + family.name + "\"?",
        "This removes the font files for \"" + family.name + "\" from " + scopeText + ".");
    m_confirmDialog->setConfirmText("Uninstall");
    m_confirmDialog->setDestructive(true);
    const Family copyFamily = family;
    m_confirmDialog->onAccepted = [this, copyFamily, scope] {
        performUninstall(copyFamily, scope);
    };
    m_confirmDialog->show();
}

void FontManagerWindow::performUninstall(const Family& family, Scope scope)
{
    std::vector<std::string> targets;
    for (const FileRef& f : family.files) {
        if ((scope == Scope::User && f.user) || (scope == Scope::System && f.system))
            targets.push_back(f.path);
    }
    if (targets.empty())
        return;

    Installer::remove(targets, scope, [this, name = family.name](const InstallOutcome& outcome) {
        if (!outcome.ok) {
            showToast(outcome.error.empty() ? "Uninstall failed." : outcome.error);
            return;
        }
        showToast("Uninstalled \"" + name + "\".");
        rescanDatabase();
    });
}

void FontManagerWindow::confirmMoveScope(const Family& family)
{
    const bool hasUser = family.anyUser();
    const bool hasSystem = family.anySystem();
    if (!hasUser && !hasSystem)
        return;

    const Scope targetScope = hasUser ? Scope::System : Scope::User;
    const std::string title = targetScope == Scope::System
                                  ? "Move \"" + family.name + "\" to System?"
                                  : "Move \"" + family.name + "\" to User?";
    const std::string body = targetScope == Scope::System
                                 ? "This moves the font files for \"" + family.name +
                                       "\" from your user fonts folder to /usr/share/fonts (requires administrator authentication)."
                                 : "This moves the font files for \"" + family.name +
                                       "\" from the system fonts folder to your user fonts folder (requires administrator authentication).";

    m_confirmDialog = std::make_unique<ConfirmDialog>(m_window.get(), title, body);
    m_confirmDialog->setConfirmText(targetScope == Scope::System ? "Move to System" : "Move to User");
    m_confirmDialog->setDestructive(false);
    const Family copyFamily = family;
    m_confirmDialog->onAccepted = [this, copyFamily, targetScope] {
        performMoveScope(copyFamily, targetScope);
    };
    m_confirmDialog->show();
}

void FontManagerWindow::performMoveScope(const Family& family, Scope targetScope)
{
    std::vector<std::string> targets;
    for (const FileRef& f : family.files) {
        if ((targetScope == Scope::System && f.user) || (targetScope == Scope::User && f.system))
            targets.push_back(f.path);
    }
    if (targets.empty())
        return;

    Installer::move(targets, targetScope, [this, name = family.name, targetScope](const InstallOutcome& outcome) {
        if (!outcome.ok) {
            showToast(outcome.error.empty() ? "Move failed." : outcome.error);
            return;
        }
        showToast(targetScope == Scope::System ? "Moved \"" + name + "\" to System fonts."
                                               : "Moved \"" + name + "\" to User fonts.");
        rescanDatabase(name);
    });
}

void FontManagerWindow::openAddRepoDialog()
{
    m_addRepoDialog = std::make_unique<DialogWindow>(m_window.get(), "Add GitHub Repository", 420);
    m_addRepoDialog->setCloseVisible(false);

    auto content = std::make_unique<ColumnLayout>();
    content->setSpacing(metrics::dialogSpacing);

    auto* desc = content->addChild<Label>("Enter a GitHub repository as owner/repo or full URL:");
    desc->setWrap(true);
    desc->setLayoutHints({.fillWidth = true});

    auto* field = content->addChild<TextField>();
    field->setPlaceholder("e.g. googlefonts/roboto or https://github.com/rsms/inter");
    field->setLayoutHints({.fillWidth = true});

    auto* footer = content->addChild<RowLayout>();
    footer->setSpacing(metrics::dialogButtonSpacing);
    footer->setLayoutHints({.fillWidth = true});

    auto* cancelBtn = footer->addChild<DialogButton>("Cancel", false);
    cancelBtn->onClicked = [this] { m_addRepoDialog->close(); };
    footer->addChild<View>()->setLayoutHints({.fillWidth = true});
    auto* addBtn = footer->addChild<DialogButton>("Add", true);

    auto submit = [this, field] {
        const std::string norm = FontRepository::normalizeGitHubSpec(field->text());
        if (norm.empty()) {
            showToast("Enter a valid owner/repo or GitHub URL.");
            return;
        }
        m_addRepoDialog->close();
        const std::string id = "gh:" + norm;
        int foundIdx = -1;
        for (size_t i = 0; i < m_root->repoSources.size(); ++i) {
            if (m_root->repoSources[i].id == id) {
                foundIdx = int(i);
                break;
            }
        }
        if (foundIdx < 0) {
            m_root->repoSources.push_back({id, norm, norm, RepoSource::Kind::GitHub, false});
            FontRepository::saveCustomSources(m_root->repoSources);
            foundIdx = int(m_root->repoSources.size()) - 1;
        }
        m_root->sidebar->setRepoSources(m_root->repoSources, foundIdx);
        if (m_root->sidebar->onRepoSelected)
            m_root->sidebar->onRepoSelected(foundIdx);
    };
    addBtn->onClicked = submit;
    field->onAccepted = submit;

    m_addRepoDialog->setContentView(std::move(content));
    m_addRepoDialog->show();
    field->setFocus(FocusReason::Keyboard);
}

void FontManagerWindow::confirmRemoveRepo(int repoIdx)
{
    if (repoIdx < 0 || repoIdx >= int(m_root->repoSources.size()))
        return;
    const RepoSource source = m_root->repoSources[size_t(repoIdx)];
    if (source.builtIn)
        return;

    m_confirmDialog = std::make_unique<ConfirmDialog>(
        m_window.get(),
        "Remove \"" + source.name + "\"?",
        "This removes \"" + source.spec + "\" from your repository list.");
    m_confirmDialog->setConfirmText("Remove");
    m_confirmDialog->setDestructive(true);
    m_confirmDialog->onAccepted = [this, repoIdx, name = source.name] {
        if (repoIdx < 0 || repoIdx >= int(m_root->repoSources.size()))
            return;
        m_root->repoSources.erase(m_root->repoSources.begin() + repoIdx);
        FontRepository::saveCustomSources(m_root->repoSources);

        const bool removedActive = (m_root->activeRepoIndex == repoIdx);
        if (m_root->activeRepoIndex > repoIdx)
            --m_root->activeRepoIndex;
        if (m_root->activeRepoIndex < 0 || m_root->activeRepoIndex >= int(m_root->repoSources.size()) || removedActive)
            m_root->activeRepoIndex = 0;

        m_root->sidebar->setRepoSources(m_root->repoSources, m_root->activeRepoIndex);
        if (removedActive && m_root->mode == 1 && m_root->sidebar->onRepoSelected)
            m_root->sidebar->onRepoSelected(m_root->activeRepoIndex);

        showToast("Removed repository \"" + name + "\".");
    };
    m_confirmDialog->show();
}

void FontManagerWindow::updateBackground()
{
    const Theme& theme = Theme::current();
    const bool active = m_window->isActive();
    m_window->setBackgroundColor(
        color(active ? ColorId::TranslucentWindowBackground : ColorId::TranslucentWindowBackgroundInactive));
    if (m_root->backdrop)
        m_root->backdrop->setBaseColor(theme.background);
    const SizeF size = m_window->size();
    const double left = m_root->pane1Width();
    const double radius = theme.windowRadius;
    m_window->setBackgroundBlur({0, 0, std::min(size.width, left + radius), size.height}, radius);
}

void FontManagerWindow::showToast(const std::string& message)
{
    m_toast->show(message, Toast::Normal);
}

} // namespace fm
