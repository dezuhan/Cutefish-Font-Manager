// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/colors.h"

#include "ui/theme.h"

using namespace cutefish::ui;

namespace fm {

void addFontManagerColors(ColorMixer& mixer, const Theme& theme)
{
    const bool dark = theme.darkMode;

    mixer[FmColor::SidebarBackground] =
        withAlpha(dark ? lighter(ColorId::Background, 1.5) : darker(ColorId::Background, 1.05), 0.7);
    mixer[FmColor::SidebarItemCurrent] = withAlpha(ColorId::Text, dark ? 0.11 : 0.07);
    mixer[FmColor::SidebarItemHovered] = withAlpha(ColorId::Text, dark ? 0.06 : 0.04);
    mixer[FmColor::SidebarSearch] = dark ? withAlpha(ColorId::Text, 0.08) : ColorRecipe(ColorId::SecondBackground);

    mixer[FmColor::RowHighlight] = withAlpha(ColorId::Text, dark ? 0.05 : 0.12);
    mixer[FmColor::StandardButtonBackground] = dark ? Color::rgb(0x363636) : Color::rgb(0xFFFFFF);
    mixer[FmColor::BadgeBackground] = withAlpha(ColorId::Text, dark ? 0.09 : 0.06);
    mixer[FmColor::UserBadgeBackground] = withAlpha(ColorId::Highlight, dark ? 0.22 : 0.14);
    mixer[FmColor::SystemBadgeBackground] = withAlpha(ColorId::Text, dark ? 0.12 : 0.08);
    mixer[FmColor::DropOverlayFill] = withAlpha(ColorId::Highlight, dark ? 0.16 : 0.10);
    mixer[FmColor::DropOverlayBorder] = ColorRecipe(ColorId::Highlight);
    mixer[FmColor::GlyphCellBackground] = withAlpha(ColorId::Text, dark ? 0.04 : 0.03);
    mixer[FmColor::GlyphCellBorder] = withAlpha(ColorId::Separator, 0.65);
}

} // namespace fm
