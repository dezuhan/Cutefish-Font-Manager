// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <optional>
#include <string>

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/view.h"

namespace fm {

// Rounded panel in ColorId::SecondBackground (bigRadius = 12, continuous corners).
class Card : public cutefish::ui::ColumnLayout
{
public:
    enum class Style {
        Padded,
        List,
    };

    explicit Card(Style style = Style::Padded);

protected:
    void paint(cutefish::ui::Painter& painter) override;
};

// Section header aligned with the card's 16 px horizontal padding.
class SectionLabel : public cutefish::ui::ColumnLayout
{
public:
    explicit SectionLabel(std::string text = {});

    cutefish::ui::Label* label() const { return m_label; }
    void setText(std::string text) { m_label->setText(std::move(text)); }

private:
    cutefish::ui::Label* m_label;
};

class Section : public cutefish::ui::ColumnLayout
{
public:
    explicit Section(std::string title = {});

    SectionLabel* title() const { return m_title; }

private:
    SectionLabel* m_title;
};

class Footnote : public SectionLabel
{
public:
    explicit Footnote(std::string text = {});
    void setColor(std::optional<cutefish::ui::ColorRecipe> color);
};

// One device pixel of ColorId::Separator, inset by cardHorizontalPadding.
class HairlineSeparator : public cutefish::ui::View
{
public:
    explicit HairlineSeparator(bool inset = true);
    cutefish::ui::SizeF sizeHint() const override { return {0, 1}; }

protected:
    void paint(cutefish::ui::Painter& painter) override;

private:
    bool m_inset;
};

// Compact pill badge (User, System, Category, etc.).
class PillBadge : public cutefish::ui::View
{
public:
    explicit PillBadge(std::string text = {},
                       cutefish::ui::ColorRecipe background = cutefish::ui::ColorRecipe(cutefish::ui::ColorId::AlternateBackground),
                       cutefish::ui::ColorRecipe foreground = cutefish::ui::ColorRecipe(cutefish::ui::ColorId::Text));

    void setText(std::string text);
    void setIcon(std::string iconName);
    void setTrailingIcon(std::string iconName);
    void setColors(cutefish::ui::ColorRecipe background, cutefish::ui::ColorRecipe foreground);

    cutefish::ui::SizeF sizeHint() const override;
    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& e) override;
    void pointerRelease(const cutefish::ui::PointerEvent& e) override;

private:
    cutefish::ui::Icon* m_icon = nullptr;
    cutefish::ui::Icon* m_trailingIcon = nullptr;
    cutefish::ui::Label* m_label;
    cutefish::ui::ColorRecipe m_background;
    cutefish::ui::ColorRecipe m_foreground;
    bool m_pressed = false;
};

// A standard 44 px (or multiline stacked) key-value row inside a list Card.
class DetailRow : public cutefish::ui::View
{
public:
    DetailRow(std::string title, std::string value = {}, bool showSeparator = true);

    void setValue(std::string value);
    void setMultiline(bool multiline);
    void setSeparatorVisible(bool visible);
    cutefish::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_value;
    bool m_multiline = false;
    bool m_showSeparator = true;
};

} // namespace fm
