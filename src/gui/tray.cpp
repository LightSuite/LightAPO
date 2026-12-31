#include <windows.h>
#include <shellapi.h>

#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "tray.h"

#include "config_format.h"
#include "themed_menu.h"

static NOTIFYICONDATAA g_nid;
static bool g_tray_added = false;
static HICON g_tray_base_icon = nullptr;
static HICON g_tray_icons[4] = {};
static int g_tray_icon_state = -1;

static HICON tray_icon_for_state(int state)
{
    int slot = tray_icon_slot_for_state(state);
    if (slot >= 0 && g_tray_icons[slot])
        return g_tray_icons[slot];
    return g_tray_base_icon;
}

void update_tray_icon(HWND hwnd, bool eq_enabled, bool recording)
{
    (void)hwnd;
    if (!g_tray_added)
        return;
    int state = tray_icon_state(eq_enabled, recording);
    if (state == g_tray_icon_state)
        return;
    g_tray_icon_state = state;
    g_nid.hIcon = tray_icon_for_state(state);
    const std::string tip = lighteq_tray_tip_text(tray_tip_for_state(state));
    lstrcpynA(g_nid.szTip, tip.c_str(), sizeof(g_nid.szTip));
    NOTIFYICONDATAA nid = g_nid;
    nid.uFlags = NIF_ICON | NIF_TIP;
    Shell_NotifyIconA(NIM_MODIFY, &nid);
}

static std::wstring tray_utf8_to_wide(const std::string& s)
{
    if (s.empty())
        return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0)
        return std::wstring();
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

static UINT tray_item_flags(const TrayMenuItemState& item)
{
    return MF_STRING | (item.checked ? MF_CHECKED : 0) | (item.enabled ? 0 : MF_GRAYED);
}

static void dispatch_tray_command(const TrayMenuHost& host, int cmd)
{
    int profile_count = host.profiles ? (int)host.profiles->size() : 0;
    TrayCommand c = tray_decode_command(cmd, profile_count);
    switch (c.action) {
    case TRAY_CMD_SHOW:
        if (host.show_window)
            host.show_window(host.hwnd);
        break;
    case TRAY_CMD_UPDATE:
        if (host.open_update)
            host.open_update(host.hwnd);
        break;
    case TRAY_CMD_ENABLED:
        if (host.toggle_eq)
            host.toggle_eq(host.hwnd);
        break;
    case TRAY_CMD_AUTOCLIP:
        if (host.toggle_clip_guard)
            host.toggle_clip_guard(host.hwnd);
        break;
    case TRAY_CMD_LIMITER_TOGGLE:
        if (host.set_limiter_enabled)
            host.set_limiter_enabled(host.hwnd, !host.flags.limiter_enabled);
        break;
    case TRAY_CMD_LIMITER_CEILING:
        if (host.set_limiter_ceiling)
            host.set_limiter_ceiling(host.hwnd, (double)c.value);
        break;
    case TRAY_CMD_LIMITER_RELEASE:
        if (host.set_limiter_release)
            host.set_limiter_release(host.hwnd, tray_limiter_release_ms(c.value));
        break;
    case TRAY_CMD_PRESETS:
        if (host.open_presets)
            host.open_presets(host.hwnd);
        break;
    case TRAY_CMD_MIXER:
        if (host.open_mixer)
            host.open_mixer(host.hwnd);
        break;
    case TRAY_CMD_SETTINGS:
        if (host.open_settings)
            host.open_settings(host.hwnd);
        break;
    case TRAY_CMD_RECORDINGS:
        if (host.open_recordings)
            host.open_recordings(host.hwnd);
        break;
    case TRAY_CMD_RECORD:
        if (host.toggle_record)
            host.toggle_record(host.hwnd);
        break;
    case TRAY_CMD_PAUSE:
        if (host.toggle_pause)
            host.toggle_pause(host.hwnd);
        break;
    case TRAY_CMD_AUTOLEVEL:
        if (host.set_auto_level)
            host.set_auto_level(host.hwnd, !host.flags.auto_level);
        break;
    case TRAY_CMD_SOURCE:
        if (host.set_rec_source)
            host.set_rec_source(host.hwnd, c.value);
        break;
    case TRAY_CMD_QUIT:
        if (host.quit)
            host.quit(host.hwnd);
        break;
    case TRAY_CMD_SHOW_MINI:
        if (host.toggle_show_quick_panel)
            host.toggle_show_quick_panel(host.hwnd);
        break;
    case TRAY_CMD_PROFILE:
        if (host.select_profile && host.profiles && c.value >= 0 &&
            c.value < (int)host.profiles->size())
            host.select_profile(host.hwnd, (*host.profiles)[c.value]);
        break;
    default:
        break;
    }
}

static ThemedMenuItem tray_menu_entry(const TrayMenuItemState& item, UINT id)
{
    ThemedMenuItem e;
    e.id = id;
    e.label = tray_utf8_to_wide(item.label ? item.label : "");
    e.enabled = item.enabled;
    e.checked = item.checked;
    return e;
}

static void tray_push_separator(std::vector<ThemedMenuItem>& items)
{
    ThemedMenuItem sep;
    sep.separator = true;
    items.push_back(std::move(sep));
}

void show_tray_menu(const TrayMenuHost& host)
{
    const TrayMenuFlags& flags = host.flags;
    TrayMenuItemState item;
    std::vector<ThemedMenuItem> menu;

    item = tray_menu_item_state(TRAY_CMD_SHOW_MINI, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_SHOW_MINI));
    tray_push_separator(menu);
    item = tray_menu_item_state(TRAY_CMD_SHOW, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_SHOW));
    if (flags.update_available) {
        std::string update_label = "Update available: v" +
            std::string(flags.update_version ? flags.update_version : "");
        ThemedMenuItem update;
        update.id = TRAY_ID_UPDATE;
        update.label = tray_utf8_to_wide(update_label);
        menu.push_back(std::move(update));
    }
    tray_push_separator(menu);
    item = tray_menu_item_state(TRAY_CMD_ENABLED, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_ENABLED));
    item = tray_menu_item_state(TRAY_CMD_AUTOCLIP, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_AUTOCLIP));

    {
        std::vector<ThemedMenuItem> lim_menu;
        item = tray_menu_item_state(TRAY_CMD_LIMITER_TOGGLE, flags, 0);
        lim_menu.push_back(tray_menu_entry(item, LIMITER_ID_TOGGLE));
        tray_push_separator(lim_menu);
        std::vector<ThemedMenuItem> ceil_menu;
        for (int db = 0; db >= -12; db--) {
            int offset = db + 12;
            item = tray_menu_item_state(TRAY_CMD_LIMITER_CEILING, flags, offset);
            ceil_menu.push_back(tray_menu_entry(item, LIMITER_ID_CEILING_BASE + offset));
        }
        ThemedMenuItem ceiling;
        ceiling.label = L"Ceiling";
        ceiling.submenu = std::move(ceil_menu);
        lim_menu.push_back(std::move(ceiling));
        std::vector<ThemedMenuItem> rel_menu;
        for (int i = 0; i < kTrayLimiterReleaseCount; i++) {
            item = tray_menu_item_state(TRAY_CMD_LIMITER_RELEASE, flags, i);
            rel_menu.push_back(tray_menu_entry(item, LIMITER_ID_RELEASE_BASE + i));
        }
        ThemedMenuItem release;
        release.label = L"Release";
        release.submenu = std::move(rel_menu);
        lim_menu.push_back(std::move(release));
        ThemedMenuItem limiter;
        limiter.label = L"Output limiter";
        limiter.submenu = std::move(lim_menu);
        menu.push_back(std::move(limiter));
    }

    {
        std::vector<ThemedMenuItem> preset_menu;
        if (host.profiles) {
            for (size_t i = 0; i < host.profiles->size(); i++) {
                ThemedMenuItem e;
                e.id = PROFILE_ID_BASE + (int)i;
                e.label = tray_utf8_to_wide((*host.profiles)[i]);
                e.checked = host.profile && (*host.profiles)[i] == *host.profile;
                preset_menu.push_back(std::move(e));
            }
        }
        tray_push_separator(preset_menu);
        item = tray_menu_item_state(TRAY_CMD_PRESETS, flags, 0);
        preset_menu.push_back(tray_menu_entry(item, TRAY_ID_PRESETS));
        ThemedMenuItem presets;
        presets.label = L"Presets";
        presets.submenu = std::move(preset_menu);
        menu.push_back(std::move(presets));
    }

    item = tray_menu_item_state(TRAY_CMD_RECORD, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_RECORD));
    item = tray_menu_item_state(TRAY_CMD_MIXER, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_MIXER));
    tray_push_separator(menu);
    item = tray_menu_item_state(TRAY_CMD_QUIT, flags, 0);
    menu.push_back(tray_menu_entry(item, TRAY_ID_QUIT));

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(host.hwnd);
    int cmd = (int)themed_menu_show(host.hwnd, menu, pt, 190);
    PostMessageA(host.hwnd, WM_NULL, 0, 0);

    dispatch_tray_command(host, cmd);
}

void add_tray_icon(HWND hwnd, bool eq_enabled, bool recording)
{
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY_CALLBACK;
    int state = tray_icon_state(eq_enabled, recording);
    g_tray_icon_state = state;
    HICON icon = tray_icon_for_state(state);
    g_nid.hIcon = icon ? icon : LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
    const std::string tip = lighteq_tray_tip_text(tray_tip_for_state(state));
    lstrcpynA(g_nid.szTip, tip.c_str(), sizeof(g_nid.szTip));
    if (Shell_NotifyIconA(NIM_ADD, &g_nid))
        g_tray_added = true;
}

void remove_tray_icon()
{
    if (g_tray_added) {
        Shell_NotifyIconA(NIM_DELETE, &g_nid);
        g_tray_added = false;
    }
}

void show_tray_notification(const char* title, const char* body)
{
    if (!g_tray_added)
        return;
    NOTIFYICONDATAA nid = g_nid;
    nid.uFlags = NIF_INFO | NIF_REALTIME;
    nid.dwInfoFlags = NIIF_INFO;
    lstrcpynA(nid.szInfoTitle, title, sizeof(nid.szInfoTitle));
    lstrcpynA(nid.szInfo, body, sizeof(nid.szInfo));
    Shell_NotifyIconA(NIM_MODIFY, &nid);
}

static HICON make_tray_icon_variant(bool bypass, bool recording)
{
    if (!g_tray_base_icon)
        return nullptr;
    Gdiplus::Bitmap* base = Gdiplus::Bitmap::FromHICON(g_tray_base_icon);
    if (!base)
        return nullptr;
    UINT w = base->GetWidth(), h = base->GetHeight();
    Gdiplus::Bitmap bmp(w, h, PixelFormat32bppARGB);
    Gdiplus::Rect rect(0, 0, (INT)w, (INT)h);
    Gdiplus::BitmapData src = {}, dst = {};
    bool src_ok = base->LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &src) == Gdiplus::Ok;
    bool dst_ok = src_ok && bmp.LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &dst) == Gdiplus::Ok;
    if (src_ok && dst_ok) {
        for (UINT y = 0; y < h; y++) {
            BYTE* sp = (BYTE*)src.Scan0 + (size_t)y * (size_t)src.Stride;
            BYTE* dp = (BYTE*)dst.Scan0 + (size_t)y * (size_t)dst.Stride;
            for (UINT x = 0; x < w; x++) {
                BYTE b = sp[x * 4 + 0], g = sp[x * 4 + 1], r = sp[x * 4 + 2], a = sp[x * 4 + 3];
                if (bypass && a > 0) {
                    bool white = (r > 190 && g > 190 && b > 190);
                    if (!white) {
                        float lum = 0.30f * r + 0.59f * g + 0.11f * b;
                        r = (BYTE)lum;
                        g = (BYTE)lum;
                        b = (BYTE)lum;
                    }
                }
                dp[x * 4 + 0] = b;
                dp[x * 4 + 1] = g;
                dp[x * 4 + 2] = r;
                dp[x * 4 + 3] = a;
            }
        }
    }
    if (dst_ok)
        bmp.UnlockBits(&dst);
    if (src_ok)
        base->UnlockBits(&src);
    delete base;

    if (recording) {
        Gdiplus::Graphics g(&bmp);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        float min_dim = (float)(w < h ? w : h);
        float rad = min_dim * 0.27f;
        float cx = (float)w - rad - 0.5f;
        float cy = (float)h - rad - 0.5f;
        Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
        g.FillEllipse(&white, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
        Gdiplus::SolidBrush red(Gdiplus::Color(255, 215, 35, 35));
        g.FillEllipse(&red, cx - rad + 1.2f, cy - rad + 1.2f,
                      (rad - 1.2f) * 2.0f, (rad - 1.2f) * 2.0f);
    }
    HICON icon = nullptr;
    bmp.GetHICON(&icon);
    return icon;
}

void init_tray_state_icons(HICON base_icon)
{
    g_tray_base_icon = base_icon;
    for (int i = 0; i < 4; i++) {
        if (g_tray_icons[i]) {
            DestroyIcon(g_tray_icons[i]);
            g_tray_icons[i] = nullptr;
        }
        g_tray_icons[i] = make_tray_icon_variant(tray_icon_variant_bypass(i),
                                                 tray_icon_variant_recording(i));
    }
}

void destroy_tray_state_icons()
{
    for (int i = 0; i < 4; i++) {
        if (g_tray_icons[i]) {
            DestroyIcon(g_tray_icons[i]);
            g_tray_icons[i] = nullptr;
        }
    }
    g_tray_base_icon = nullptr;
}
