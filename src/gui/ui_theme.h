#pragma once

#include <windows.h>

struct Theme {
    COLORREF bg, card, card_border;
    COLORREF text, text2;
    COLORREF accent, on_accent;
    COLORREF control, control_hover, control_pressed, control_border;
    COLORREF thumb, track, grid, column_hover;
    COLORREF green, yellow, red;
    COLORREF menu_bg = 0, menu_border = 0, menu_hover = 0, menu_sep = 0;
    COLORREF menu_text = 0, menu_disabled = 0, menu_shortcut = 0, menu_check = 0;
};
