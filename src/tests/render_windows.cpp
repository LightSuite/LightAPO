// Window render mode (tests executable only): paints the real window code
// (unity-included below) with fake in-memory state into PNG files. No window
// is created, no user data/registry/hardware is touched (load_theme only
// reads the Windows theme/accent), and output goes only to the given dir.
// Each variant runs in a child process (self re-exec) so the DirectWrite
// font/layout caches and HFONT handles never leak across DPI/theme.
// Besides the startup glyph probe and the blank/poor-image guard, every PNG
// is checked per image for ink inside its expected label rectangles
// (render_text_guard.h); a label that did not rasterize fails that PNG.
#define WinMain lightapo_render_unused_winmain
#include "../gui/eq_gui.cpp"
#undef WinMain
#define g_host g_render_presets_host
#include "../gui/presets_window.cpp"
#undef g_host
#define g_host g_render_recordings_host
#include "../gui/recordings_window.cpp"
#undef g_host
#define g_host g_render_setup_host
#define kCardX k_render_setup_card_x
#define point_in point_in_render_setup
#define shade_color shade_color_render_setup
#define draw_switch draw_switch_render_setup
#include "../gui/recorder_setup_window.cpp"
#undef g_host
#undef kCardX
#undef point_in
#undef shade_color
#undef draw_switch

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

#include "render_text_guard.h"
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#include "../gui/mixer_sessions.h"

int run_mixer_render_one(const wchar_t* out_dir, const wchar_t* name, const Theme& theme, int dark,
                         int dpi);
int run_setup_render_one(const wchar_t* out_dir, const wchar_t* name, int dark, int dpi);
int run_mixer_flows(const std::wstring& out_dir, const Theme& theme, const wchar_t* only_flow,
                    int* flows, int* steps, int* pngs);

namespace {

// Fake state for windows whose paint reads through host getters / structs.
int g_fake_rec_source = RECORDER_SOURCE_STEREO;
bool g_fake_auto_level = false;
bool g_fake_stereo_eq = false;
bool g_fake_output_mp4 = false;
std::string g_fake_setup_status;
QuickPanelState g_fake_panel;
PromptState g_fake_prompt = {};

struct ScreenCase {
    const wchar_t* screen;
    const wchar_t* name;
};

bool apply_case(const wchar_t* screen, const wchar_t* name)
{
    g_view = 0;
    g_unsaved = false;
    g_profile = "Default";
    g_cfg = default_lighteq_config();
    if (wcscmp(screen, L"presets") == 0) {
        g_presets = PresetsWindowState{};
        auto user = [](std::initializer_list<const char*> names) {
            std::vector<PresetListRow> rows;
            int i = 0;
            for (const char* n : names)
                rows.push_back({ false, n, i++ });
            return rows;
        };
        auto defaults = []() {
            return std::vector<PresetListRow>{
                { false, "Default", 0 }, { false, "Bass Clarity", 1 }, { false, "Classical", 2 },
                { false, "Dance", 3 },   { false, "Jazz", 4 },         { false, "Late Night", 5 },
                { false, "Pop", 6 },     { false, "Rock", 7 },         { false, "Warm Bass", 8 } };
        };
        auto history = []() {
            return std::vector<HistoryRow>{
                { true, "GAMING (2)", "" },
                { false, "Gaming - 2026-12-20 21:14", "C:\\fake\\20261220-211400.txt" },
                { false, "Gaming - 2026-12-19 09:02", "C:\\fake\\20261219-090200.txt" },
                { true, "MOVIES (1)", "" },
                { false, "Movies - 2026-12-18 22:41", "C:\\fake\\20261218-224100.txt" } };
        };
        if (wcscmp(name, L"normal") == 0) {
            g_profile = "Gaming";
            g_presets.user_rows = user({ "Gaming", "Movies", "Work Calls" });
            g_presets.default_rows = defaults();
            return true;
        }
        if (wcscmp(name, L"empty-user") == 0) {
            g_profile = "Default";
            g_presets.user_rows = {};
            g_presets.default_rows = defaults();
            return true;
        }
        if (wcscmp(name, L"snapshots") == 0) {
            g_profile = "Gaming";
            g_presets.show_history = true;
            g_presets.history_rows = history();
            return true;
        }
        if (wcscmp(name, L"long-names") == 0) {
            const char* label = "A Very Long Custom Preset Name That Far Exceeds The Row Width 2026";
            g_profile = label;
            g_unsaved = true;
            g_presets.user_rows = user({ label, "Short" });
            g_presets.default_rows = defaults();
            return true;
        }
        if (wcscmp(name, L"status") == 0) {
            g_profile = "Gaming";
            g_presets.user_rows = user({ "Gaming", "Movies" });
            g_presets.default_rows = defaults();
            g_presets.status = "Preset deleted";
            return true;
        }
        if (wcscmp(name, L"embedded") == 0) {
            g_profile = "Gaming";
            g_presets.embedded = true;
            g_presets.user_rows = user({ "Gaming", "Movies", "Work Calls" });
            g_presets.default_rows = defaults();
            g_presets.history_rows = history();
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"settings") == 0) {
        g_view = 1;
        g_hover_setting = g_pressed_setting = -1;
        g_scope_hover = g_scope_pressed = -1;
        g_back_hover = g_back_pressed = false;
        g_status[0] = 0;
        g_realtek_detected = false;
        g_driver_name.clear();
        g_driver_version.clear();
        g_update_checking = g_update_error = g_update_checked = false;
        g_update_latest.clear();
        g_update_url.clear();
        g_update_setup_url.clear();
        g_update_sha_url.clear();
        g_update_stage = UPDATE_STAGE_IDLE;
        g_update_percent = -1;
        g_update_install_error.clear();
        g_update_pending_install = false;
        g_repair_btn_hover = g_repair_btn_pressed = false;
        g_fake_readiness_enabled = true;
        g_fake_readiness = ReadinessState{};
        g_fake_readiness.installed = true;
        g_fake_readiness.installed_version = LIGHTAPO_VERSION_ANSI;
        g_fake_readiness.apo_registered = true;
        g_fake_readiness.apo_dll_exists = true;
        g_fake_readiness.audio_service_exists = true;
        g_fake_readiness.audio_service_running = true;
        g_fake_readiness.active_render_devices = 1;
        g_fake_readiness.active_render_devices_with_apo = 1;
        g_preset_scope = kPresetScopeMixer;
        g_update_auto = true;
        g_embedded_windows = false;
        g_fake_settings_enabled = true;
        // Indexed by id - SETTINGS_ID_STARTUP: startup, close-tray, topmost,
        // start-min, remember, realtek-popup, mpo, update-auto, embedded,
        // desktop-shortcut, startmenu-shortcut.
        const bool fake[11] = { true, true, false, false, true, false, false, true, false,
                                true, true };
        for (int i = 0; i < 11; ++i)
            g_fake_settings[i] = fake[i];
        if (wcscmp(name, L"normal") == 0)
            return true;
        if (wcscmp(name, L"needs-repair") == 0) {
            g_fake_readiness.apo_registered = false;
            g_fake_readiness.audio_service_running = false;
            g_fake_readiness.active_render_devices_with_apo = 0;
            return true;
        }
        if (wcscmp(name, L"checking") == 0) {
            g_update_checking = true;
            g_update_stage = UPDATE_STAGE_CHECKING;
            return true;
        }
        if (wcscmp(name, L"downloading") == 0) {
            g_update_latest = "9.9.9";
            g_update_setup_url =
                "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe";
            g_update_sha_url =
                "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe.sha256";
            g_update_stage = UPDATE_STAGE_DOWNLOADING;
            g_update_percent = 42;
            return true;
        }
        if (wcscmp(name, L"error") == 0) {
            g_update_error = true;
            g_update_checked = true;
            return true;
        }
        if (wcscmp(name, L"long-text") == 0) {
            g_realtek_detected = true;
            g_fake_settings[5] = true; // realtek popup
            g_driver_name = "Realtek High Definition Audio Driver With An Extremely Long Name For Ellipsis";
            g_driver_version = "6.0.1.12345";
            g_update_latest = "9.9.9";
            g_update_setup_url =
                "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe";
            g_update_sha_url =
                "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe.sha256";
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"microphone") == 0) {
        g_view = 2;
        g_mic_hover = g_mic_pressed = MIC_CTL_NONE;
        g_mic_available = false;
        if (wcscmp(name, L"empty") == 0)
            return true;
        g_mic_available = true;
        g_mic_volume = 0.65f;
        g_mic_muted = false;
        g_mic_boost_ok = true;
        g_mic_boost_db = 10.0f;
        g_mic_ns = true;
        g_mic_ns_ok = true;
        g_mic_aec = false;
        g_mic_aec_ok = true;
        g_mic_format_ok = true;
        g_mic_format = { 48000, 16, 2 };
        if (wcscmp(name, L"normal") == 0)
            return true;
        if (wcscmp(name, L"muted") == 0) {
            g_mic_volume = 0.0f;
            g_mic_muted = true;
            g_mic_boost_db = 0.0f;
            g_mic_aec = true;
            return true;
        }
        if (wcscmp(name, L"unavailable") == 0) {
            g_mic_volume = 1.0f;
            g_mic_boost_ok = false;
            g_mic_ns_ok = false;
            g_mic_aec_ok = false;
            g_mic_format_ok = false;
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"connectors") == 0) {
        g_view = 3;
        g_conn_hover = g_conn_pressed = CONN_CTL_NONE;
        g_realtek_detected = false;
        g_conn_pins.clear();
        g_conn_popup_disabled = false;
        g_conn_rec_separate = false;
        if (wcscmp(name, L"empty") == 0)
            return true;
        g_realtek_detected = true;
        g_conn_popup_disabled = true;
        if (wcscmp(name, L"normal") == 0) {
            g_conn_pins = { { 0, false, 2, 0, false, 0 }, { 0, false, 5, 0, false, 0 },
                            { 0, true, 1, 0, false, 0 },  { 0, true, 2, 0, false, 0 } };
            return true;
        }
        if (wcscmp(name, L"extreme") == 0) {
            g_conn_rec_separate = true;
            g_conn_pins = { { 0, false, 2, 0, false, 0 }, { 0, false, 5, 0, false, 0 },
                            { 0, false, 1, 0, false, 0 }, { 0, false, 99, 0, false, 0 },
                            { 0, true, 2, 0, false, 0 },  { 0, true, 1, 0, false, 0 },
                            { 0, true, 3, 0, false, 0 },  { 0, true, 5, 0, false, 0 } };
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"recordings") == 0) {
        if (!g_rec_file_icon)
            g_rec_file_icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        g_recwin = RecordingsWindowState{};
        g_rec_playing = false;
        g_rec_playing_path.clear();
        auto entry = [](int i) {
            wchar_t name[64];
            swprintf_s(name, L"evening-drive-%02d.mp3", i + 1);
            RecordingEntry e;
            e.path = std::wstring(L"C:\\fake\\") + name;
            e.name = wide_to_utf8(name);
            e.meta = "2026-01-03 21:14  -  8.2 MB";
            e.mtime = 100000 - i;
            return e;
        };
        auto fill = [&](int count) {
            for (int i = 0; i < count; ++i)
                g_recwin.items.push_back(entry(i));
        };
        if (wcscmp(name, L"empty") == 0)
            return true;
        if (wcscmp(name, L"normal") == 0) {
            fill(3);
            g_rec_playing = true;
            g_rec_playing_path = g_recwin.items[1].path;
            g_recwin.status = "Playing: evening-drive-02.mp3";
            return true;
        }
        if (wcscmp(name, L"overflow") == 0) {
            fill(12);
            g_recwin.scroll = 4;
            return true;
        }
        if (wcscmp(name, L"embedded") == 0) {
            g_recwin.embedded = true;
            fill(14);
            g_recwin.scroll = 1;
            g_rec_playing = true;
            g_rec_playing_path = g_recwin.items[2].path;
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"setup") == 0) {
        g_setup = SetupWindowState{};
        g_fake_rec_source = RECORDER_SOURCE_STEREO;
        g_fake_auto_level = false;
        g_fake_stereo_eq = false;
        g_fake_output_mp4 = false;
        g_fake_setup_status.clear();
        recorder_set_app_target("", "");
        if (wcscmp(name, L"stereo") == 0)
            return true;
        if (wcscmp(name, L"both-mp4") == 0) {
            g_fake_rec_source = RECORDER_SOURCE_BOTH;
            g_fake_auto_level = true;
            g_fake_stereo_eq = true;
            g_fake_output_mp4 = true;
            g_fake_setup_status = "Recording source: Stereo mix + Microphone";
            return true;
        }
        if (wcscmp(name, L"recording-disabled") == 0) {
            g_fake_rec_source = RECORDER_SOURCE_BOTH;
            g_fake_auto_level = true;
            g_fake_stereo_eq = true;
            g_fake_output_mp4 = true;
            g_setup.recording = true;
            return true;
        }
        if (wcscmp(name, L"app-long") == 0) {
            recorder_set_app_target("C:\\fake\\A Very Long Application Executable Name.exe",
                                    "A Very Long Application Name That Exceeds The Row Width 2026");
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"tray") == 0) {
        g_fake_panel = QuickPanelState{};
        g_fake_panel.hover = g_fake_panel.pressed = g_fake_panel.dragging = -1;
        g_fake_panel.row_id[0] = QUICK_ROW_REFRESH;
        g_fake_panel.row_label[0] = "Refresh";
        g_fake_panel.row_glyph[0] = L"\uE72C";
        g_fake_panel.row_id[1] = QUICK_ROW_OPEN;
        g_fake_panel.row_label[1] = "Open LightAPO";
        g_fake_panel.row_glyph[1] = L"\uE8A7";
        g_fake_panel.row_count = 2;
        g_profiles = { "Default" };
        g_clip_guard = true;
        bool scrolled = false;
        if (wcscmp(name, L"normal") == 0) {
        } else if (wcscmp(name, L"unsaved-confirm") == 0) {
            g_unsaved = true;
            g_fake_panel.confirm_discard = true;
        } else if (wcscmp(name, L"long-preset") == 0) {
            g_profile = "A Very Long Custom Preset Name That Far Exceeds The Profile Button Width 2026";
            g_profiles = { "Default", g_profile };
            g_cfg.enabled = false;
            g_clip_guard = false;
        } else if (wcscmp(name, L"scrolled") == 0) {
            scrolled = true;
        } else {
            return false;
        }
        quick_panel_layout(&g_fake_panel);
        if (scrolled) {
            g_fake_panel.height = 300;
            g_fake_panel.scroll_max = g_fake_panel.content_h - g_fake_panel.height;
            g_fake_panel.scroll_y = g_fake_panel.scroll_max;
        }
        return true;
    }
    if (wcscmp(screen, L"prompt") == 0) {
        g_fake_prompt = PromptState{};
        if (wcscmp(name, L"save-as") == 0) {
            g_fake_prompt.label = "Preset name:";
            g_fake_prompt.initial = "New preset";
            g_fake_prompt.ok_text = "OK";
            g_fake_prompt.cancel_text = "Cancel";
            g_fake_prompt.input = true;
            return true;
        }
        if (wcscmp(name, L"rename-long") == 0) {
            g_fake_prompt.label = "New preset name:";
            g_fake_prompt.initial = "A Very Long Preset Name That Far Exceeds The Edit Width 2026";
            g_fake_prompt.ok_text = "OK";
            g_fake_prompt.cancel_text = "Cancel";
            g_fake_prompt.input = true;
            return true;
        }
        if (wcscmp(name, L"confirm-overwrite") == 0) {
            g_fake_prompt.label = "Preset \"Gaming\" already exists. Overwrite?";
            g_fake_prompt.ok_text = "Overwrite";
            g_fake_prompt.cancel_text = "Cancel";
            return true;
        }
        if (wcscmp(name, L"alert-long") == 0) {
            g_fake_prompt.label =
                "LightAPO could not finish writing the configuration file. "
                "Check that the LightAPO folder is writable, then try again.";
            g_fake_prompt.ok_text = "OK";
            g_fake_prompt.cancel_text = "";
            g_fake_prompt.alert = true;
            return true;
        }
        return false;
    }
    if (wcscmp(screen, L"main") != 0)
        return false;
    if (wcscmp(name, L"normal") == 0) {
        return true;
    }
    if (wcscmp(name, L"bypassed") == 0) {
        g_cfg.enabled = false;
        return true;
    }
    if (wcscmp(name, L"unsaved") == 0) {
        g_unsaved = true;
        return true;
    }
    if (wcscmp(name, L"long-profile") == 0) {
        g_profile = "A Very Long Custom Preset Name That Far Exceeds The Profile Button Width 2026";
        g_unsaved = true;
        return true;
    }
    if (wcscmp(name, L"extreme") == 0) {
        g_cfg.preamp_db = kPreampMax;
        g_cfg.lowshelf_gain_db = kBassGainMax;
        g_cfg.lowshelf_fc = kBassFreqMin;
        for (size_t i = 0; i < g_cfg.bands.size(); ++i)
            g_cfg.bands[i].gain = (i % 2 == 0) ? 12.0 : -12.0;
        return true;
    }
    return false;
}

int screen_w(const wchar_t* screen)
{
    if (wcscmp(screen, L"main") == 0 || wcscmp(screen, L"settings") == 0 ||
        wcscmp(screen, L"microphone") == 0 || wcscmp(screen, L"connectors") == 0)
        return px((float)kClientW);
    if (wcscmp(screen, L"presets") == 0)
        return px((float)presets_win_w());
    if (wcscmp(screen, L"recordings") == 0)
        return px((float)(g_recwin.embedded ? kClientW : kRecWinW));
    if (wcscmp(screen, L"setup") == 0)
        return px((float)win_w());
    if (wcscmp(screen, L"tray") == 0)
        return px((float)g_fake_panel.width);
    if (wcscmp(screen, L"prompt") == 0)
        return px(420.0f);
    return 0;
}

int screen_h(const wchar_t* screen)
{
    if (wcscmp(screen, L"main") == 0 || wcscmp(screen, L"settings") == 0 ||
        wcscmp(screen, L"microphone") == 0 || wcscmp(screen, L"connectors") == 0)
        return px((float)kClientH);
    if (wcscmp(screen, L"presets") == 0)
        return px((float)presets_win_h());
    if (wcscmp(screen, L"recordings") == 0)
        return px((float)(g_recwin.embedded ? kClientH : kRecWinH));
    if (wcscmp(screen, L"setup") == 0)
        return px((float)win_h());
    if (wcscmp(screen, L"tray") == 0)
        return px((float)g_fake_panel.height);
    if (wcscmp(screen, L"prompt") == 0)
        return px(150.0f);
    return 0;
}

void paint_screen(HDC dc, const wchar_t* screen)
{
    if (wcscmp(screen, L"main") == 0 || wcscmp(screen, L"settings") == 0 ||
        wcscmp(screen, L"microphone") == 0 || wcscmp(screen, L"connectors") == 0) {
        paint_all(dc);
        return;
    }
    if (wcscmp(screen, L"presets") == 0) {
        paint_presets_window(dc);
        return;
    }
    if (wcscmp(screen, L"recordings") == 0) {
        paint_recordings_window(dc);
        return;
    }
    if (wcscmp(screen, L"setup") == 0) {
        paint_setup_window(dc);
        return;
    }
    if (wcscmp(screen, L"tray") == 0) {
        quick_panel_paint(&g_fake_panel, dc, px((float)g_fake_panel.width),
                          px((float)g_fake_panel.height));
        return;
    }
    if (wcscmp(screen, L"prompt") == 0) {
        paint_prompt(dc, &g_fake_prompt);
        if (g_fake_prompt.input && g_fake_prompt.initial) {
            // Mirror the real EDIT control: text clips to the edit rect.
            int saved = SaveDC(dc);
            IntersectClipRect(dc, px(26.0f), px(46.0f), px(394.0f), px(80.0f));
            draw_text(dc, g_fake_prompt.initial, 26, 52, 368, 22,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
            RestoreDC(dc, saved);
        }
        return;
    }
}

// Lossless PNG writer (GDI+ PNG encoder): real DEFLATE compression in a valid
// PNG, same RGB pixels as the old stored-block writer. Input BGRA, top-down.
bool write_png_bgra(const std::wstring& path, int w, int h, const uint8_t* bgra, int stride)
{
    if (w <= 0 || h <= 0 || !bgra || stride < w * 4)
        return false;
    static const bool gdi_ok = [] {
        Gdiplus::GdiplusStartupInput input;
        ULONG_PTR token = 0;
        return Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok;
    }();
    if (!gdi_ok)
        return false;
    std::vector<uint8_t> argb(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    for (int y = 0; y < h; ++y) {
        const uint8_t* src = bgra + static_cast<size_t>(y) * stride;
        uint8_t* dst = argb.data() + static_cast<size_t>(y) * w * 4;
        for (int x = 0; x < w; ++x) {
            dst[x * 4 + 0] = src[x * 4 + 0];
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4 + 2];
            dst[x * 4 + 3] = 255; // opaque: the old PNG was 24-bit RGB
        }
    }
    Gdiplus::Bitmap bmp(w, h, w * 4, PixelFormat32bppARGB, argb.data());
    if (bmp.GetLastStatus() != Gdiplus::Ok)
        return false;
    static const CLSID png_clsid = { 0x557cf406, 0x1a04, 0x11d3,
                                     { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    return bmp.Save(path.c_str(), &png_clsid, nullptr) == Gdiplus::Ok;
}

struct DibDC {
    HDC mem = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ old = nullptr;
    uint8_t* bits = nullptr;
    int w = 0;
    int h = 0;
    bool create(int width, int height, COLORREF fill)
    {
        w = width;
        h = height;
        mem = CreateCompatibleDC(nullptr);
        if (!mem)
            return false;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits),
                               nullptr, 0);
        if (!dib || !bits)
            return false;
        old = SelectObject(mem, dib);
        HBRUSH bg = CreateSolidBrush(fill);
        RECT rc = { 0, 0, w, h };
        FillRect(mem, &rc, bg);
        DeleteObject(bg);
        return true;
    }
    void destroy()
    {
        if (mem) {
            if (old)
                SelectObject(mem, old);
            if (dib)
                DeleteObject(dib);
            DeleteDC(mem);
        }
        mem = nullptr;
    }
    uint32_t at(int x, int y) const
    {
        const uint32_t* row = reinterpret_cast<const uint32_t*>(bits) +
                              static_cast<size_t>(y) * w;
        return row[x];
    }
};

bool probe_text_renders()
{
    DibDC d;
    if (!d.create(px(360.0f), px(48.0f), g_theme.bg))
        return false;
    draw_text(d.mem, "LightAPO render probe", 4, 4, px(340.0f), px(36.0f),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    const uint32_t bg = d.at(0, 0);
    size_t changed = 0;
    for (int y = 0; y < d.h; ++y)
        for (int x = 0; x < d.w; ++x)
            if (d.at(x, y) != bg)
                ++changed;
    d.destroy();
    return changed >= 40;
}

// Expected label rectangles per screen/case (logical 96-DPI client coords).
// Each rectangle lies on a uniform fill (card/control/bg) and contains only
// text (no borders, icons or separators), so zero ink means the text did not
// rasterize for that PNG.
std::vector<RenderLabelProbe> expected_labels(const wchar_t* screen, const wchar_t* name)
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back(RenderLabelProbe{ label, l, t, r, b });
    };
    if (wcscmp(screen, L"main") == 0) {
        add(L"eq response", 32, 12, 150, 28);
        add(L"profile", kProfileL + 10, kProfileT + 3, kProfileL + 200, kProfileB - 3);
        add(L"preamp", 36, 82, 130, 102);
        add(L"bass gain", 36, 116, 130, 136);
        add(L"bass freq", 36, 150, 130, 170);
        add(L"recordings button", kRecListBtnL + 6, kRecListBtnT + 6, kRecListBtnR - 6,
            kRecListBtnB - 6);
        return v;
    }
    if (wcscmp(screen, L"presets") == 0) {
        add(L"title", 32, 8, 240, 42);
        add(L"nav button", (float)(preset_header_nav_l() + 4), 26,
            (float)(preset_header_nav_r() - 4), 50);
        if (g_presets.embedded)
            add(L"close button", 852, 26, 924, 50);
        const int fy = g_presets.embedded ? 796 : 538;
        add(L"footer", 28, (float)fy, 400, (float)(fy + 18));
        add(L"column title", 28, 90, 300, 108);
        if (wcscmp(name, L"empty-user") == 0)
            add(L"empty list", 32, 130, 260, 150);
        else
            add(L"first row", 68, 128, 260, 152);
        return v;
    }
    if (wcscmp(screen, L"settings") == 0) {
        add(L"title", 32, 8, 200, 42);
        add(L"system readiness", 44, 98, 200, 114);
        add(L"readiness status", 44, 118, 400, 136);
        add(L"readiness detail", 44, 142, 400, 156);
        add(L"desktop shortcut", 44, 314, 280, 330);
        add(L"start menu shortcut", 44, 358, 280, 374);
        add(L"updates card", 44, 634, 250, 650);
        add(L"update status", 44, 654, 400, 674);
        add(L"copy report", 770, 654, 902, 684);
        add(L"about credits", 44, 748, 250, 764);
        add(L"created by", 44, 792, 400, 808);
        add(L"github link", 750, 766, 910, 790);
        return v;
    }
    if (wcscmp(screen, L"microphone") == 0) {
        add(L"title", 32, 8, 260, 42);
        if (!g_mic_available) {
            add(L"no mic", 44, 108, 400, 132);
        } else {
            add(L"main volume", 44, 88, 200, 108);
            add(L"mic effects", 44, 228, 300, 250);
        }
        return v;
    }
    if (wcscmp(screen, L"connectors") == 0) {
        add(L"title", 32, 8, 260, 42);
        add(L"connector settings", 44, 86, 220, 102);
        add(L"connector retasking", 44, 176, 260, 192);
        const int rec_y = connector_rec_card_y();
        add(L"recording device", 44, (float)(rec_y + 8), 260, (float)(rec_y + 24));
        if (g_conn_pins.empty())
            add(L"no driver", 44, (float)(kConnRetaskCardY + 72), 400,
                (float)(kConnRetaskCardY + 92));
        else
            add(L"first jack", 72, 238, 300, 258);
        return v;
    }
    if (wcscmp(screen, L"recordings") == 0) {
        add(L"title", 32, 8, 320, 42);
        const int fy = g_recwin.embedded ? 796 : 538;
        add(L"footer", 28, (float)fy, 400, (float)(fy + 18));
        if (g_recwin.items.empty())
            add(L"empty", 28, 104, 240, 124);
        else
            add(L"row name", 70, 98, 250, 120);
        return v;
    }
    if (wcscmp(screen, L"setup") == 0) {
        add(L"title", 32, 8, 220, 42);
        add(L"source label", 44, 90, 120, 106);
        add(L"source desc", 44, 106, 300, 128);
        add(L"app label", 44, 201, 220, 221);
        add(L"app value", 294, 206, 480, 232);
        add(L"output format", 44, 351, 200, 371);
        return v;
    }
    if (wcscmp(screen, L"tray") == 0) {
        const RECT r0 = quick_shift_rect(&g_fake_panel, g_fake_panel.rc_rows[0]);
        add(L"row label", (float)(r0.left + 40), (float)r0.top, (float)(r0.right - 20),
            (float)r0.bottom);
        if (wcscmp(name, L"scrolled") != 0) {
            add(L"title", 55, 14, 215, 34);
            add(L"preset", 84, 124, 224, 152);
        }
        return v;
    }
    if (wcscmp(screen, L"prompt") == 0) {
        if (wcscmp(name, L"save-as") == 0 || wcscmp(name, L"rename-long") == 0) {
            add(L"label", 26, 22, 240, 40);
            add(L"edit text", 28, 54, 140, 76);
            add(L"ok", 126, 102, 200, 124);
            add(L"cancel", 220, 102, 294, 124);
        } else if (wcscmp(name, L"alert-long") == 0) {
            add(L"label", 40, 24, 380, 92);
            add(L"ok", 173, 102, 247, 124);
        } else {
            add(L"label", 40, 24, 380, 92);
            add(L"ok", 126, 102, 200, 124);
            add(L"cancel", 220, 102, 294, 124);
        }
        return v;
    }
    return v;
}

bool init_fake_state(int dark, int dpi)
{
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&g_gdiplus_token, &input, nullptr) != Gdiplus::Ok)
        return false;
    load_theme(dark);
    g_scale = static_cast<float>(dpi) / 96.0f;
    create_gdi_objects();
    if (!g_font || !g_small_font || !g_small_bold_font || !g_title_font || !g_header_font ||
        !g_button_font || !g_icon_font) {
        std::printf("RENDER_FAIL fonts\n");
        return false;
    }
    bind_presets_host();
    mixer_set_theme(g_theme);

    g_render_recordings_host = recordings_host();

    RecorderSetupHost setup_host;
    setup_host.theme = &g_theme;
    setup_host.scale = &g_scale;
    setup_host.font = &g_font;
    setup_host.small_font = &g_small_font;
    setup_host.small_bold_font = &g_small_bold_font;
    setup_host.header_font = &g_header_font;
    setup_host.button_font = &g_button_font;
    setup_host.icon_font = &g_icon_font;
    setup_host.fill_round = fill_round;
    setup_host.draw_text = draw_text;
    setup_host.draw_plain_button = draw_plain_button;
    setup_host.get_source = []() { return g_fake_rec_source; };
    setup_host.get_auto_level = []() { return g_fake_auto_level; };
    setup_host.get_stereo_eq = []() { return g_fake_stereo_eq; };
    setup_host.get_output_mp4 = []() { return g_fake_output_mp4; };
    setup_host.status = []() -> const char* { return g_fake_setup_status.c_str(); };
    g_render_setup_host = setup_host;
    return true;
}

int run_one(const std::wstring& out_dir, const wchar_t* screen, const wchar_t* name, int dark,
            int dpi)
{
    if (!init_fake_state(dark, dpi)) {
        std::printf("RENDER_FAIL init\n");
        return 1;
    }
    if (!probe_text_renders()) {
        std::printf("RENDER_FAIL text probe: no glyphs drawn (DirectWrite/font init)\n");
        return 1;
    }
    if (wcscmp(screen, L"mixer") == 0)
        return run_mixer_render_one(out_dir.c_str(), name, g_theme, dark, dpi);
    if (wcscmp(screen, L"installer") == 0)
        return run_setup_render_one(out_dir.c_str(), name, dark, dpi);
    if (!apply_case(screen, name)) {
        std::printf("RENDER_FAIL unknown case %ls/%ls\n", screen, name);
        return 1;
    }
    const int w = screen_w(screen);
    const int h = screen_h(screen);
    if (w <= 0 || h <= 0) {
        std::printf("RENDER_FAIL bad size %ls\n", screen);
        return 1;
    }
    DibDC d;
    if (!d.create(w, h, g_theme.bg)) {
        std::printf("RENDER_FAIL dib\n");
        return 1;
    }
    paint_screen(d.mem, screen);

    const uint32_t bg = d.at(0, 0);
    std::unordered_set<uint32_t> colors;
    size_t changed = 0;
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint32_t c = d.at(x, y);
            colors.insert(c);
            if (c != bg)
                ++changed;
        }
    }
    if (colors.size() < 16 || changed * 50 < total) {
        std::printf("RENDER_FAIL blank/poor image colors=%zu changed=%zu/%zu\n", colors.size(),
                    changed, total);
        d.destroy();
        return 1;
    }
    const std::vector<RenderLabelProbe> probes = expected_labels(screen, name);
    const RenderGuardResult guard = render_check_labels(
        reinterpret_cast<const uint32_t*>(d.bits), w, h, g_scale, probes.data(), probes.size());
    if (!guard.ok) {
        std::printf("RENDER_FAIL text probe %ls/%ls: label \"%ls\" not rasterized "
                    "(ink=%zu min=%zu rect=%zu)\n",
                    screen, name, guard.failed_label ? guard.failed_label : L"?", guard.ink,
                    guard.min_ink, guard.failed_index);
        d.destroy();
        return 1;
    }
    const wchar_t* theme_name = dark ? L"dark" : L"light";
    const std::wstring path = out_dir + L"\\" + screen + L"_" + name + L"_" + theme_name +
                              (dpi == 144 ? L"-144.png" : L"-96.png");
    const bool ok = write_png_bgra(path, w, h, d.bits, w * 4);
    d.destroy();
    std::printf(ok ? "RENDER_OK %ls\n" : "RENDER_FAIL write %ls\n", path.c_str());
    return ok ? 0 : 1;
}

std::wstring quoted(const std::wstring& s)
{
    return L"\"" + s + L"\"";
}

int spawn_one(const wchar_t* screen, const wchar_t* name, int dark, int dpi,
              const std::wstring& out_dir)
{
    wchar_t exe[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, exe, MAX_PATH))
        return 1;
    std::wstring cmd = quoted(exe) + L" --render-one " + quoted(out_dir) + L" " + screen +
                       L" " + name + L" " + std::to_wstring(dark) + L" " +
                       std::to_wstring(dpi);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si,
                        &pi)) {
        std::printf("RENDER_FAIL spawn %ls/%ls err=%lu\n", screen, name, GetLastError());
        return 1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0 ? 0 : 1;
}

const ScreenCase kCases[] = {
    { L"main", L"normal" },     { L"main", L"bypassed" }, { L"main", L"unsaved" },
    { L"main", L"long-profile" }, { L"main", L"extreme" },
    { L"presets", L"normal" },  { L"presets", L"empty-user" }, { L"presets", L"snapshots" },
    { L"presets", L"long-names" }, { L"presets", L"status" },  { L"presets", L"embedded" },
    { L"settings", L"normal" }, { L"settings", L"needs-repair" }, { L"settings", L"checking" },
    { L"settings", L"downloading" }, { L"settings", L"error" }, { L"settings", L"long-text" },
    { L"microphone", L"empty" }, { L"microphone", L"normal" }, { L"microphone", L"muted" },
    { L"microphone", L"unavailable" },
    { L"connectors", L"empty" }, { L"connectors", L"normal" }, { L"connectors", L"extreme" },
    { L"recordings", L"empty" }, { L"recordings", L"normal" }, { L"recordings", L"overflow" },
    { L"recordings", L"embedded" },
    { L"setup", L"stereo" }, { L"setup", L"both-mp4" }, { L"setup", L"recording-disabled" },
    { L"setup", L"app-long" },
    { L"tray", L"normal" }, { L"tray", L"unsaved-confirm" }, { L"tray", L"long-preset" },
    { L"tray", L"scrolled" },
    { L"prompt", L"save-as" }, { L"prompt", L"rename-long" }, { L"prompt", L"confirm-overwrite" },
    { L"prompt", L"alert-long" },
    { L"mixer", L"empty" }, { L"mixer", L"normal" }, { L"mixer", L"scrolled" },
    { L"mixer", L"long-names" },
    { L"installer", L"options" }, { L"installer", L"uninstall-done" },
    { L"installer", L"target" },
    { L"installer", L"done" }, { L"installer", L"uninstall" }, { L"installer", L"error" },
};

int run_all(const std::wstring& out_dir, const wchar_t* only_screen, bool full)
{
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    int failures = 0;
    int written = 0;
    // Default = one light-96 pass (fast iteration gate); `all` = full
    // light/dark x 96/144 matrix.
    const int darks = full ? 2 : 1;
    const int dpis[2] = { 96, 144 };
    const int dpi_count = full ? 2 : 1;
    for (const ScreenCase& c : kCases) {
        if (only_screen && wcscmp(c.screen, only_screen) != 0)
            continue;
        for (int dark = 0; dark < darks; ++dark) {
            for (int di = 0; di < dpi_count; ++di) {
                if (spawn_one(c.screen, c.name, dark, dpis[di], out_dir) == 0)
                    ++written;
                else
                    ++failures;
            }
        }
    }
    std::printf("RENDER_DONE written=%d failures=%d\n", written, failures);
    return failures == 0 ? 0 : 1;
}

#include "render_flows.inc"

} // namespace

int main(int argc, char** argv)
{
    auto wide = [](const char* s) {
        std::wstring r;
        for (const char* p = s; *p; ++p)
            r.push_back(static_cast<wchar_t>(*p));
        return r;
    };
    if (argc >= 3 && std::string(argv[1]) == "--render-one") {
        if (argc < 7)
            return 1;
        const std::wstring dir = wide(argv[2]);
        const std::wstring screen = wide(argv[3]);
        const std::wstring name = wide(argv[4]);
        return run_one(dir, screen.c_str(), name.c_str(), std::atoi(argv[5]),
                       std::atoi(argv[6]));
    }
    if (argc >= 3 && std::string(argv[1]) == "--render") {
        const std::wstring dir = wide(argv[2]);
        std::wstring only = argc >= 4 ? wide(argv[3]) : std::wstring();
        bool full = false;
        if (only == L"all") { only.clear(); full = true; }
        return run_all(dir, only.empty() ? nullptr : only.c_str(), full);
    }
    if (argc >= 3 && std::string(argv[1]) == "--flows") {
        const std::wstring dir = wide(argv[2]);
        const std::wstring only = argc >= 4 ? wide(argv[3]) : std::wstring();
        return run_all_flows(dir, only.empty() ? nullptr : only.c_str());
    }
    std::printf("usage: test_render.exe --render <out_dir> [screen]\n"
                "       test_render.exe --flows <out_dir> [flow]\n");
    return 1;
}
