#pragma once

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <vector>

#include "ui_theme.h"

// Custom Windows 11 popup menu (flat surface, 1 px hairline border, accent checks,
// 32 px logical rows, soft CS_DROPSHADOW, 150 ms fade/slide, submenus, keyboard nav).
struct ThemedMenuItem {
    UINT id = 0;
    std::wstring label;
    std::wstring accel;
    bool enabled = true;
    bool checked = false;
    bool separator = false;
    std::vector<ThemedMenuItem> submenu;
    bool has_submenu() const { return !submenu.empty(); }
};

// Registers the app theme/fonts/scale used by every popup menu. Call after the
// theme is loaded and GDI fonts are created/recreated.
void themed_menu_set_style(const Theme* theme, HFONT label_font, HFONT accel_font,
                           HFONT icon_font, float scale);

UINT themed_menu_show(HWND owner, const std::vector<ThemedMenuItem>& items, POINT screen_pt,
                      int min_width = 0);

// Total popup height in physical pixels for the current style/scale.
int themed_menu_height(const std::vector<ThemedMenuItem>& items);
