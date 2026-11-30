// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ui/font_file.h"
#include "ui/view.h"

namespace fm {

// Displays a grid of glyphs actually covered by the selected FontFace.
class GlyphGrid : public cutefish::ui::View
{
public:
    GlyphGrid();
    ~GlyphGrid() override;

    void setFont(const std::string& path, int index, const cutefish::ui::FontFace* face);

    cutefish::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void paint(cutefish::ui::Painter& painter) override;

private:
    int columnsForWidth(double width) const;

    std::string m_path;
    int m_index = 0;
    std::vector<char32_t> m_codepoints;
    std::unique_ptr<cutefish::ui::FontSample> m_sample;
};

} // namespace fm
