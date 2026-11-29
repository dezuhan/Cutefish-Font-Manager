// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/glyph_grid.h"

#include <algorithm>
#include <cmath>

#include "base/strings.h"
#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/colors.h"

using namespace cutefish::ui;

namespace fm {

namespace {

constexpr double kCellSize = 40;
constexpr double kCellGap = 6;
constexpr int kMaxGlyphs = 96;

} // namespace

GlyphGrid::GlyphGrid()
{
    setLayoutHints({.fillWidth = true});
}

GlyphGrid::~GlyphGrid() = default;

void GlyphGrid::setFont(const std::string& path, int index, const FontFace* face)
{
    m_path = path;
    m_index = index;
    m_glyphs.clear();
    m_sample = path.empty() ? nullptr : std::make_unique<FontSample>(path, index);

    if (face) {
        std::string chars = face->characters(0x0021, 0x024F, kMaxGlyphs);
        if (chars.size() < 16)
            chars = face->characters(0x0021, 0xFFFF, kMaxGlyphs);
        const std::u32string u32 = cutefish::base::strings::utf8ToUtf32(chars);
        for (char32_t cp : u32) {
            std::string utf8;
            cutefish::base::strings::appendUtf8(utf8, cp);
            m_glyphs.push_back(std::move(utf8));
        }
    }

    requestLayout();
    requestPaint();
}

int GlyphGrid::columnsForWidth(double width) const
{
    return std::max(1, int(std::floor((width + kCellGap) / (kCellSize + kCellGap))));
}

SizeF GlyphGrid::sizeHint() const
{
    return {320, heightForWidth(320)};
}

double GlyphGrid::heightForWidth(double width) const
{
    if (m_glyphs.empty())
        return 36;
    const int cols = columnsForWidth(std::max(kCellSize, width));
    const int rows = int((m_glyphs.size() + size_t(cols) - 1) / size_t(cols));
    return rows * kCellSize + std::max(0, rows - 1) * kCellGap;
}

void GlyphGrid::paint(Painter& painter)
{
    if (!m_sample || !m_sample->isValid() || m_glyphs.empty())
        return;

    const double w = geometry().width;
    const int cols = columnsForWidth(std::max(kCellSize, w));
    const double cellBgRadius = Theme::current().smallRadius;
    const Color bg = color(FmColor::GlyphCellBackground);
    const Color border = color(FmColor::GlyphCellBorder);
    const Color ink = color(ColorId::Text);
    const double glyphPx = 20;

    for (size_t i = 0; i < m_glyphs.size(); ++i) {
        const int col = int(i % size_t(cols));
        const int row = int(i / size_t(cols));
        const double x = col * (kCellSize + kCellGap);
        const double y = row * (kCellSize + kCellGap);
        const RectF cell{x, y, kCellSize, kCellSize};

        painter.drawRoundedRect(cell, {cellBgRadius, 0, Corners::Circular}, bg, 1, border);
        const SizeF sz = m_sample->measure(m_glyphs[i], glyphPx);
        const double gx = x + std::round((kCellSize - sz.width) / 2.0);
        const double gy = y + std::round((kCellSize - sz.height) / 2.0);
        m_sample->draw(painter, m_glyphs[i], glyphPx, {gx, gy}, ink);
    }
}

} // namespace fm
