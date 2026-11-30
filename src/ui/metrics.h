// SPDX-FileCopyrightText: 2026 Khaoyu Studio
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

namespace fm::metrics {

// CutefishOS Design Rules (logical pixels unless noted).
inline constexpr double xxs = 2;
inline constexpr double xs = 4;
inline constexpr double s = 8;
inline constexpr double m = 12;
inline constexpr double l = 16;
inline constexpr double xl = 24;
inline constexpr double xxl = 32;

inline constexpr double headerHeight = 40;
inline constexpr double headerTitlePointSize = 10;

// Page margins & section rhythm.
inline constexpr double pageMargin = xl;
inline constexpr double pageTopMargin = m;
inline constexpr double sectionSpacing = xl;
inline constexpr double sectionLabelSpacing = s;

// Cards & rows.
inline constexpr double cardHorizontalPadding = l;
inline constexpr double cardVerticalPadding = m;
inline constexpr double cardSpacing = m;
inline constexpr double rowHeight = 44;
inline constexpr double controlRowHeight = 52;
inline constexpr double twoLineRowHeight = 56;
inline constexpr double fontListRowHeight = 56;

// Sidebar.
inline constexpr double sidebarDefaultWidth = 244;
inline constexpr double sidebarMinWidth = 200;
inline constexpr double sidebarMaxWidth = 320;
inline constexpr double sidebarMargin = m;
inline constexpr double sidebarTopMargin = s;
inline constexpr double sidebarItemHeight = 36;
inline constexpr double sidebarItemSpacing = xxs;
inline constexpr double searchHeight = 28;

// Dialogs.
inline constexpr double dialogPadding = l;
inline constexpr double dialogSpacing = l;
inline constexpr double dialogButtonSpacing = s;

constexpr double points(double pointSize)
{
    return pointSize * 4.0 / 3.0;
}

} // namespace fm::metrics
