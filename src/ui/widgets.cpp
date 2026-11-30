// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/widgets.h"

#include <algorithm>
#include <cmath>

#include "ui/color_mixer.h"
#include "ui/theme.h"
#include "ui/metrics.h"

using namespace cutefish::ui;

namespace fm {

Card::Card(Style style)
{
    if (style == Style::Padded) {
        setPadding({metrics::cardHorizontalPadding, metrics::cardVerticalPadding,
                    metrics::cardHorizontalPadding, metrics::cardVerticalPadding});
        setSpacing(metrics::cardSpacing);
    } else {
        setSpacing(0);
    }
    setLayoutHints({.fillWidth = true});
}

void Card::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    painter.fillRoundedRect(localRect(), theme.bigRadius, color(ColorId::SecondBackground), themeCorners());
}

SectionLabel::SectionLabel(std::string text)
{
    setPadding({metrics::cardHorizontalPadding, 0, metrics::cardHorizontalPadding, 0});
    setLayoutHints({.fillWidth = true});
    m_label = addChild<Label>(std::move(text));
    m_label->setWeight(600);
    m_label->setColor(withAlpha(ColorId::Text, 0.85));
    m_label->setLayoutHints({.fillWidth = true});
}

Section::Section(std::string title)
{
    setSpacing(metrics::sectionLabelSpacing);
    setLayoutHints({.fillWidth = true});
    m_title = addChild<SectionLabel>(std::move(title));
}

Footnote::Footnote(std::string text)
    : SectionLabel(std::move(text))
{
    label()->setWrap(true);
    label()->setWeight(400);
    label()->setFontSize(Theme::current().smallFontSize());
    label()->setColor(ColorId::DisabledText);
}

void Footnote::setColor(std::optional<ColorRecipe> colorRecipe)
{
    label()->setColor(std::move(colorRecipe).value_or(ColorId::DisabledText));
}

HairlineSeparator::HairlineSeparator(bool inset)
    : m_inset(inset)
{
    setLayoutHints({.fillWidth = true, .preferredHeight = 1});
}

void HairlineSeparator::paint(Painter& painter)
{
    const double pad = m_inset ? metrics::cardHorizontalPadding : 0.0;
    const double w = std::max(0.0, geometry().width - 2 * pad);
    if (w > 0)
        painter.drawHorizontalLine(pad, 0, w, color(ColorId::Separator), 1);
}

PillBadge::PillBadge(std::string text, ColorRecipe background, ColorRecipe foreground)
    : m_background(std::move(background))
    , m_foreground(std::move(foreground))
{
    m_label = addChild<Label>(std::move(text));
    m_label->setFontSize(Theme::current().smallFontSize());
    m_label->setWeight(500);
    m_label->setVerticallyCentered(true);
    m_label->setColor(m_foreground);
}

void PillBadge::setText(std::string text)
{
    m_label->setText(std::move(text));
    requestLayout();
}

void PillBadge::setIcon(std::string iconName)
{
    if (iconName.empty()) {
        if (m_icon)
            m_icon->setVisible(false);
        requestLayout();
        return;
    }
    if (!m_icon) {
        m_icon = addChild<Icon>(std::move(iconName), 12);
        m_icon->setColor(m_foreground);
    } else {
        m_icon->setName(std::move(iconName));
        m_icon->setVisible(true);
    }
    requestLayout();
}

void PillBadge::setTrailingIcon(std::string iconName)
{
    if (iconName.empty()) {
        if (m_trailingIcon)
            m_trailingIcon->setVisible(false);
        requestLayout();
        return;
    }
    if (!m_trailingIcon) {
        m_trailingIcon = addChild<Icon>(std::move(iconName), 12);
        m_trailingIcon->setColor(m_foreground);
    } else {
        m_trailingIcon->setName(std::move(iconName));
        m_trailingIcon->setVisible(true);
    }
    requestLayout();
}

void PillBadge::setColors(ColorRecipe background, ColorRecipe foreground)
{
    m_background = std::move(background);
    m_foreground = std::move(foreground);
    m_label->setColor(m_foreground);
    if (m_icon)
        m_icon->setColor(m_foreground);
    if (m_trailingIcon)
        m_trailingIcon->setColor(m_foreground);
    requestPaint();
}

SizeF PillBadge::sizeHint() const
{
    const SizeF s = m_label->sizeHint();
    const double iconW = (m_icon && m_icon->isVisible()) ? 12.0 + 4.0 : 0.0;
    const double trailingW = (m_trailingIcon && m_trailingIcon->isVisible()) ? 12.0 + 4.0 : 0.0;
    return {std::ceil(s.width) + 16 + iconW + trailingW, std::max(22.0, std::ceil(s.height) + 6)};
}

void PillBadge::layout()
{
    const double h = geometry().height;
    const double iconSize = 12;
    double x = 8;
    if (m_icon && m_icon->isVisible()) {
        m_icon->setGeometry({x, std::round((h - iconSize) / 2.0), iconSize, iconSize});
        x += iconSize + 4;
    }
    double trailingW = 0;
    if (m_trailingIcon && m_trailingIcon->isVisible()) {
        trailingW = iconSize + 4;
        m_trailingIcon->setGeometry({geometry().width - 8 - iconSize,
                                     std::round((h - iconSize) / 2.0), iconSize, iconSize});
    }
    m_label->setGeometry({x, 0, std::max(0.0, geometry().width - x - 8 - trailingW), h});
}

void PillBadge::paint(Painter& painter)
{
    const double r = geometry().height / 2.0;
    painter.fillRoundedRect(localRect(), r, m_background.resolve(ColorProvider::current()), Corners::Circular);
}

void PillBadge::pointerPress(const PointerEvent& e)
{
    if (e.button == MouseButton::Left) {
        m_pressed = true;
        requestPaint();
    }
}

void PillBadge::pointerRelease(const PointerEvent& e)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(e.position) && onClicked)
        onClicked();
}

DetailRow::DetailRow(std::string title, std::string value, bool showSeparator)
    : m_showSeparator(showSeparator)
{
    m_title = addChild<Label>(std::move(title));
    m_title->setWeight(500);
    m_title->setVerticallyCentered(true);

    m_value = addChild<Label>(std::move(value));
    m_value->setColor(ColorId::DisabledText);
    m_value->setTextAlignment(Label::TextAlignment::Right);
    m_value->setVerticallyCentered(true);
    m_value->setElide(Label::Elide::Middle);

    setLayoutHints({.fillWidth = true});
}

void DetailRow::setValue(std::string value)
{
    m_value->setText(std::move(value));
    requestLayout();
}

void DetailRow::setMultiline(bool multiline)
{
    if (m_multiline == multiline)
        return;
    m_multiline = multiline;
    m_title->setVerticallyCentered(!multiline);
    m_value->setWrap(multiline);
    m_value->setTextAlignment(multiline ? Label::TextAlignment::Left : Label::TextAlignment::Right);
    m_value->setVerticallyCentered(!multiline);
    m_value->setElide(multiline ? Label::Elide::None : Label::Elide::Middle);
    requestLayout();
}

void DetailRow::setSeparatorVisible(bool visible)
{
    if (m_showSeparator == visible)
        return;
    m_showSeparator = visible;
    requestPaint();
}

SizeF DetailRow::sizeHint() const
{
    return {320, heightForWidth(320)};
}

double DetailRow::heightForWidth(double width) const
{
    if (!m_multiline)
        return metrics::rowHeight;
    const double pad = metrics::cardHorizontalPadding;
    const double contentW = std::max(80.0, width - 2 * pad);
    const double titleH = std::ceil(m_title->sizeHint().height);
    const double valueH = std::ceil(m_value->heightForWidth(contentW));
    return std::max(metrics::twoLineRowHeight, 12.0 + titleH + 4.0 + valueH + 12.0);
}

void DetailRow::layout()
{
    const double pad = metrics::cardHorizontalPadding;
    const double w = geometry().width;
    const double h = geometry().height;
    if (m_multiline) {
        const double contentW = std::max(0.0, w - 2 * pad);
        const double titleH = std::ceil(m_title->sizeHint().height);
        m_title->setGeometry({pad, 10, contentW, titleH});
        const double valY = 10 + titleH + 4;
        const double valH = std::ceil(m_value->heightForWidth(std::max(1.0, contentW)));
        m_value->setGeometry({pad, valY, contentW, std::max(0.0, std::min(valH, h - valY - 10))});
    } else {
        const double titleW = std::min(std::ceil(m_title->sizeHint().width) + 8, w * 0.45);
        m_title->setGeometry({pad, 0, titleW, h});
        const double valX = pad + titleW + metrics::m;
        m_value->setGeometry({valX, 0, std::max(0.0, w - valX - pad), h});
    }
}

void DetailRow::paint(Painter& painter)
{
    if (!m_showSeparator)
        return;
    const double pad = metrics::cardHorizontalPadding;
    const double w = std::max(0.0, geometry().width - 2 * pad);
    if (w > 0)
        painter.drawHorizontalLine(pad, geometry().height - 1, w, color(ColorId::Separator), 1);
}

} // namespace fm
