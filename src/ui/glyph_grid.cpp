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

bool isPrintableGlyph(char32_t cp)
{
    // Skip things that draw nothing (controls, separators) or are not
    // characters at all (surrogates, noncharacters): showing them only yields
    // blank cells, and an empty shaped run can crash the text renderer.
    if (cp < 0x0021)
        return false;
    if (cp >= 0x007F && cp <= 0x009F)
        return false;
    if (cp == 0x00AD) // soft hyphen
        return false;
    if (cp == 0x2028 || cp == 0x2029) // line / paragraph separator
        return false;
    if (cp >= 0xD800 && cp <= 0xDFFF) // surrogates
        return false;
    if (cp >= 0xFDD0 && cp <= 0xFDEF) // noncharacters
        return false;
    if ((cp & 0xFFFE) == 0xFFFE) // last two of every plane
        return false;
    return true;
}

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
    m_codepoints.clear();
    m_sample = path.empty() ? nullptr : std::make_unique<FontSample>(path, index);

    if (face) {
        size_t estimated = 0;
        for (const auto& [start, end] : face->coverage) {
            if (end >= start)
                estimated += size_t(end - start) + 1;
        }
        m_codepoints.reserve(estimated);

        for (const auto& [start, end] : face->coverage) {
            for (char32_t cp = start; cp <= end; ++cp) {
                if (isPrintableGlyph(cp))
                    m_codepoints.push_back(cp);
                if (cp == end)
                    break;
            }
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
    if (m_codepoints.empty())
        return 36;
    const int cols = columnsForWidth(std::max(kCellSize, width));
    const int rows = int((m_codepoints.size() + size_t(cols) - 1) / size_t(cols));
    return rows * kCellSize + std::max(0, rows - 1) * kCellGap;
}

void GlyphGrid::paint(Painter& painter)
{
    if (!m_sample || !m_sample->isValid() || m_codepoints.empty())
        return;

    const double w = geometry().width;
    const int cols = columnsForWidth(std::max(kCellSize, w));
    const int totalRows = int((m_codepoints.size() + size_t(cols) - 1) / size_t(cols));
    const double step = kCellSize + kCellGap;

    const RectF clip = painter.clipBounds();
    const int firstRow = std::max(0, int(std::floor(clip.y / step)));
    const int lastRow = std::min(totalRows - 1, int(std::floor((clip.y + clip.height) / step)));
    if (firstRow > lastRow)
        return;

    const double cellBgRadius = Theme::current().smallRadius;
    const Color bg = color(FmColor::GlyphCellBackground);
    const Color border = color(FmColor::GlyphCellBorder);
    const Color ink = color(ColorId::Text);
    const double glyphPx = 20;

    std::string utf8;
    utf8.reserve(4);

    const size_t startIdx = size_t(firstRow) * size_t(cols);
    const size_t endIdx = std::min(m_codepoints.size(), size_t(lastRow + 1) * size_t(cols));

    for (size_t i = startIdx; i < endIdx; ++i) {
        const int col = int(i % size_t(cols));
        const int row = int(i / size_t(cols));
        const double x = col * step;
        const double y = row * step;
        const RectF cell{x, y, kCellSize, kCellSize};

        painter.drawRoundedRect(cell, {cellBgRadius, 0, Corners::Circular}, bg, 1, border);

        utf8.clear();
        cutefish::base::strings::appendUtf8(utf8, m_codepoints[i]);
        const SizeF sz = m_sample->measure(utf8, glyphPx);
        const double gx = x + std::round((kCellSize - sz.width) / 2.0);
        const double gy = y + std::round((kCellSize - sz.height) / 2.0);
        m_sample->draw(painter, utf8, glyphPx, {gx, gy}, ink);
    }
}

} // namespace fm
