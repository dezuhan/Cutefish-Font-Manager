// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/preview_canvas.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/theme.h"

using namespace cutefish::ui;

namespace fm {

namespace {

constexpr std::array<double, 5> kWaterfallSizes = {12, 16, 22, 30, 40};
constexpr double kWaterfallGap = 10;

} // namespace

PreviewCanvas::PreviewCanvas()
{
    setClipsChildren(true);
    setLayoutHints({.fillWidth = true});
}

PreviewCanvas::~PreviewCanvas() = default;

void PreviewCanvas::setFace(const std::string& path, int index)
{
    if (m_path == path && m_index == index && m_sample)
        return;
    m_path = path;
    m_index = index;
    m_sample = path.empty() ? nullptr : std::make_unique<FontSample>(path, index);
    requestLayout();
    requestPaint();
}

void PreviewCanvas::setSampleText(std::string text)
{
    if (m_text == text)
        return;
    m_text = std::move(text);
    requestLayout();
    requestPaint();
}

void PreviewCanvas::setFontSize(double size)
{
    const double clamped = std::clamp(size, 10.0, 96.0);
    if (std::abs(m_fontSize - clamped) < 0.1)
        return;
    m_fontSize = clamped;
    requestLayout();
    requestPaint();
}

void PreviewCanvas::setShowWaterfall(bool show)
{
    if (m_showWaterfall == show)
        return;
    m_showWaterfall = show;
    requestLayout();
    requestPaint();
}

SizeF PreviewCanvas::sizeHint() const
{
    return {320, heightForWidth(320)};
}

double PreviewCanvas::heightForWidth(double) const
{
    if (!m_sample || !m_sample->isValid())
        return 64;
    const std::string& text = m_text.empty() ? std::string("Aa Bb Cc 0123456789") : m_text;
    double h = std::ceil(m_sample->measure(text, m_fontSize).height) + 12;
    if (m_showWaterfall) {
        h += 16; // separator + gap
        for (double sz : kWaterfallSizes)
            h += std::ceil(m_sample->measure(text, sz).height) + kWaterfallGap;
    }
    return h;
}

void PreviewCanvas::paint(Painter& painter)
{
    if (!m_sample || !m_sample->isValid())
        return;

    const std::string& text = m_text.empty() ? std::string("Aa Bb Cc 0123456789") : m_text;
    const Color textColor = color(ColorId::Text);
    const Color mutedColor = color(ColorId::DisabledText);
    const double w = geometry().width;

    painter.save();
    painter.clip(localRect());

    double y = 4;
    const SizeF mainSize = m_sample->measure(text, m_fontSize);
    m_sample->draw(painter, text, m_fontSize, {0, y}, textColor);
    y += std::ceil(mainSize.height) + 12;

    if (m_showWaterfall) {
        painter.drawHorizontalLine(0, y, w, color(ColorId::Separator), 1);
        y += 14;
        for (double sz : kWaterfallSizes) {
            const SizeF s = m_sample->measure(text, sz);
            m_sample->draw(painter, text, sz, {0, y}, sz <= 16 ? mutedColor : textColor);
            y += std::ceil(s.height) + kWaterfallGap;
        }
    }

    painter.restore();
}

} // namespace fm
