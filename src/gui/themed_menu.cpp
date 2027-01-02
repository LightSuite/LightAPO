#include "themed_menu.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <windowsx.h>
#include <objidl.h>

namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>

#include "ui_text.h"

namespace {

constexpr int kMenuGlyphX = 8;
constexpr int kMenuGlyphW = 16;
constexpr int kMenuLabelX = 32;
constexpr int kMenuRightPad = 16;
constexpr int kMenuSepInset = 8;
constexpr int kMenuRowH = 32;
constexpr int kMenuSepH = 8;
constexpr int kMenuPadY = 4;
constexpr int kMenuRadius = 6;
constexpr int kMenuHoverInsetX = 4;
constexpr int kMenuHoverInsetY = 2;
constexpr int kMenuHoverRadius = 4;

const Theme* g_menu_theme = nullptr;
HFONT g_menu_label_font = nullptr;
HFONT g_menu_accel_font = nullptr;
HFONT g_menu_icon_font = nullptr;
float g_menu_scale = 1.0f;

int sc(int logical)
{
    return (int)std::lround((float)logical * g_menu_scale);
}

bool system_animations_enabled()
{
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
        return enabled != FALSE;
    return true;
}

SIZE measure_text(HFONT font, const std::wstring& text)
{
    SIZE sz{};
    if (!font || text.empty())
        return sz;
    HDC dc = GetDC(nullptr);
    if (!dc)
        return sz;
    HGDIOBJ old = SelectObject(dc, font);
    GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &sz);
    SelectObject(dc, old);
    ReleaseDC(nullptr, dc);
    return sz;
}

struct MenuPopupState {
    HWND owner = nullptr;
    const Theme* theme = nullptr;
    const std::vector<ThemedMenuItem>* items = nullptr;
    std::vector<RECT> hit_rects;
    int width = 0;
    int height = 0;
    int hover = -1;
    int pressed = -1;
    bool child_open = false;
    bool done = false;
    bool animating = false;
    uint64_t anim_start = 0;
    int anim_from_y = 0;
    int anim_to_y = 0;
    UINT result = 0;
    HWND hwnd = nullptr;
    // Hover-submenu navigation: 1 = selected, 2 = dismissed (all), 3 = back.
    int close_reason = 0;
    int pending_submenu = -1;
    int open_submenu_index = -1;
    RECT parent_rect{};
    bool has_parent_rect = false;
    RECT anchor_rect{};  // parent row that opened this submenu (screen coords)
    POINT open_cursor{};
    bool mouse_moved = false;
    bool leave_armed = false;

    int item_at(POINT pt) const
    {
        if (!items)
            return -1;
        for (size_t i = 0; i < hit_rects.size() && i < items->size(); ++i) {
            const RECT& r = hit_rects[i];
            if (r.right <= r.left)
                continue;
            if (pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom)
                return static_cast<int>(i);
        }
        return -1;
    }

    int step_enabled(int from, int dir) const
    {
        if (!items || items->empty())
            return -1;
        const int n = (int)items->size();
        int i = from < 0 ? (dir > 0 ? -1 : n) : from;
        for (int step = 0; step < n; ++step) {
            i = (i + dir + n) % n;
            if (!(*items)[i].separator && (*items)[i].enabled)
                return i;
        }
        return -1;
    }
};

void menu_layout(const std::vector<ThemedMenuItem>& items, int min_width, int& width, int& height,
                 std::vector<RECT>& rects)
{
    const int row_h = sc(kMenuRowH);
    const int sep_h = sc(kMenuSepH);
    const int pad_y = sc(kMenuPadY);
    int max_w = sc(std::max(0, min_width));
    for (const ThemedMenuItem& e : items) {
        if (e.separator)
            continue;
        int w = sc(kMenuLabelX) + measure_text(g_menu_label_font, e.label).cx + sc(kMenuRightPad);
        if (!e.accel.empty())
            w += sc(20) + measure_text(g_menu_accel_font, e.accel).cx;
        if (e.has_submenu())
            w += sc(28);
        max_w = std::max(max_w, w);
    }
    max_w = std::max(max_w, sc(140));
    width = max_w;
    rects.assign(items.size(), RECT{0, 0, 0, 0});
    int y = pad_y;
    for (size_t i = 0; i < items.size(); ++i) {
        const ThemedMenuItem& e = items[i];
        const int h = e.separator ? sep_h : row_h;
        rects[i] = RECT{sc(4), y, width - sc(4), y + h};
        y += h;
    }
    height = y + pad_y;
}

void rounded_path(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float radius)
{
    float d = radius * 2.0f;
    if (d > w) d = w;
    if (d > h) d = h;
    if (d <= 0.0f) {
        path.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void menu_draw_text(HDC dc, HFONT font, const std::wstring& text, const RECT& rect, UINT fmt,
                    COLORREF color)
{
    const UINT final_fmt = fmt | DT_NOPREFIX | DT_SINGLELINE;
    if (ui_text_draw(dc, text, rect, final_fmt, font, color))
        return;
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT r = rect;
    DrawTextW(dc, text.c_str(), (int)text.size(), &r, final_fmt);
    SelectObject(dc, old);
}

void menu_paint_window(HWND hwnd, MenuPopupState& st)
{
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    if (!dc)
        return;
    HDC mem = CreateCompatibleDC(dc);
    if (!mem) {
        EndPaint(hwnd, &ps);
        return;
    }
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = st.width;
    bmi.bmiHeader.biHeight = -st.height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp) {
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return;
    }
    HGDIOBJ old_bmp = SelectObject(mem, bmp);

    const Theme& th = *st.theme;
    auto gp = [](COLORREF c) {
        return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c));
    };
    const int radius = sc(kMenuRadius);
    {
        Gdiplus::Graphics g(mem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.Clear(gp(th.menu_bg));
        Gdiplus::GraphicsPath surface;
        rounded_path(surface, 0.5f, 0.5f, (float)st.width - 1.0f, (float)st.height - 1.0f,
                     (float)radius);
        Gdiplus::SolidBrush bg(gp(th.menu_bg));
        g.FillPath(&bg, &surface);
        Gdiplus::Pen border(gp(th.menu_border), 1.0f);
        g.DrawPath(&border, &surface);

        for (size_t i = 0; i < st.items->size(); ++i) {
            const ThemedMenuItem& e = (*st.items)[i];
            const RECT& row = st.hit_rects[i];
            if (e.separator) {
                const int mid = (row.top + row.bottom) / 2;
                const int inset = sc(kMenuSepInset);
                const int thickness = std::max(1, sc(1));
                Gdiplus::SolidBrush sep(gp(th.menu_sep));
                g.FillRectangle(&sep, inset, mid, st.width - inset * 2, thickness);
                continue;
            }
            const bool hovered = (int)i == st.hover && e.enabled;
            if (hovered) {
                const int ix = sc(kMenuHoverInsetX);
                const int iy = sc(kMenuHoverInsetY);
                Gdiplus::GraphicsPath pill;
                rounded_path(pill, (float)(row.left + ix), (float)(row.top + iy),
                             (float)(row.right - row.left - ix * 2),
                             (float)(row.bottom - row.top - iy * 2),
                             (float)sc(kMenuHoverRadius));
                Gdiplus::SolidBrush hb(gp(th.menu_hover));
                g.FillPath(&hb, &pill);
            }
        }
    }
    GdiFlush();

    for (size_t i = 0; i < st.items->size(); ++i) {
        const ThemedMenuItem& e = (*st.items)[i];
        if (e.separator)
            continue;
        const RECT& row = st.hit_rects[i];
        const COLORREF ink = e.enabled ? th.menu_text : th.menu_disabled;
        if (e.checked) {
            RECT check_rect{sc(kMenuGlyphX), row.top, sc(kMenuGlyphX + kMenuGlyphW), row.bottom};
            menu_draw_text(mem, g_menu_icon_font, L"\uE73E", check_rect,
                           DT_CENTER | DT_VCENTER, e.enabled ? th.menu_check : th.menu_disabled);
        }
        int right_reserve = sc(12);
        if (!e.accel.empty())
            right_reserve = sc(16) + measure_text(g_menu_accel_font, e.accel).cx + sc(16);
        else if (e.has_submenu())
            right_reserve = sc(34);
        RECT label_rect{sc(kMenuLabelX), row.top, st.width - right_reserve, row.bottom};
        menu_draw_text(mem, g_menu_label_font, e.label, label_rect,
                       DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS, ink);
        if (!e.accel.empty()) {
            RECT accel_rect{row.left, row.top, st.width - sc(16), row.bottom};
            menu_draw_text(mem, g_menu_accel_font, e.accel, accel_rect, DT_RIGHT | DT_VCENTER,
                           e.enabled ? th.menu_shortcut : th.menu_disabled);
        }
        if (e.has_submenu()) {
            RECT chev{st.width - sc(26), row.top, st.width - sc(8), row.bottom};
            menu_draw_text(mem, g_menu_icon_font, L"\uE76C", chev, DT_CENTER | DT_VCENTER,
                           th.menu_check);
        }
    }
    GdiFlush();
    BitBlt(dc, 0, 0, st.width, st.height, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

const wchar_t* menu_class_name()
{
    return L"LightAPO.ThemedMenu";
}

UINT menu_run(HWND owner, const std::vector<ThemedMenuItem>& items, POINT screen_pt,
              int min_width, const RECT* parent_rect, const RECT* anchor_rect,
              int* close_reason);

bool is_menu_window(HWND hwnd)
{
    wchar_t name[64]{};
    return hwnd && GetClassNameW(hwnd, name, 64) && lstrcmpW(name, menu_class_name()) == 0;
}

// True when the cursor is over an ancestor menu, away from the row that opened this one.
bool menu_cursor_left_branch(HWND hwnd, const MenuPopupState& st)
{
    POINT cur{};
    if (!st.has_parent_rect || !GetCursorPos(&cur) || PtInRect(&st.anchor_rect, cur))
        return false;
    const HWND under = WindowFromPoint(cur);
    return under != hwnd && is_menu_window(under);
}

void menu_activate_submenu(HWND hwnd, MenuPopupState& st, int index)
{
    if (!st.items || index < 0 || index >= (int)st.items->size())
        return;
    const ThemedMenuItem& e = (*st.items)[index];
    if (!e.has_submenu())
        return;
    KillTimer(hwnd, 2);
    st.pending_submenu = -1;
    const RECT& row = st.hit_rects[index];
    POINT screen_left{0, 0};
    ClientToScreen(hwnd, &screen_left);
    POINT anchor{screen_left.x + st.width - sc(2), screen_left.y + row.top - sc(4)};
    RECT parent_rect{};
    const bool has_parent = GetWindowRect(hwnd, &parent_rect) != FALSE;
    const RECT anchor_row{parent_rect.left, screen_left.y + row.top, parent_rect.right,
                          screen_left.y + row.bottom};
    st.child_open = true;
    st.open_submenu_index = index;
    int child_reason = 2;
    const UINT child_cmd = menu_run(st.owner, e.submenu, anchor, 160,
                                    has_parent ? &parent_rect : nullptr, &anchor_row,
                                    &child_reason);
    st.child_open = false;
    st.open_submenu_index = -1;
    if (child_reason == 3) {
        // Back to this parent (hover/Left/Esc in child): keep the chain open.
        if (IsWindow(hwnd)) {
            SetCapture(hwnd);
            // Captured windows receive no WM_SETCURSOR: re-assert the popup arrow
            // so the UI thread does not keep a stale cursor from behind it.
            SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
            SetFocus(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            // Resync hover with the cursor, which may already be on another item.
            POINT cur{};
            if (!st.done && GetCursorPos(&cur)) {
                const HWND under = WindowFromPoint(cur);
                POINT pt = cur;
                ScreenToClient(hwnd, &pt);
                if (is_menu_window(under) && !(under == hwnd && st.item_at(pt) == index))
                    SendMessageW(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(pt.x, pt.y));
            }
        }
        return;
    }
    st.result = child_cmd;
    st.close_reason = child_reason == 1 ? 1 : 2;
    st.done = true;
    if (IsWindow(hwnd))
        DestroyWindow(hwnd);
}

LRESULT CALLBACK menu_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    MenuPopupState* st = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        st = static_cast<MenuPopupState*>(cs->lpCreateParams);
        st->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
    } else {
        st = reinterpret_cast<MenuPopupState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!st)
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    switch (msg) {
    case WM_NCHITTEST:
        return HTCLIENT;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        menu_paint_window(hwnd, *st);
        return 0;
    case WM_TIMER: {
        if (wparam == 2) {
            if (!st->child_open && st->pending_submenu >= 0 &&
                st->hover == st->pending_submenu) {
                const int idx = st->pending_submenu;
                KillTimer(hwnd, 2);
                st->pending_submenu = -1;
                if (idx >= 0 && idx < (int)st->items->size() &&
                    (*st->items)[idx].enabled && (*st->items)[idx].has_submenu())
                    menu_activate_submenu(hwnd, *st, idx);
            }
            return 0;
        }
        if (wparam == 3) {
            KillTimer(hwnd, 3);
            st->leave_armed = false;
            if (!st->child_open && menu_cursor_left_branch(hwnd, *st)) {
                st->close_reason = 3;
                st->done = true;
                DestroyWindow(hwnd);
            }
            return 0;
        }
        if (wparam != 1 || !st->animating)
            return 0;
        const uint64_t elapsed = GetTickCount64() - st->anim_start;
        const double t = std::min(1.0, (double)elapsed / 150.0);
        const double ease = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
        const int alpha = std::min(255, std::max(1, 1 + (int)(254.0 * ease + 0.5)));
        const int y = st->anim_from_y + (int)((st->anim_to_y - st->anim_from_y) * ease + 0.5);
        RECT wr{};
        GetWindowRect(hwnd, &wr);
        SetWindowPos(hwnd, HWND_TOPMOST, wr.left, y, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE);
        SetLayeredWindowAttributes(hwnd, 0, (BYTE)alpha, LWA_ALPHA);
        if (t >= 1.0) {
            KillTimer(hwnd, 1);
            st->animating = false;
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        // While captured no WM_SETCURSOR arrives; keep the popup arrow on hover.
        SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
        POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        // Ignore the synthetic move Windows sends when a popup appears under a still cursor.
        POINT cur{};
        GetCursorPos(&cur);
        if (cur.x != st->open_cursor.x || cur.y != st->open_cursor.y)
            st->mouse_moved = true;
        // Short delay so a diagonal move toward the submenu does not close it.
        if (st->mouse_moved && menu_cursor_left_branch(hwnd, *st)) {
            if (!st->leave_armed) {
                st->leave_armed = true;
                SetTimer(hwnd, 3, 200, nullptr);
            }
        } else if (st->leave_armed) {
            st->leave_armed = false;
            KillTimer(hwnd, 3);
        }
        const int idx = st->item_at(pt);
        const int hover = (idx >= 0 && !(*st->items)[idx].separator && (*st->items)[idx].enabled)
                              ? idx
                              : -1;
        if (hover != st->hover) {
            st->hover = hover;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        if (hover >= 0 && (*st->items)[hover].has_submenu()) {
            if (st->pending_submenu != hover) {
                st->pending_submenu = hover;
                SetTimer(hwnd, 2, 150, nullptr);
            }
        } else {
            st->pending_submenu = -1;
            KillTimer(hwnd, 2);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        if (st->child_open)
            return 0;
        POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        const int idx = st->item_at(pt);
        if (msg == WM_RBUTTONDOWN || idx < 0 || !(*st->items)[idx].enabled ||
            (*st->items)[idx].separator) {
            if (st->has_parent_rect) {
                POINT spt = pt;
                ClientToScreen(hwnd, &spt);
                if (PtInRect(&st->parent_rect, spt)) {
                    st->close_reason = 3;
                    st->done = true;
                    DestroyWindow(hwnd);
                    return 0;
                }
            }
            st->close_reason = 2;
            st->done = true;
            DestroyWindow(hwnd);
            return 0;
        }
        st->pressed = idx;
        st->hover = idx;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        if (st->child_open)
            return 0;
        POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        const int idx = st->item_at(pt);
        if (st->pressed >= 0 && idx == st->pressed && idx >= 0 &&
            (*st->items)[idx].enabled && !(*st->items)[idx].separator) {
            if ((*st->items)[idx].has_submenu()) {
                menu_activate_submenu(hwnd, *st, idx);
                return 0;
            }
            st->result = (*st->items)[idx].id;
            st->close_reason = 1;
            st->done = true;
            DestroyWindow(hwnd);
            return 0;
        }
        st->pressed = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (st->child_open)
            return 0;
        switch (wparam) {
        case VK_ESCAPE:
            st->close_reason = st->has_parent_rect ? 3 : 2;
            st->done = true;
            DestroyWindow(hwnd);
            return 0;
        case VK_UP:
        case VK_DOWN:
            st->hover = st->step_enabled(st->hover, wparam == VK_DOWN ? 1 : -1);
            if (st->hover >= 0 && (*st->items)[st->hover].has_submenu()) {
                st->pending_submenu = st->hover;
                SetTimer(hwnd, 2, 150, nullptr);
            } else {
                st->pending_submenu = -1;
                KillTimer(hwnd, 2);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case VK_RIGHT:
            if (st->hover >= 0 && st->hover < (int)st->items->size() &&
                (*st->items)[st->hover].has_submenu())
                menu_activate_submenu(hwnd, *st, st->hover);
            return 0;
        case VK_LEFT:
            st->close_reason = st->has_parent_rect ? 3 : 2;
            st->done = true;
            DestroyWindow(hwnd);
            return 0;
        case VK_RETURN:
            if (st->hover >= 0 && st->hover < (int)st->items->size() &&
                (*st->items)[st->hover].enabled && !(*st->items)[st->hover].separator) {
                if ((*st->items)[st->hover].has_submenu()) {
                    menu_activate_submenu(hwnd, *st, st->hover);
                } else {
                    st->result = (*st->items)[st->hover].id;
                    st->close_reason = 1;
                    st->done = true;
                    DestroyWindow(hwnd);
                }
            }
            return 0;
        default:
            return 0;
        }
    case WM_CAPTURECHANGED:
        if (!st->child_open && !st->done) {
            st->close_reason = 2;
            st->done = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE && !st->child_open && !st->done) {
            st->close_reason = 2;
            st->done = true;
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;
    case WM_CLOSE:
        if (!st->close_reason)
            st->close_reason = 2;
        st->done = true;
        KillTimer(hwnd, 2);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        KillTimer(hwnd, 3);
        st->done = true;
        st->hwnd = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void ensure_menu_class()
{
    static bool registered = false;
    if (registered)
        return;
    WNDCLASSW wc{};
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = menu_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = menu_class_name();
    RegisterClassW(&wc);
    registered = true;
}

}  // namespace

void themed_menu_set_style(const Theme* theme, HFONT label_font, HFONT accel_font,
                           HFONT icon_font, float scale)
{
    g_menu_theme = theme;
    g_menu_label_font = label_font;
    g_menu_accel_font = accel_font;
    g_menu_icon_font = icon_font;
    g_menu_scale = scale > 0.0f ? scale : 1.0f;
}

int themed_menu_height(const std::vector<ThemedMenuItem>& items)
{
    if (!g_menu_theme || items.empty())
        return 0;
    int width = 0;
    int height = 0;
    std::vector<RECT> rects;
    menu_layout(items, 0, width, height, rects);
    return height;
}

bool menu_dwm_set(HWND hwnd, DWORD attribute, DWORD value)
{
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static Fn fn = []() -> Fn {
        HMODULE m = LoadLibraryW(L"dwmapi.dll");
        return m ? reinterpret_cast<Fn>(
                       reinterpret_cast<void*>(GetProcAddress(m, "DwmSetWindowAttribute")))
                 : nullptr;
    }();
    return fn && SUCCEEDED(fn(hwnd, attribute, &value, sizeof(value)));
}

namespace {

UINT menu_run(HWND owner, const std::vector<ThemedMenuItem>& items, POINT screen_pt,
              int min_width, const RECT* parent_rect, const RECT* anchor_rect,
              int* close_reason)
{
    if (items.empty() || !g_menu_theme) {
        if (close_reason) *close_reason = 2;
        return 0;
    }
    ensure_menu_class();
    MenuPopupState st;
    st.owner = owner;
    st.theme = g_menu_theme;
    st.items = &items;
    if (parent_rect) {
        st.has_parent_rect = true;
        st.parent_rect = *parent_rect;
    }
    if (anchor_rect)
        st.anchor_rect = *anchor_rect;
    GetCursorPos(&st.open_cursor);
    menu_layout(items, min_width, st.width, st.height, st.hit_rects);

    HMONITOR mon = MonitorFromPoint(screen_pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT bounds{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    if (mon && GetMonitorInfoW(mon, &mi))
        bounds = mi.rcMonitor;
    int x = screen_pt.x;
    int y = screen_pt.y;
    if (x + st.width > bounds.right)
        x = parent_rect ? parent_rect->left - st.width + sc(2) : screen_pt.x - st.width;
    if (y + st.height > bounds.bottom)
        y = anchor_rect ? anchor_rect->bottom + sc(4) - st.height : screen_pt.y - st.height;
    if (x < bounds.left)
        x = bounds.left;
    if (y < bounds.top)
        y = bounds.top;
    if (x + st.width > bounds.right)
        x = bounds.right - st.width;
    if (y + st.height > bounds.bottom)
        y = bounds.bottom - st.height;

    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, menu_class_name(), L"", WS_POPUP,
                                x, y, st.width, st.height, owner, nullptr, GetModuleHandleW(nullptr),
                                &st);
    if (!hwnd) {
        if (close_reason) *close_reason = 2;
        return 0;
    }
    /* Native Win11 rounded contour + soft DWM shadow (smooth curve like the
     * rest of the Light family); the painted GDI+ surface stays as fallback. */
    menu_dwm_set(hwnd, 33, 2); /* DWMWA_WINDOW_CORNER_PREFERENCE = ROUND */
    if (st.theme)
        menu_dwm_set(hwnd, 34, static_cast<DWORD>(st.theme->menu_border));
    if (system_animations_enabled()) {
        const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
        st.anim_to_y = y;
        st.anim_from_y = y - sc(4);
        st.anim_start = GetTickCount64();
        st.animating = true;
        SetWindowPos(hwnd, HWND_TOPMOST, x, st.anim_from_y, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE);
        SetLayeredWindowAttributes(hwnd, 0, 1, LWA_ALPHA);
        ShowWindow(hwnd, SW_SHOWNA);
        SetTimer(hwnd, 1, 15, nullptr);
    } else {
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(hwnd, SW_SHOWNA);
    }
    SetCapture(hwnd);
    // Captured windows receive no WM_SETCURSOR: set the arrow explicitly.
    SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
    SetFocus(hwnd);
    MSG msg{};
    while (!st.done && IsWindow(hwnd)) {
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0)
                PostQuitMessage((int)msg.wParam);
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (IsWindow(hwnd)) {
        if (st.animating)
            KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        DestroyWindow(hwnd);
    }
    if (close_reason)
        *close_reason = st.close_reason ? st.close_reason : (st.result ? 1 : 2);
    return st.result;
}

}  // namespace

UINT themed_menu_show(HWND owner, const std::vector<ThemedMenuItem>& items, POINT screen_pt,
                      int min_width)
{
    int reason = 2;
    const UINT id = menu_run(owner, items, screen_pt, min_width, nullptr, nullptr, &reason);
    return reason == 1 ? id : 0;
}