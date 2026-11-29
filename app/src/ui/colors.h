// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>

#include "ui/color_provider.h"

namespace fm {

enum class FmColor : uint16_t {
    SidebarBackground = uint16_t(cutefish::ui::ColorId::ApplicationFirst),
    SidebarItemCurrent,
    SidebarItemHovered,
    SidebarSearch,

    RowHighlight,
    StandardButtonBackground,
    BadgeBackground,
    UserBadgeBackground,
    SystemBadgeBackground,
    DropOverlayFill,
    DropOverlayBorder,
    GlyphCellBackground,
    GlyphCellBorder,
};

void addFontManagerColors(cutefish::ui::ColorMixer& mixer, const cutefish::ui::Theme& theme);

[[maybe_unused]] inline const bool fontManagerColorsAdded =
    (cutefish::ui::ColorProvider::addMixer(addFontManagerColors), true);

} // namespace fm
