// Mixer render mode (tests executable only): unity-includes the real
// mixer_window.cpp in its own TU so its statics (g_win, paint, set_scale)
// are reachable without touching production code. Fake tracks are injected
// into the local MixerSessions object; refresh()/mixer_init() are never
// called, so no audio endpoint is opened and nothing is written. Hermetic:
// the LIGHTAPO_TEST_RENDER seam in mixer_sessions.cpp/mixer_window.cpp skips
// the held-keys registry read and COM init, so only theme/accent is read.
// Every PNG is also checked for rasterized label pixels (render_text_guard.h).
//
// System headers are included first (guarded) so the `private` macro below
// only affects mixer_sessions.h.
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <objbase.h>
#include <shellapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#define private public
#include "../gui/mixer_window.cpp"
#undef private

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "render_text_guard.h"
#include "render_ux.h"

namespace {

std::string g_rk_profile = "Gaming";
bool g_rk_unsaved = false;

// Lossless PNG writer (GDI+ PNG encoder): real DEFLATE compression in a valid
// PNG, same RGB pixels as the old stored-block writer. Input BGRA, top-down.
bool rk_write_png(const std::wstring& path, int w, int h, const uint8_t* bgra)
{
    const int stride = w * 4;
    if (w <= 0 || h <= 0 || !bgra)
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

MixerTrack rk_track(const wchar_t* exe, const wchar_t* name, float volume, float pan,
                    bool can_pan, bool muted, bool soloed)
{
    MixerTrack t;
    t.key = exe;
    t.exe = exe;
    t.name = name;
    t.volume = volume;
    t.pan = pan;
    t.can_pan = can_pan;
    t.muted = muted;
    t.soloed = soloed;
    t.audible = !muted;
    return t;
}

} // namespace

int run_mixer_render_one(const wchar_t* out_dir, const wchar_t* name, const Theme& theme, int dark,
                         int dpi)
{
    mixer_set_theme(theme);
    RECT work = dpi >= 144 ? RECT{ 0, 0, 2560, 1400 } : RECT{ 0, 0, 1920, 1040 };
    set_scale(static_cast<UINT>(dpi), work);
    if (!g_win.font || !g_win.title_font || !g_win.value_font) {
        std::printf("RENDER_FAIL mixer fonts\n");
        return 1;
    }
    g_win.host = MixerHost{};
    g_win.host.profile = []() -> const std::string* { return &g_rk_profile; };
    g_win.host.unsaved = []() { return g_rk_unsaved; };
    g_win.stale = true;
    g_win.scroll = 0;
    g_win.out_l = 0.5f;
    g_win.out_r = 0.3f;
    g_win.reduction = 3.0f;
    g_win.out_db_text = L"-6.0";
    g_limiter = { true, -1.0, 3.0, 0.0 };

    std::vector<MixerTrack> tracks;
    if (wcscmp(name, L"empty") == 0) {
    } else if (wcscmp(name, L"normal") == 0) {
        tracks = { rk_track(L"spotify.exe", L"Spotify", 0.8f, -0.3f, true, false, false),
                   rk_track(L"chrome.exe", L"Chrome", 0.5f, 0.0f, true, true, false),
                   rk_track(L"discord.exe", L"Discord", 1.0f, 0.2f, true, false, true) };
        g_rk_unsaved = true;
    } else if (wcscmp(name, L"scrolled") == 0) {
        for (int i = 0; i < 7; ++i) {
            wchar_t exe[32], nm[32];
            swprintf_s(exe, L"app%d.exe", i + 1);
            swprintf_s(nm, L"App %d", i + 1);
            tracks.push_back(rk_track(exe, nm, 0.1f * (i + 1), 0.0f, true, false, false));
        }
        g_win.scroll = 2;
    } else if (wcscmp(name, L"long-names") == 0) {
        tracks = { rk_track(L"a_very_long_application_executable_name_2026.exe",
                            L"A Very Long Application Name That Exceeds The Row Width 2026", 0.9f,
                            -1.0f, true, false, false),
                   rk_track(L"music.exe", L"Music Player With Another Extremely Long Name", 0.1f,
                            1.0f, true, false, false) };
        g_limiter.enabled = false;
    } else {
        std::printf("RENDER_FAIL mixer unknown case\n");
        return 1;
    }
    sessions().tracks_ = tracks;

    const int w = static_cast<int>(kWinW * g_win.scale + 0.5f);
    const int h = static_cast<int>(kWinH * g_win.scale + 0.5f);
    HDC mem = CreateCompatibleDC(nullptr);
    if (!mem)
        return 1;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        DeleteDC(mem);
        return 1;
    }
    HGDIOBJ old = SelectObject(mem, dib);
    RECT client = { 0, 0, w, h };
    paint(mem, client, nullptr);
    SelectObject(mem, old);

    size_t changed = 0;
    const uint32_t bg = reinterpret_cast<const uint32_t*>(bits)[0];
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (size_t i = 0; i < total; ++i)
        if (reinterpret_cast<const uint32_t*>(bits)[i] != bg)
            ++changed;
    bool ok = changed * 50 >= total;
    const RenderLabelProbe probes[] = {
        { L"title", (float)px(32), (float)py(10), (float)px(180), (float)py(44) },
        { L"applications", (float)px(40), (float)py(98), (float)px(240), (float)py(122) },
        { L"output", (float)px(40), (float)py(558), (float)px(220), (float)py(582) },
        { L"limiter", (float)px(340), (float)py(558), (float)px(540), (float)py(582) },
        { L"windows volume", (float)px(40), (float)py(634), (float)px(200), (float)py(656) },
    };
    const RenderGuardResult guard =
        ok ? render_check_labels(reinterpret_cast<const uint32_t*>(bits), w, h, 1.0f, probes,
                                 sizeof(probes) / sizeof(probes[0]))
           : RenderGuardResult{};
    if (!guard.ok) {
        std::printf("RENDER_FAIL text probe mixer/%ls: label \"%ls\" not rasterized "
                    "(ink=%zu min=%zu idx=%zu)\n",
                    name, guard.failed_label ? guard.failed_label : L"?", guard.ink, guard.min_ink,
                    guard.failed_index);
        ok = false;
    }
    const std::wstring path = std::wstring(out_dir) + L"\\mixer_" + name +
                              (dark ? L"_dark" : L"_light") +
                              (dpi == 144 ? L"-144.png" : L"-96.png");
    ok = ok && rk_write_png(path, w, h, reinterpret_cast<const uint8_t*>(bits));
    DeleteObject(dib);
    DeleteDC(mem);
    std::printf(ok ? "RENDER_OK %ls\n" : "RENDER_FAIL mixer %ls\n", path.c_str());
    return ok ? 0 : 1;
}

namespace {

struct MixerFlowState {
    std::string profile = "Gaming";
    bool unsaved = false;
    MixerLimiter limiter = { true, -1.0, 3.0, 0.0 };
    int open_presets = 0;
    int save_prompt = 0;
    int reload = 0;
    int mark_unsaved = 0;
};
static MixerFlowState g_mx;

static void mixer_flow_begin(const Theme& theme, const std::vector<MixerTrack>& tracks,
                             const MixerLimiter& limiter)
{
    mixer_set_theme(theme);
    RECT work = { 0, 0, 1920, 1040 };
    set_scale(96, work);
    g_mx = MixerFlowState{};
    g_mx.limiter = limiter;
    g_win.hwnd = nullptr;
    g_win.embedded = false;
    g_win.scroll = 0;
    g_win.hover = Hit();
    g_win.drag = Hit();
    g_win.drag_key.clear();
    g_win.limiter_dirty = false;
    g_win.stale = true;
    g_win.out_l = 0.5f;
    g_win.out_r = 0.3f;
    g_win.reduction = 3.0f;
    g_win.out_db_text = L"-6.0";
    g_win.level_text_div = 0;
    delete_background();
    MixerHost host;
    host.profile = []() -> const std::string* { return &g_mx.profile; };
    host.unsaved = []() { return g_mx.unsaved; };
    host.get_limiter = []() { return g_mx.limiter; };
    host.set_limiter = [](const MixerLimiter& l) {
        g_mx.limiter = l;
        return true;
    };
    host.open_presets = [](HWND) { ++g_mx.open_presets; };
    host.save_prompt = [](HWND) {
        ++g_mx.save_prompt;
        g_mx.unsaved = true;
    };
    host.reload_profile = [](HWND) {
        ++g_mx.reload;
        g_mx.unsaved = false;
    };
    host.mark_unsaved = []() {
        ++g_mx.mark_unsaved;
        g_mx.unsaved = true;
    };
    g_win.host = host;
    g_limiter = limiter;
    g_manual_release = 0.0;
    sessions().test_master_fake_ = true;
    sessions().test_master_volume_ = 0.5f;
    sessions().tracks_ = tracks;
    sessions().state_ = SoloState();
}

static std::vector<RenderLabelProbe> mixer_probes()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", (float)px(32), (float)py(10), (float)px(180), (float)py(44));
    add(L"applications", (float)px(40), (float)py(98), (float)px(240), (float)py(122));
    add(L"output", (float)px(40), (float)py(558), (float)px(220), (float)py(582));
    add(L"limiter", (float)px(340), (float)py(558), (float)px(540), (float)py(582));
    add(L"windows volume", (float)px(40), (float)py(634), (float)px(200), (float)py(656));
    return v;
}

static MixerTrack mk_track(const wchar_t* exe, const wchar_t* name, float volume, float pan,
                           bool can_pan)
{
    return rk_track(exe, name, volume, pan, can_pan, false, false);
}

} // namespace

int run_mixer_flows(const std::wstring& out_dir, const Theme& theme, const wchar_t* only_flow,
                    int* flows, int* steps, int* pngs)
{
    auto want = [&](const wchar_t* name) {
        return !only_flow || wcscmp(only_flow, name) == 0;
    };
    const int w = static_cast<int>(kWinW * 1.0f + 0.5f);
    const int h = static_cast<int>(kWinH * 1.0f + 0.5f);
    const std::wstring tag = L"light-96";
    int failures = 0;
    auto pixel_bound_paint = [&](HDC dc) {
        RECT client = { 0, 0, w, h };
        paint(dc, client, nullptr);
    };

    if (want(L"mixer_rows")) {
        ux::Report rep(L"mixer_rows", tag, out_dir);
        std::vector<MixerTrack> tracks = {
            mk_track(L"spotify.exe", L"Spotify", 0.8f, -0.3f, true),
            mk_track(L"chrome.exe", L"Chrome", 0.5f, 0.0f, true),
            mk_track(L"discord.exe", L"Discord", 1.0f, 0.2f, true),
        };
        mixer_flow_begin(theme, tracks, MixerLimiter{ true, -1.0, 3.0, 0.0 });

        rep.step(L"rows render and fader hit-test maps to row 0",
                 [&] {
                     Hit hit = hit_test(kSliderL + 20, kRowsY + 16);
                     UX_EXPECT(rep, hit.control == kFader && hit.index == 0,
                               "fader hit on first row");
                     UX_EXPECT(rep, hit_test(kRowsX + 66, kRowsY + 44).control == kMute,
                               "mute hit on first row");
                     UX_EXPECT(rep, hit_test(kRowsX + 110, kRowsY + 44).control == kSolo,
                               "solo hit on first row");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"fader drag changes row volume and marks unsaved",
                 [&] {
                     const int y = kRowsY + 16;
                     press(kSliderL + kSliderW / 4, y, false);
                     const std::vector<MixerTrack>& now = sessions().tracks();
                     UX_EXPECT(rep, g_win.drag.control == kFader, "fader drag captured");
                     UX_EXPECT(rep,
                               std::fabs(now[0].volume - fader_to_volume(0.25f)) < 0.002f,
                               "drag sets volume from slider position");
                     g_win.drag = Hit();
                     redraw();
                     UX_EXPECT(rep, g_mx.mark_unsaved > 0 && g_mx.unsaved,
                               "row edit marks mixer unsaved");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"fader wheel steps and double-click resets to 100%",
                 [&] {
                     const int y = kRowsY + 16;
                     float before = sessions().tracks()[0].volume;
                     wheel(kSliderL + 20, y, -1, false);
                     float after = sessions().tracks()[0].volume;
                     UX_EXPECT(rep, after < before - 0.01f, "wheel down lowers volume");
                     double_click(kSliderL + 20, y, false);
                     UX_EXPECT(rep, std::fabs(sessions().tracks()[0].volume - 1.0f) < 0.001f,
                               "double-click resets row volume");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"pan drag/wheel/double-click clamp and reset",
                 [&] {
                     const int y = kRowsY + 46;
                     press(kSliderL, y, false);
                     UX_EXPECT(rep, g_win.drag.control == kPan, "pan drag captured");
                     g_win.drag = Hit();
                     UX_EXPECT(rep, std::fabs(sessions().tracks()[0].pan + 1.0f) < 0.001f,
                               "pan drag clamps at -1");
                     wheel(kSliderL + 20, y, 1, false);
                     UX_EXPECT(rep,
                               std::fabs(sessions().tracks()[0].pan + 0.9f) < 0.02f,
                               "pan wheel steps +0.1");
                     double_click(kSliderL + 20, y, false);
                     UX_EXPECT(rep, std::fabs(sessions().tracks()[0].pan) < 0.001f,
                               "pan double-click resets center");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"mute button toggles row mute",
                 [&] {
                     const int y = kRowsY + 46;
                     press(kRowsX + 66, y, false);
                     UX_EXPECT(rep, sessions().tracks()[0].muted &&
                                        !sessions().tracks()[0].audible,
                               "mute marks row muted/inaudible");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"solo button isolates one row",
                 [&] {
                     const int y = kRowsY + kRowPitch + 46;
                     press(kRowsX + 110, y, false);
                     UX_EXPECT(rep, sessions().any_solo(), "solo active");
                     UX_EXPECT(rep, sessions().tracks()[1].soloed &&
                                        sessions().tracks()[1].audible &&
                                        !sessions().tracks()[2].audible,
                               "only soloed row audible");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"Ctrl+click solo adds a second soloed row",
                 [&] {
                     const int y = kRowsY + 2 * kRowPitch + 46;
                     press(kRowsX + 110, y, true);
                     UX_EXPECT(rep, sessions().tracks()[1].soloed &&
                                        sessions().tracks()[2].soloed &&
                                        sessions().tracks()[2].audible,
                               "additive solo keeps both rows audible");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());
        rep.finish();
        ++*flows;
        *steps += rep.step_no;
        *pngs += rep.pngs;
        failures += rep.failures;
    }

    if (want(L"mixer_limiter")) {
        ux::Report rep(L"mixer_limiter", tag, out_dir);
        std::vector<MixerTrack> tracks = {
            mk_track(L"spotify.exe", L"Spotify", 0.8f, 0.0f, true),
            mk_track(L"chrome.exe", L"Chrome", 0.5f, 0.0f, true),
        };
        mixer_flow_begin(theme, tracks, MixerLimiter{ true, -1.0, 3.0, 0.0 });

        rep.step(L"limiter ceiling drag/wheel clamps",
                 [&] {
                     const int y = kBottomY + 64;
                     press(kCeilingSliderL + 100, y, false);
                     UX_EXPECT(rep, g_win.drag.control == kCeiling, "ceiling drag captured");
                     drag_move(kCeilingSliderR + 100, y, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.ceiling_db - kLimiterCeilingMax) < 0.001,
                               "ceiling drag clamps at max");
                     g_win.drag = Hit();
                     wheel(kCeilingSliderL + 20, y, -1, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.ceiling_db - (kLimiterCeilingMax - 0.5)) < 0.001,
                               "ceiling wheel steps -0.5 dB");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"limiter lookahead buttons select and save",
                 [&] {
                     const int y = kBottomY + 104;
                     press(440 + 2 * 49 + 22, y, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.lookahead_ms - 6.0) < 0.001 &&
                                        std::fabs(g_mx.limiter.lookahead_ms - 6.0) < 0.001,
                               "lookahead 6 ms saved to host");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"limiter Auto release toggles to manual 50 ms",
                 [&] {
                     const int y = kBottomY + 146;
                     press(470, y, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.release_ms - 50.0) < 0.001 &&
                                        std::fabs(g_mx.limiter.release_ms - 50.0) < 0.31,
                               "Auto off restores manual 50 ms");
                     UX_EXPECT(rep, hit_test(kReleaseSliderL + 20, y).control == kRelease,
                               "release slider active in manual mode");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"limiter Auto release toggles back on",
                 [&] {
                     const int y = kBottomY + 146;
                     press(470, y, false);
                     UX_EXPECT(rep, g_limiter.release_ms <= 0.0 && g_mx.limiter.release_ms <= 0.0,
                               "Auto release enabled");
                     UX_EXPECT(rep, hit_test(kReleaseSliderL + 20, y).control != kRelease,
                               "release slider disabled in auto mode");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"limiter manual release drag clamps 10..1000 ms",
                 [&] {
                     const int y = kBottomY + 146;
                     press(470, y, false); // Auto -> manual
                     UX_EXPECT(rep, g_limiter.release_ms > 0.0, "manual release active");
                     press(kReleaseSliderL, y, false);
                     UX_EXPECT(rep, g_win.drag.control == kRelease, "release drag captured");
                     drag_move(kReleaseSliderL, y, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.release_ms - kReleaseKnobMin) < 0.01,
                               "release drag clamps at knob min");
                     drag_move(kReleaseSliderR, y, false);
                     UX_EXPECT(rep, std::fabs(g_limiter.release_ms - kLimiterReleaseMax) < 0.01,
                               "release drag clamps at max");
                     g_win.drag = Hit();
                     if (g_win.limiter_dirty)
                         save_limiter();
                     UX_EXPECT(rep, std::fabs(g_mx.limiter.release_ms - kLimiterReleaseMax) < 0.01,
                               "manual release saved to host");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"limiter switch off disables its hit areas",
                 [&] {
                     press(864 + 28, kBottomY + 8 + 14, false);
                     UX_EXPECT(rep, !g_limiter.enabled && !g_mx.limiter.enabled,
                               "limiter off saved");
                     UX_EXPECT(rep, hit_test(kCeilingSliderL + 20, kBottomY + 64).control == kNone,
                               "ceiling not hit while limiter off");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"master volume slider drag updates Windows volume (fake endpoint)",
                 [&] {
                     const int y = kMasterSliderY;
                     press(kMasterSliderL + kMasterSliderW / 2, y, false);
                     UX_EXPECT(rep, g_win.drag.control == kMaster, "master drag captured");
                     g_win.drag = Hit();
                     UX_EXPECT(rep,
                               std::fabs(sessions().test_master_volume_ -
                                         fader_to_volume(0.5f)) < 0.002f,
                               "master volume follows fader position");
                     UX_EXPECT(rep, g_mx.unsaved, "master drag marks unsaved");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());
        rep.finish();
        ++*flows;
        *steps += rep.step_no;
        *pngs += rep.pngs;
        failures += rep.failures;
    }

    if (want(L"mixer_scroll_controls")) {
        ux::Report rep(L"mixer_scroll_controls", tag, out_dir);
        std::vector<MixerTrack> tracks;
        for (int i = 0; i < 7; ++i) {
            wchar_t exe[32], nm[32];
            swprintf_s(exe, L"app%d.exe", i + 1);
            swprintf_s(nm, L"App %d", i + 1);
            tracks.push_back(mk_track(exe, nm, 0.1f * (i + 1), 0.0f, true));
        }
        mixer_flow_begin(theme, tracks, MixerLimiter{ true, -1.0, 3.0, 0.0 });

        rep.step(L"wheel and scrollbar drag scroll the app list",
                 [&] {
                     const int max_scroll = static_cast<int>(tracks.size()) - kVisible;
                     UX_EXPECT(rep, max_scroll > 0, "list overflows visible rows");
                     wheel(kRowsX + 100, kRowsY + 20, -1, false);
                     UX_EXPECT(rep, g_win.scroll == 1, "wheel down scrolls one row");
                     press(kScrollX + 4, kScrollTop, false);
                     UX_EXPECT(rep, g_win.drag.control == kScroll, "scrollbar drag captured");
                     drag_move(kScrollX + 4, kScrollTop + kScrollH, false);
                     g_win.drag = Hit();
                     UX_EXPECT(rep, g_win.scroll == max_scroll, "scrollbar drag clamps at end");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());

        rep.step(L"profile/save/ignore header controls call host callbacks",
                 [&] {
                     g_mx.unsaved = true;
                     press(kProfileL + 40, (kProfileT + kProfileB) / 2, false);
                     UX_EXPECT(rep, g_mx.open_presets == 1, "profile opens Presets");
                     press(kSaveL + 28, (kSaveT + kSaveB) / 2, false);
                     UX_EXPECT(rep, g_mx.save_prompt == 1, "Save calls save prompt");
                     press(kIgnoreL + 28, (kIgnoreT + kIgnoreB) / 2, false);
                     UX_EXPECT(rep, g_mx.reload == 1 && !g_mx.unsaved,
                               "Ignore reloads profile and clears unsaved");
                 },
                 pixel_bound_paint, w, h, theme.bg, mixer_probes());
        rep.finish();
        ++*flows;
        *steps += rep.step_no;
        *pngs += rep.pngs;
        failures += rep.failures;
    }
    return failures;
}
