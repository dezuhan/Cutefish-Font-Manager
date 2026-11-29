// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <string>

#include "ui/font_file.h"
#include "ui/view.h"

namespace fm {

// Live font specimen renderer using cutefish::ui::FontSample.
class PreviewCanvas : public cutefish::ui::View
{
public:
    PreviewCanvas();
    ~PreviewCanvas() override;

    void setFace(const std::string& path, int index);
    void setSampleText(std::string text);
    void setFontSize(double size);
    void setShowWaterfall(bool show);

    cutefish::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void paint(cutefish::ui::Painter& painter) override;

private:
    std::string m_path;
    int m_index = 0;
    std::string m_text = "The quick brown fox jumps over the lazy dog";
    double m_fontSize = 28;
    bool m_showWaterfall = true;
    std::unique_ptr<cutefish::ui::FontSample> m_sample;
};

} // namespace fm
