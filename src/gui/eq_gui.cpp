#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <mmsystem.h>
#include <commctrl.h>
#include <objidl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <taskschd.h>

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

#include <cmath>
#include <cstdlib>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "config_format.h"
#include "hit_test.h"
#include "meter_shared.h"
#include "rtk_audio.h"
#include "audio_recorder.h"
#include "mixer_window.h"
#include "app_version.h"
#include "preset_utils.h"
#include "presets_logic.h"
#include "presets_window.h"
#include "update_check.h"
#include "diagnostics.h"
#include "tray.h"
#include "recordings_window.h"
#include "recorder_setup_window.h"
#include "ui_text.h"
#include "ui_scale.h"
#include "themed_menu.h"
#include "lightlink.h"

#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "taskschd.lib")
#endif

enum {
    TIMER_SAVE = 1,
    TIMER_METER = 2,
    TIMER_TRAY_CLICK = 3,
    TIMER_RECORDER = 4,
    TIMER_UPDATE_START = 5,
    TIMER_UPDATE_POLL = 6,
    TIMER_CONFIG_WATCH = 7,
    TIMER_LINK = 8,
    WM_UPDATE_RESULT = WM_APP + 11,
    WM_SHOW_EXISTING = WM_APP + 12,
    WM_UPDATE_PROGRESS = WM_APP + 13,
    WM_UPDATE_INSTALL_RESULT = WM_APP + 14,
    PROFILE_ID_SAVE = 9001,
    PROFILE_ID_SAVE_AS = 9002,
    PROFILE_ID_RENAME = 9003,
    PROFILE_ID_DELETE = 9004,
    HISTORY_ID_BASE = 7000,
    SETTINGS_ID_STARTUP = 6001,
    SETTINGS_ID_CLOSE_TRAY = 6002,
    SETTINGS_ID_TOPMOST = 6003,
    SETTINGS_ID_START_MIN = 6004,
    SETTINGS_ID_REMEMBER_POS = 6005,
    SETTINGS_ID_REALTEK_POPUP = 6006,
    SETTINGS_ID_MPO = 6007,
    SETTINGS_ID_UPDATE_AUTO = 6008,
    SETTINGS_ID_EMBEDDED_WINDOWS = 6009,
    SETTINGS_ID_DESKTOP_SHORTCUT = 6010,
    SETTINGS_ID_STARTMENU_SHORTCUT = 6011,
    FORMAT_ID_BASE = 8000,
    JACK_ROLE_ID_BASE = 8100,
    REC_SOURCE_ID_BASE = 8200,
    REC_AUTO_ID = 8300,
    REC_APP_ID_BASE = 8400,
    REC_APP_NONE = 8399
};

// Global hotkey: Ctrl+Alt+R toggles recording from any application.
static const int kRecHotkeyId = 1;
static const UINT kRecHotkeyMods = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
static const UINT kRecHotkeyVk = 'R';

// Layout in logical pixels (96 DPI). Everything is scaled by g_scale when drawn.
static const int kClientW = 960;
static const int kClientH = 824;

static const int kCardX = 16;
static const int kCardW = 928;
static const int kHeaderCardY = 6;
static const int kHeaderCardH = 58;
static const int kTitleCardW = 360;
static const int kPresetCardX = kCardX + kTitleCardW + 12;
static const int kPresetCardW = kCardW - kTitleCardW - 12;
static const int kTopCardY = 68;
static const int kTopCardH = 116;
static const int kBandCardY = 192;
static const int kBandCardH = 276;
static const int kMeterCardY = 508;
static const int kMeterCardH = 84;

static const int kTopLabelX = 36;
static const int kTrackX = 144;
static const int kTrackW = 692;
static const int kPreampY = 92;
static const int kBassGainY = 126;
static const int kBassFreqY = 160;
static const int kValueX = 852;
static const int kProfileL = 404;
static const int kProfileT = 19;
static const int kProfileR = 656;
static const int kProfileB = 51;
static const int kIgnoreL = 728;
static const int kIgnoreT = 19;
static const int kIgnoreR = 784;
static const int kIgnoreB = 51;
static const int kSaveL = 664;
static const int kSaveT = 19;
static const int kSaveR = 720;
static const int kSaveB = 51;
static const int kMixerL = 36;
static const int kMixerT = 536;
static const int kMixerR = 120;
static const int kMixerB = 564;
static const int kSettingsL = 792;
static const int kSettingsT = 19;
static const int kSettingsR = 880;
static const int kSettingsB = 51;
static const int kBypassL = 888;
static const int kBypassT = 19;
static const int kBypassR = 928;
static const int kBypassB = 51;

static const int kBackL = 832;
static const int kBackT = 23;
static const int kBackR = 928;
static const int kBackB = 53;
static const int kReadyCardY = 78;
static const int kReadyCardH = 112;
static const int kMicNavL = 588;
static const int kMicNavT = 116;
static const int kMicNavR = 692;
static const int kMicNavB = 152;
static const int kConnNavL = 700;
static const int kConnNavT = 116;
static const int kConnNavR = 804;
static const int kConnNavB = 152;
static const int kRepairBtnL = 812;
static const int kRepairBtnT = 116;
static const int kRepairBtnR = 916;
static const int kRepairBtnB = 152;
static const int kSetGridY = 202;
static const int kSetColumnGap = 12;
static const int kSetColumnW = (kCardW - kSetColumnGap) / 2;
static const int kSetRightX = kCardX + kSetColumnW + kSetColumnGap;
static const int kSetRowsOffset = 40;
static const int kSetRowH = 52;
static const int kSetRowCount = 9;
static const int kSetRowX = 28; // Connector popup hover inset; separate from Settings cards.
static const int kSetRowW = 904;
struct SettingGroupLayout {
    const char* title;
    int x;
    int y;
    int width;
    int row_count;
    int row_indices[4];
};
static const int kSetTwoRowCardH = 56 + 2 * kSetRowH;
static const int kSetFourRowCardH = 56 + 4 * kSetRowH;
static const SettingGroupLayout kSettingGroups[] = {
    { "Startup", kCardX, kSetGridY, kSetColumnW, 2, { 2, 5, -1, -1 } },
    { "Audio & integration", kCardX, kSetGridY + kSetTwoRowCardH + 12,
      kSetColumnW, 2, { 0, 1, -1, -1 } },
    { "Window", kSetRightX, kSetGridY, kSetColumnW, 4, { 3, 4, 6, 8 } },
    { "Updates", kSetRightX, kSetGridY + kSetFourRowCardH + 12,
      kSetColumnW, 1, { 7, -1, -1, -1 } },
};
static const int kSettingGroupCount = sizeof(kSettingGroups) / sizeof(kSettingGroups[0]);
static const int kPresetCardY = 598;
static const int kPresetCardH = 92;
static const int kScopeL = 556;
static const int kScopeT = kPresetCardY + (kPresetCardH - 36) / 2;
static const int kScopeR = 916;
static const int kScopeB = kScopeT + 36;
static const int kScopeSegL[3] = { 558, 632, 746 };
static const int kScopeSegR[3] = { 630, 744, 914 };
static const int kUpdateCardY = 702;
static const int kUpdateCardH = 106;
static const int kUpdateBtnL = 592;
static const int kUpdateBtnT = kUpdateCardY + 25;
static const int kUpdateBtnR = 748;
static const int kUpdateBtnB = kUpdateBtnT + 40;
static const int kDiagBtnL = 756;
static const int kDiagBtnT = kUpdateCardY + 25;
static const int kDiagBtnR = 916;
static const int kDiagBtnB = kDiagBtnT + 40;
static const int kUpdateProgressL = 44;
static const int kUpdateProgressT = kUpdateCardY + 70;
static const int kUpdateProgressR = 536;
static const int kUpdateProgressB = kUpdateProgressT + 6;
// Compat only: About card was added after this version; handlers stay inert.
static const int kAboutCardY = kUpdateCardY + kUpdateCardH + 8;
static const int kAboutCardH = 92;
static const int kAboutLinkL = 744;
static const int kAboutLinkT = kAboutCardY + 30;
static const int kAboutLinkR = 916;
static const int kAboutLinkB = kAboutLinkT + 32;

// Microphone page layout.
static const int kMicVolCardY = 78;
static const int kMicVolCardH = 128;
static const int kMicVolTrackL = 44;
static const int kMicVolTrackR = 820;
static const int kMicVolY = 132;
static const int kMicMuteL = 842;
static const int kMicMuteT = 120;
static const int kMicMuteR = 916;
static const int kMicMuteB = 146;
static const int kMicBoostL = 220;
static const int kMicBoostT = 156;
static const int kMicBoostR = 360;
static const int kMicBoostB = 192;
static const int kMicFxCardY = 218;
static const int kMicFxCardH = 172;
static const int kMicNsRowT = 252;
static const int kMicAecRowT = 304;
static const int kMicRowH = 52;
static const int kMicToggleX = 880;
static const int kMicFmtCardY = 402;
static const int kMicFmtCardH = 122;
static const int kMicFmtFieldL = 44;
static const int kMicFmtFieldT = 462;
static const int kMicFmtFieldR = 360;
static const int kMicFmtFieldB = 496;
static const int kMicFmtResetL = 372;
static const int kMicFmtResetR = 452;

// Connectors page layout.
static const int kConnPopupCardY = 78;
static const int kConnPopupCardH = 82;
static const int kConnRetaskCardY = 168;
static const int kConnRetaskCardH = 184;
static const int kConnRetaskCardGap = 8;
static const int kConnJackY = 232;
static const int kConnJackH = 32;
static const int kConnJackStep = 34;
static const int kConnJackBackL = 36;
static const int kConnJackBackR = 460;
static const int kConnJackFrontL = 472;
static const int kConnJackFrontR = 920;
static const int kConnRecCardH = 142;
static const int kConnRecH = 44;

// Recorder module layout (main page, below peak meter).
static const int kRecCardY = 600;
static const int kRecCardH = 208;
static const int kRecButtonL = 272;
static const int kRecButtonT = 628;
static const int kRecButtonR = 402;
static const int kRecButtonB = 672;
static const int kRecPauseL = 558;
static const int kRecPauseT = 628;
static const int kRecPauseR = 688;
static const int kRecPauseB = 672;
static const int kRecTimerX = 410;
static const int kRecTimerY = 628;
static const int kRecTimerW = 140;
static const int kRecTimerH = 44;
static const int kRecSettingsL = 800;
static const int kRecSettingsT = 656;
static const int kRecSettingsR = 916;
static const int kRecSettingsB = 686;
static const int kRecListBtnL = 800;
static const int kRecListBtnT = 618;
static const int kRecListBtnR = 916;
static const int kRecListBtnB = 648;
static const int kRecMicL = 44;
static const int kRecMicR = 452;
static const int kRecStereoL = 508;
static const int kRecStereoR = 916;
static const int kRecSliderLabelY = 690;
static const int kRecSliderTrackY = 722;
static const int kRecSliderHitT = 704;
static const int kRecSliderHitB = 738;
static const int kRecMeterBarL = 64;
static const int kRecMeterBarY1 = 744;
static const int kRecMeterBarY2 = 762;
static const int kRecMeterBarW = 760;
static const int kRecMeterBarH = 6;

static const int kBandLeft = 72;
static const int kBandRight = 932;
static const int kValuesY = 204;
static const int kFaderTop = 236;
static const int kFaderBottom = 428;
static const int kFreqLabelY = 442;

static const int kMeterBarL = 180;
static const int kMeterBarY1 = 532;
static const int kMeterBarY2 = 552;
static const int kMeterBarW = 500;
static const int kMeterBarH = 6;

static LightEqConfig g_cfg;
static double g_manual_preamp_db = 0.0; // user's preamp setting; auto clip lowers g_cfg.preamp_db only
static char g_status[256] = "";
static ULONGLONG g_status_until = 0;

static HFONT g_font;
static HFONT g_small_font;
static HFONT g_small_bold_font;
static HFONT g_title_font;
static HFONT g_header_font;
static HFONT g_button_font;
static HFONT g_icon_font;

static float g_scale = 1.0f;
static ULONG_PTR g_gdiplus_token = 0;

static Theme g_theme;
static bool g_dark = false;

static HANDLE g_meter_file = INVALID_HANDLE_VALUE;
static HANDLE g_meter_map = nullptr;
static LightEqMeterShared* g_meter = nullptr;
static float g_disp_l = 0.0f;
static float g_disp_r = 0.0f;
static float g_num_l = 0.0f;
static float g_num_r = 0.0f;
static float g_limiter_gr_db = 0.0f;
static int g_meter_text_div = 0;

enum DragKind {
    DRAG_NONE = 0,
    DRAG_PREAMP,
    DRAG_BASS_GAIN,
    DRAG_BASS_FREQ,
    DRAG_BAND
};

static int g_drag_kind = DRAG_NONE;
static int g_drag_band = -1;
static bool g_profile_hover = false;
static bool g_profile_pressed = false;
static bool g_mixer_hover = false;
static bool g_mixer_pressed = false;
static bool g_save_hover = false;
static bool g_save_pressed = false;
static bool g_ignore_hover = false;
static bool g_ignore_pressed = false;
static bool g_settings_hover = false;
static bool g_settings_pressed = false;
static bool g_update_auto = true;
static bool g_update_checking = false;
static bool g_update_checked = false;
static bool g_update_error = false;
static std::string g_update_latest;
static std::string g_update_url;
static std::string g_update_setup_url;
static std::string g_update_sha_url;
static int g_update_stage = 0; // 0 idle, 1 checking, 2 downloading, 3 verifying, 4 installing
static int g_update_percent = -1;
static std::string g_update_install_error;
static bool g_update_pending_install = false;
static bool g_update_btn_hover = false;
static bool g_update_btn_pressed = false;
static bool g_repair_btn_hover = false;
static bool g_repair_btn_pressed = false;
static bool g_diag_btn_hover = false;
static bool g_diag_btn_pressed = false;
static bool g_about_link_hover = false;
static bool g_about_link_pressed = false;
static ReadinessState g_cached_readiness;
static bool g_readiness_valid = false;
static int g_preset_scope = kPresetScopeMixer;
static int g_scope_hover = -1;
static int g_scope_pressed = -1;
static bool g_config_stamp_valid = false;
static ULONGLONG g_config_mtime = 0;
static DWORD g_config_size = 0;
static bool g_bypass_hover = false;
static bool g_bypass_pressed = false;
static bool g_clip_guard = true;
static bool g_clip_hover = false;
static bool g_clip_pressed = false;
static LONG g_clip_last_tick = 0;
static ULONGLONG g_clip_last_reduce = 0;
static int g_rec_source = RECORDER_SOURCE_STEREO;
static bool g_rec_auto_level = false;
static bool g_rec_stereo_eq = false;
static bool g_rec_output_mp4 = false;
static float g_rec_mic_db = 0.0f;
static float g_rec_stereo_db = 0.0f;
static bool g_rec_ui_active = false;
static bool g_rec_stop_pending = false;
static bool g_rec_stop_copy = false;
static bool g_rec_stop_notify = false;
static bool g_rec_stop_prompts = true;
static float g_rec_meter_l = 0.0f;
static float g_rec_meter_r = 0.0f;
static float g_rec_num_l = 0.0f;
static float g_rec_num_r = 0.0f;
static int g_rec_text_div = 0;
static bool g_minimize_on_close = true;
static bool g_always_on_top = false;
static bool g_start_minimized = false;
static bool g_remember_pos = false;
static bool g_realtek_detected = false;
static bool g_realtek_popup_disabled = false;
static std::string g_driver_name;
static std::string g_driver_version;
static int g_view = 0; // 0 = main, 1 = settings, 2 = microphone, 3 = connectors
static bool g_mic_nav_hover = false;
static bool g_mic_nav_pressed = false;
static bool g_conn_nav_hover = false;
static bool g_conn_nav_pressed = false;
static bool g_mic_available = false;
static float g_mic_volume = 1.0f;
static bool g_mic_muted = false;
static bool g_mic_boost_ok = false;
static float g_mic_boost_db = 0.0f;
static float g_mic_boost_min = 0.0f;
static float g_mic_boost_max = 30.0f;
static float g_mic_boost_step = 10.0f;
static bool g_mic_ns = false;
static bool g_mic_ns_ok = false;
static bool g_mic_aec = false;
static bool g_mic_aec_ok = false;
static RtkCaptureFormat g_mic_format;
static bool g_mic_format_ok = false;
static std::vector<RtkCaptureFormat> g_mic_formats;
static bool g_conn_popup_disabled = false;
static bool g_conn_rec_separate = false;
static std::vector<RtkJackPin> g_conn_pins;
static bool g_back_hover = false;
static bool g_back_pressed = false;
enum MicControl {
    MIC_CTL_NONE = 0,
    MIC_CTL_VOLUME = 1,
    MIC_CTL_MUTE = 2,
    MIC_CTL_BOOST_UP = 3,
    MIC_CTL_BOOST_DOWN = 4,
    MIC_CTL_NS = 5,
    MIC_CTL_AEC = 6,
    MIC_CTL_FORMAT = 7,
    MIC_CTL_RESET = 8
};

enum ConnectorControl {
    CONN_CTL_NONE = 0,
    CONN_CTL_POPUP = 1,
    CONN_CTL_REC_TIE = 2,
    CONN_CTL_REC_SEP = 3,
    CONN_CTL_JACK_BASE = 100
};

enum RecorderControl {
    REC_CTL_NONE = 0,
    REC_CTL_RECORD = 1,
    REC_CTL_SETTINGS = 2,
    REC_CTL_PAUSE = 3,
    REC_CTL_LIST = 4,
    REC_CTL_MIC_SLIDER = 5,
    REC_CTL_STEREO_SLIDER = 6
};

static int g_mic_hover = MIC_CTL_NONE;
static int g_mic_pressed = MIC_CTL_NONE;
static int g_conn_hover = CONN_CTL_NONE;
static int g_conn_pressed = CONN_CTL_NONE;
static int g_rec_hover = REC_CTL_NONE;
static int g_rec_pressed = REC_CTL_NONE;
static bool g_mic_dragging_volume = false;
static int g_hover_setting = -1;
static int g_pressed_setting = -1;
static bool g_unsaved = false;
static bool g_embedded_windows = false;
static int g_hover_kind = DRAG_NONE;
static int g_hover_band = -1;
static int g_wheel_accum = 0;
static bool g_save_pending = false;

static std::vector<std::string> g_profiles;
static std::string g_profile;
static std::vector<std::string> g_history_files;

static HICON g_icon_big = nullptr;
static HICON g_icon_small = nullptr;
static UINT g_msg_taskbar_created = 0;
static DWORD g_last_tray_dblclick = 0;
static POINT g_tray_click_pt = {};
static bool g_really_quit = false;
static bool g_lightlink_ready = false;
static bool g_silent = false; // --silent startup: no window, no tray until show_window

// Min/max limits live in config_format.h, shared with the audio engine.
static const double kPreampStep = 0.25;
static const double kBassGainStep = 0.25;
static const double kBassFreqStep = 1.0;
static const double kBandStep = 0.5;

static double clamp_d(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static double snap_d(double v, double step)
{
    return std::round(v / step) * step;
}

static void set_status(const char* text)
{
    strncpy_s(g_status, text, _TRUNCATE);
    g_status_until = GetTickCount64() + 2000;
}

static std::string freq_label(double f)
{
    char buf[32];
    if (f >= 1000.0)
        snprintf(buf, sizeof(buf), "%.3gk", f / 1000.0);
    else
        snprintf(buf, sizeof(buf), "%.3g", f);
    return buf;
}

static std::string gain_label(double g)
{
    char buf[32];
    if (std::fabs(g - std::round(g)) < 0.05)
        snprintf(buf, sizeof(buf), "%.0f", g);
    else
        snprintf(buf, sizeof(buf), "%.1f", g);
    return buf;
}

static float band_center_x(int i)
{
    int count = (int)g_cfg.bands.size();
    if (count <= 0) return (float)kBandLeft;
    float col_w = (float)(kBandRight - kBandLeft) / (float)count;
    return (float)kBandLeft + (i + 0.5f) * col_w;
}

static float band_col_width()
{
    int count = (int)g_cfg.bands.size();
    if (count <= 0) return 0.0f;
    return (float)(kBandRight - kBandLeft) / (float)count;
}

static float band_y_for_gain(double gain)
{
    double t = (kBandMax - gain) / (kBandMax - kBandMin);
    return (float)(kFaderTop + t * (kFaderBottom - kFaderTop));
}

static double band_gain_for_y(int y)
{
    double t = (double)(y - kFaderTop) / (double)(kFaderBottom - kFaderTop);
    double gain = kBandMax - t * (kBandMax - kBandMin);
    return snap_d(clamp_d(gain, kBandMin, kBandMax), kBandStep);
}

static int nearest_band(int x)
{
    int count = (int)g_cfg.bands.size();
    if (count <= 0) return -1;
    float col_w = band_col_width();
    int idx = (int)std::floor((x - kBandLeft) / col_w);
    if (idx < 0) idx = 0;
    if (idx >= count) idx = count - 1;
    return idx;
}

static bool point_in(int x, int y, int l, int t, int r, int b)
{
    return x >= l && x <= r && y >= t && y <= b;
}

// Without unsaved edits the Save/Ignore icons are hidden, so stretch the
// profile selector to sit next to Settings instead of floating mid-header.
static int profile_r()
{
    return g_unsaved ? kProfileR : (kSettingsL - 8);
}

static bool point_in_profile(int x, int y)
{
    return point_in(x, y, kProfileL, kProfileT, profile_r(), kProfileB);
}

static bool point_in_mixer(int x, int y)
{
    return point_in(x, y, kMixerL, kMixerT, kMixerR, kMixerB);
}

static bool point_in_save(int x, int y)
{
    return g_unsaved && point_in(x, y, kSaveL, kSaveT, kSaveR, kSaveB);
}

static bool point_in_ignore(int x, int y)
{
    return g_unsaved && point_in(x, y, kIgnoreL, kIgnoreT, kIgnoreR, kIgnoreB);
}

static bool point_in_settings(int x, int y)
{
    return point_in(x, y, kSettingsL, kSettingsT, kSettingsR, kSettingsB);
}

static bool point_in_bypass(int x, int y)
{
    return point_in(x, y, kBypassL, kBypassT, kBypassR, kBypassB);
}

static bool point_in_clip(int x, int y)
{
    return point_in(x, y, 880, 536, 928, 564);
}

static bool point_in_preamp_slider(int x, int y)
{
    return point_in(x, y, kTrackX - 12, kPreampY - 16, kTrackX + kTrackW + 12, kPreampY + 16);
}

static bool point_in_bass_gain_slider(int x, int y)
{
    return point_in(x, y, kTrackX - 12, kBassGainY - 16, kTrackX + kTrackW + 12, kBassGainY + 16);
}

static bool point_in_bass_freq_slider(int x, int y)
{
    return point_in(x, y, kTrackX - 12, kBassFreqY - 16, kTrackX + kTrackW + 12, kBassFreqY + 16);
}

static bool point_in_back(int x, int y)
{
    return point_in(x, y, kBackL, kBackT, kBackR, kBackB);
}

static bool point_in_update_button(int x, int y)
{
    return point_in(x, y, kUpdateBtnL, kUpdateBtnT, kUpdateBtnR, kUpdateBtnB);
}

static bool point_in_repair_button(int x, int y)
{
    return point_in(x, y, kRepairBtnL, kRepairBtnT, kRepairBtnR, kRepairBtnB);
}

static bool point_in_diag_button(int x, int y)
{
    return point_in(x, y, kDiagBtnL, kDiagBtnT, kDiagBtnR, kDiagBtnB);
}

static bool point_in_about_link(int x, int y)
{
    return point_in(x, y, kAboutLinkL, kAboutLinkT, kAboutLinkR, kAboutLinkB);
}

static int scope_segment_at(int x, int y)
{
    if (y < kScopeT + 2 || y >= kScopeB - 2)
        return -1;
    for (int i = 0; i < 3; i++)
        if (x >= kScopeSegL[i] && x < kScopeSegR[i])
            return i;
    return -1;
}

static int setting_row_at(int x, int y)
{
    for (int group_index = 0; group_index < kSettingGroupCount; ++group_index) {
        const SettingGroupLayout& group = kSettingGroups[group_index];
        if (x < group.x + 4 || x >= group.x + group.width - 4)
            continue;
        const int first_row_y = group.y + kSetRowsOffset;
        if (y < first_row_y || y >= first_row_y + group.row_count * kSetRowH)
            continue;
        const int group_row = (y - first_row_y) / kSetRowH;
        return group.row_indices[group_row];
    }
    return -1;
}

static bool mic_boost_up_hit(int x, int y)
{
    return point_in(x, y, kMicBoostR - 28, kMicBoostT, kMicBoostR, (kMicBoostT + kMicBoostB) / 2);
}

static bool mic_boost_down_hit(int x, int y)
{
    return point_in(x, y, kMicBoostR - 28, (kMicBoostT + kMicBoostB) / 2, kMicBoostR, kMicBoostB);
}

static int mic_control_at(int x, int y)
{
    if (!g_mic_available)
        return MIC_CTL_NONE;
    if (point_in(x, y, kMicVolTrackL - 12, kMicVolY - 18, kMicVolTrackR + 12, kMicVolY + 18))
        return MIC_CTL_VOLUME;
    if (point_in(x, y, kMicMuteL, kMicMuteT, kMicMuteR, kMicMuteB))
        return MIC_CTL_MUTE;
    if (mic_boost_up_hit(x, y))
        return MIC_CTL_BOOST_UP;
    if (mic_boost_down_hit(x, y))
        return MIC_CTL_BOOST_DOWN;
    if (point_in(x, y, 28, kMicNsRowT, 932, kMicNsRowT + kMicRowH))
        return MIC_CTL_NS;
    if (point_in(x, y, 28, kMicAecRowT, 932, kMicAecRowT + kMicRowH))
        return MIC_CTL_AEC;
    if (point_in(x, y, kMicFmtFieldL, kMicFmtFieldT, kMicFmtFieldR, kMicFmtFieldB))
        return MIC_CTL_FORMAT;
    if (point_in(x, y, kMicFmtResetL, kMicFmtFieldT, kMicFmtResetR, kMicFmtFieldB))
        return MIC_CTL_RESET;
    return MIC_CTL_NONE;
}

static int connector_row_cap()
{
    // Keep the Recording Device card fully on the page for any pin count.
    const int rec_reserve = kConnRecCardH + kConnRetaskCardGap + 8;
    const int bottom_limit = kClientH - rec_reserve;
    const int rows = (bottom_limit - 20 - kConnJackY - kConnJackH) / kConnJackStep + 1;
    return rows < 1 ? 1 : rows;
}

static bool connector_jack_rect(int index, int* l, int* t, int* r, int* b)
{
    if (index < 0 || index >= (int)g_conn_pins.size())
        return false;
    int back_row = 0, front_row = 0;
    const int cap = connector_row_cap();
    for (int i = 0; i <= index; i++) {
        int row = 0;
        if (g_conn_pins[i].front)
            row = front_row++;
        else
            row = back_row++;
        if (i == index) {
            if (row >= cap)
                return false;
            bool front = g_conn_pins[i].front;
            *l = front ? kConnJackFrontL : kConnJackBackL;
            *r = front ? kConnJackFrontR : kConnJackBackR;
            *t = kConnJackY + row * kConnJackStep;
            *b = *t + kConnJackH;
            return true;
        }
    }
    return false;
}

static int connector_retask_card_h()
{
    int back = 0, front = 0;
    for (const RtkJackPin& pin : g_conn_pins) {
        if (pin.front)
            front++;
        else
            back++;
    }
    int rows = back > front ? back : front;
    if (rows < 3)
        rows = 3;
    const int cap = connector_row_cap();
    if (rows > cap)
        rows = cap;
    const int bottom = kConnJackY + (rows - 1) * kConnJackStep + kConnJackH + 20;
    int h = bottom - kConnRetaskCardY;
    return h < kConnRetaskCardH ? kConnRetaskCardH : h;
}

static int connector_rec_card_y()
{
    return kConnRetaskCardY + connector_retask_card_h() + kConnRetaskCardGap;
}

static int connector_rec_tie_t() { return connector_rec_card_y() + 38; }
static int connector_rec_sep_t() { return connector_rec_card_y() + 84; }

static int connector_control_at(int x, int y)
{
    if (!g_realtek_detected)
        return CONN_CTL_NONE;
    if (point_in(x, y, 28, kConnPopupCardY + 2, 932, kConnPopupCardY + kConnPopupCardH - 2))
        return CONN_CTL_POPUP;
    if (point_in(x, y, 28, connector_rec_tie_t(), 932, connector_rec_tie_t() + kConnRecH))
        return CONN_CTL_REC_TIE;
    if (point_in(x, y, 28, connector_rec_sep_t(), 932, connector_rec_sep_t() + kConnRecH))
        return CONN_CTL_REC_SEP;
    for (int i = 0; i < (int)g_conn_pins.size(); i++) {
        int l, t, r, b;
        if (connector_jack_rect(i, &l, &t, &r, &b) && point_in(x, y, l, t, r, b))
            return CONN_CTL_JACK_BASE + i;
    }
    return CONN_CTL_NONE;
}

static int recorder_control_at(int x, int y)
{
    if (point_in(x, y, kRecButtonL, kRecButtonT, kRecButtonR, kRecButtonB))
        return REC_CTL_RECORD;
    if (recorder_is_recording() &&
        point_in(x, y, kRecPauseL, kRecPauseT, kRecPauseR, kRecPauseB))
        return REC_CTL_PAUSE;
    if (!recorder_is_recording() &&
        point_in(x, y, kRecSettingsL, kRecSettingsT, kRecSettingsR, kRecSettingsB))
        return REC_CTL_SETTINGS;
    if (point_in(x, y, kRecListBtnL, kRecListBtnT, kRecListBtnR, kRecListBtnB))
        return REC_CTL_LIST;
    if (point_in(x, y, kRecMicL - 8, kRecSliderHitT, kRecMicR + 8, kRecSliderHitB))
        return REC_CTL_MIC_SLIDER;
    if (point_in(x, y, kRecStereoL - 8, kRecSliderHitT, kRecStereoR + 8, kRecSliderHitB))
        return REC_CTL_STEREO_SLIDER;
    return REC_CTL_NONE;
}

static void reset_page_interaction()
{
    g_mic_hover = MIC_CTL_NONE;
    g_mic_pressed = MIC_CTL_NONE;
    g_conn_hover = CONN_CTL_NONE;
    g_conn_pressed = CONN_CTL_NONE;
    g_rec_hover = REC_CTL_NONE;
    g_rec_pressed = REC_CTL_NONE;
    g_mic_dragging_volume = false;
    g_back_hover = false;
    g_back_pressed = false;
    g_update_btn_hover = false;
    g_update_btn_pressed = false;
    g_repair_btn_hover = false;
    g_repair_btn_pressed = false;
    g_diag_btn_hover = false;
    g_diag_btn_pressed = false;
    g_about_link_hover = false;
    g_about_link_pressed = false;
    g_scope_hover = -1;
    g_scope_pressed = -1;
}

static int px(float v);
static int logical_x(int physical);
static void fill_round(HDC dc, float l, float t, float r, float b, float radius, COLORREF fill,
                       const COLORREF* border);
static void draw_text(HDC dc, const std::string& text, int x, int y, int w, int h, UINT flags,
                      HFONT font, COLORREF color);
static void draw_plain_button(HDC dc, int l, int t, int r, int b, const char* text,
                              bool hover, bool pressed, bool disabled);
static void draw_action_button(HDC dc, int l, int t, int r, int b, const char* text,
                               COLORREF accent, bool hover, bool pressed);
static void draw_chevron(HDC dc, int cx, int cy, bool up);
static void apply_title_bar(HWND hwnd);
static COLORREF shade_color(COLORREF c, float f);
static bool write_engine_config();
static bool save_working_state();
static void open_mixer(HWND hwnd);
static RecordingsHost recordings_host();
static void lightlink_publish_state();
static void set_ui_timers(HWND hwnd, bool visible);
static void maybe_auto_update_check(HWND hwnd);
static void log_line(const char* fmt, ...);
static std::string wide_to_utf8(const std::wstring& w);
static std::wstring utf8_to_wide(const std::string& s);
static HWND g_main_hwnd = nullptr;

#ifdef LIGHTAPO_TEST_RENDER
// Tests-only windowless flow harness seams. Production builds never define
// LIGHTAPO_TEST_RENDER, so none of this exists there.
struct PromptState;
static bool g_test_flow_mode = false;
static std::string g_test_opened_window;
static void (*g_test_prompt_driver)(PromptState* st) = nullptr;
void test_profile_store_reset();
bool test_profile_store_has(const std::string& name);
void test_profile_store_set(const std::string& name, const LightEqConfig& cfg);
void test_profile_store_remove(const std::string& name);
void test_profile_store_rename(const std::string& old_name, const std::string& new_name);
size_t test_profile_store_count();
std::string test_profile_store_name_at(size_t index);
void test_history_store_clear();
void test_history_store_add(const std::string& label, const std::string& path,
                            const LightEqConfig& cfg);
size_t test_history_store_count();
std::string test_history_store_path_at(size_t index);
#endif

static bool open_meter_shared()
{
    if (g_meter)
        return true;
    g_meter_file = CreateFileW(lighteq_meter_path(),
                               GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_meter_file == INVALID_HANDLE_VALUE)
        return false;
    g_meter_map = CreateFileMappingW(g_meter_file, nullptr, PAGE_READWRITE, 0,
                                     sizeof(LightEqMeterShared), nullptr);
    if (!g_meter_map) {
        CloseHandle(g_meter_file);
        g_meter_file = INVALID_HANDLE_VALUE;
        return false;
    }
    g_meter = reinterpret_cast<LightEqMeterShared*>(
        MapViewOfFile(g_meter_map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0,
                      sizeof(LightEqMeterShared)));
    if (!g_meter) {
        CloseHandle(g_meter_map);
        CloseHandle(g_meter_file);
        g_meter_map = nullptr;
        g_meter_file = INVALID_HANDLE_VALUE;
        return false;
    }
    return true;
}

static void close_meter_shared()
{
    if (g_meter) {
        UnmapViewOfFile(g_meter);
        g_meter = nullptr;
    }
    if (g_meter_map) {
        CloseHandle(g_meter_map);
        g_meter_map = nullptr;
    }
    if (g_meter_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_meter_file);
        g_meter_file = INVALID_HANDLE_VALUE;
    }
}

static bool save_atomic(const LightEqConfig& cfg)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)cfg;
        return true;
    }
#endif
    CreateDirectoryW(lighteq_data_dir(), nullptr);
    const wchar_t* final_path = lighteq_config_path();
    wchar_t tmp_path[MAX_PATH];
    wcscpy_s(tmp_path, final_path);
    wchar_t* dot = wcsrchr(tmp_path, L'.');
    if (dot && wcslen(dot) <= 8)
        wcscpy_s(dot, 8, L".tmp");
    else
        wcscat_s(tmp_path, L".tmp");
    if (!save_lighteq_config(tmp_path, cfg))
        return false;
    // The audio engine or an antivirus may be reading the file right now, so try for a moment.
    for (int i = 0; i < 20; i++) {
        if (MoveFileExW(tmp_path, final_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION)
            return false;
        Sleep(10);
    }
    return false;
}

struct PromptState {
    const char* label;
    const char* initial;
    const char* ok_text;
    const char* cancel_text;
    bool input;
    bool alert;
    HWND hwnd;
    HWND edit;
    HBRUSH edit_brush;
    bool ok;
    bool hover_ok;
    bool hover_cancel;
    bool pressed_ok;
    bool pressed_cancel;
    std::string result;
};

static void paint_prompt(HDC dc, PromptState* st);
static void apply_title_bar(HWND hwnd);

static const int kPromptContentX = 26;
static const int kPromptContentW = 368;
static const int kPromptAlertOkL = 168;
static const int kPromptAlertOkR = 252;
static const int kPromptOkL = 121;
static const int kPromptOkR = 205;
static const int kPromptCancelL = 215;
static const int kPromptCancelR = 299;

static bool prompt_point_in(int x, int y, int l, int t, int r, int b)
{
    return x >= l && x <= r && y >= t && y <= b;
}

// 1 = OK, 2 = Cancel, 0 = outside. Shared by the real prompt proc and the
// windowless flow harness.
static int prompt_button_at(const PromptState* st, int x, int y)
{
    if (!st)
        return 0;
    const int ok_l = st->alert ? kPromptAlertOkL : kPromptOkL;
    const int ok_r = st->alert ? kPromptAlertOkR : kPromptOkR;
    if (prompt_point_in(x, y, ok_l, 98, ok_r, 128))
        return 1;
    if (!st->alert && prompt_point_in(x, y, kPromptCancelL, 98, kPromptCancelR, 128))
        return 2;
    return 0;
}

// Enter confirms; Escape cancels, or confirms an alert (single OK button).
static int prompt_key_command(const PromptState* st, WPARAM vk)
{
    if (vk == VK_RETURN)
        return IDOK;
    if (vk == VK_ESCAPE)
        return (st && st->alert) ? IDOK : IDCANCEL;
    return 0;
}

static void finish_prompt_state(PromptState* st, bool ok, const std::string& edit_text)
{
    if (!st)
        return;
    if (ok && st->input)
        st->result = edit_text;
    st->ok = ok;
}

static void finish_prompt(HWND dlg, PromptState* st, bool ok)
{
    if (!st) {
        DestroyWindow(dlg);
        return;
    }
    std::string edit_text;
    if (ok && st->input && st->edit) {
        wchar_t buf[256] = {};
        GetWindowTextW(st->edit, buf, 256);
        edit_text = wide_to_utf8(buf);
    }
    finish_prompt_state(st, ok, edit_text);
    DestroyWindow(dlg);
}

static LRESULT CALLBACK prompt_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    PromptState* st = reinterpret_cast<PromptState*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = reinterpret_cast<CREATESTRUCTA*>(lp);
        st = reinterpret_cast<PromptState*>(cs->lpCreateParams);
        st->hwnd = hwnd;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        if (st->input) {
            HINSTANCE inst = cs->hInstance;
            std::wstring winit = utf8_to_wide(st->initial);
            HWND edit = CreateWindowExW(0, L"EDIT", winit.c_str(),
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                        px(26), px(52), px(368), px(22), hwnd,
                                        (HMENU)(INT_PTR)1001, inst, nullptr);
            SendMessageW(edit, WM_SETFONT, (WPARAM)g_font, TRUE);
            st->edit = edit;
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint_prompt(mem, st);
        BitBlt(hdc, 0, 0, client.right, client.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        if (st) {
            HDC dc = (HDC)wp;
            SetBkColor(dc, g_theme.control);
            SetTextColor(dc, g_theme.text);
            return (LRESULT)(st->edit_brush ? st->edit_brush : GetStockObject(WHITE_BRUSH));
        }
        break;
    }
    case WM_MOUSEMOVE: {
        if (!st)
            break;
        int x = (int)std::lround((short)LOWORD(lp) / g_scale);
        int y = (int)std::lround((short)HIWORD(lp) / g_scale);
        int ok_l = st->alert ? kPromptAlertOkL : kPromptOkL;
        int ok_r = st->alert ? kPromptAlertOkR : kPromptOkR;
        bool ho = prompt_point_in(x, y, ok_l, 98, ok_r, 128);
        bool hc = !st->alert && prompt_point_in(x, y, kPromptCancelL, 98, kPromptCancelR, 128);
        if (ho != st->hover_ok || hc != st->hover_cancel) {
            st->hover_ok = ho;
            st->hover_cancel = hc;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (st) {
            st->hover_ok = st->hover_cancel = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        if (!st)
            break;
        int x = (int)std::lround((short)LOWORD(lp) / g_scale);
        int y = (int)std::lround((short)HIWORD(lp) / g_scale);
        const int btn = prompt_button_at(st, x, y);
        if (btn == 1) {
            st->pressed_ok = true;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (btn == 2) {
            st->pressed_cancel = true;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!st)
            break;
        int x = (int)std::lround((short)LOWORD(lp) / g_scale);
        int y = (int)std::lround((short)HIWORD(lp) / g_scale);
        const int btn = prompt_button_at(st, x, y);
        bool ok_click = st->pressed_ok && btn == 1;
        bool cancel_click = st->pressed_cancel && btn == 2;
        st->pressed_ok = st->pressed_cancel = false;
        if (GetCapture() == hwnd)
            ReleaseCapture();
        if (ok_click) {
            finish_prompt(hwnd, st, true);
            return 0;
        }
        if (cancel_click) {
            finish_prompt(hwnd, st, false);
            return 0;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (st) {
            st->pressed_ok = st->pressed_cancel = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_COMMAND:
        if (!st)
            break;
        if (LOWORD(wp) == IDOK) {
            finish_prompt(hwnd, st, true);
            return 0;
        }
        if (LOWORD(wp) == IDCANCEL) {
            finish_prompt(hwnd, st, false);
            return 0;
        }
        break;
    case WM_CLOSE:
        finish_prompt(hwnd, st, false);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static bool run_prompt(HWND owner, const char* title, const char* label, const char* initial,
                       bool input, const char* ok_text, bool alert, std::string* out)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        // Windowless flow driver: same PromptState, button geometry and key
        // mapping as the real dialog, but no window is created or shown.
        PromptState st = {};
        st.label = label;
        st.initial = initial ? initial : "";
        st.ok_text = ok_text ? ok_text : "OK";
        st.cancel_text = alert ? "" : "Cancel";
        st.input = input;
        st.alert = alert;
        st.ok = false;
        if (g_test_prompt_driver)
            g_test_prompt_driver(&st);
        if (!st.ok)
            return false;
        if (out)
            *out = st.result;
        return true;
    }
#endif
    static bool registered = false;
    const std::string prompt_class = lighteq_dev_class_a("LightAPOPrompt");
    HINSTANCE inst = (HINSTANCE)GetWindowLongPtrA(owner, GWLP_HINSTANCE);
    if (!registered) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = prompt_proc;
        wc.hInstance = inst;
        wc.hIcon = g_icon_big ? g_icon_big : LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = prompt_class.c_str();
        if (!RegisterClassA(&wc))
            return false;
        registered = true;
    }

    PromptState st = {};
    st.label = label;
    st.initial = initial ? initial : "";
    st.ok_text = ok_text ? ok_text : "OK";
    st.cancel_text = alert ? "" : "Cancel";
    st.input = input;
    st.alert = alert;
    st.ok = false;
    if (input)
        st.edit_brush = CreateSolidBrush(g_theme.control);

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT rc = { 0, 0, px(420), px(150) };
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x, y;
    RECT wr;
    if (owner && IsWindowVisible(owner) && GetWindowRect(owner, &wr)) {
        x = wr.left + (wr.right - wr.left - w) / 2;
        y = wr.top + (wr.bottom - wr.top - h) / 2;
    } else {
        RECT work;
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
        x = work.left + (work.right - work.left - w) / 2;
        y = work.top + (work.bottom - work.top - h) / 2;
    }

    HWND dlg = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, prompt_class.c_str(), title,
                               style, x, y, w, h, owner, nullptr, inst, &st);
    if (!dlg) {
        if (st.edit_brush)
            DeleteObject(st.edit_brush);
        return false;
    }
    if (g_icon_big)
        SendMessageA(dlg, WM_SETICON, ICON_BIG, (LPARAM)g_icon_big);
    if (g_icon_small)
        SendMessageA(dlg, WM_SETICON, ICON_SMALL, (LPARAM)g_icon_small);
    apply_title_bar(dlg);

    ShowWindow(dlg, SW_SHOW);
    SetForegroundWindow(dlg);
    if (st.edit) {
        SetFocus(st.edit);
        SendMessageA(st.edit, EM_SETSEL, 0, -1);
    }

    bool owner_enabled = owner && IsWindowEnabled(owner);
    if (owner && owner_enabled)
        EnableWindow(owner, FALSE);

    MSG msg;
    while (IsWindow(dlg) && GetMessageA(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && (msg.hwnd == dlg || IsChild(dlg, msg.hwnd))) {
            const int cmd = prompt_key_command(&st, msg.wParam);
            if (cmd != 0) {
                SendMessageA(dlg, WM_COMMAND, MAKEWPARAM(cmd, BN_CLICKED), 0);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    if (owner && owner_enabled && IsWindow(owner))
        EnableWindow(owner, TRUE);
    if (owner && IsWindow(owner) && IsWindowVisible(owner)) {
        ShowWindow(owner, SW_SHOW);
        SetForegroundWindow(owner);
    }
    if (st.edit_brush)
        DeleteObject(st.edit_brush);
    if (!st.ok)
        return false;
    if (out)
        *out = st.result;
    return true;
}

static bool prompt_text(HWND owner, const char* title, const char* label, const char* initial,
                        std::string* out)
{
    return run_prompt(owner, title, label, initial, true, "OK", false, out);
}

static bool prompt_confirm(HWND owner, const char* title, const char* message, const char* ok_text)
{
    return run_prompt(owner, title, message, "", false, ok_text, false, nullptr);
}

static bool prompt_alert(HWND owner, const char* title, const char* message)
{
    return run_prompt(owner, title, message, "", false, "OK", true, nullptr);
}

static LightEqConfig g_base_cfg;
static bool g_base_clip = true;
static PresetMixerState g_base_mixer;

static bool same_preset_number(double a, double b)
{
    return std::fabs(a - b) < 1e-6;
}

static bool eq_matches_baseline()
{
    // Automatic anti-clip attenuation changes g_cfg.preamp_db only; the manual
    // preamp setting is what the preset stores and compares.
    if (!same_preset_number(g_manual_preamp_db, g_base_cfg.preamp_db) ||
        !same_preset_number(g_cfg.lowshelf_fc, g_base_cfg.lowshelf_fc) ||
        !same_preset_number(g_cfg.lowshelf_gain_db, g_base_cfg.lowshelf_gain_db) ||
        g_cfg.bands.size() != g_base_cfg.bands.size())
        return false;
    for (size_t i = 0; i < g_cfg.bands.size(); i++) {
        if (!same_preset_number(g_cfg.bands[i].freq, g_base_cfg.bands[i].freq) ||
            !same_preset_number(g_cfg.bands[i].gain, g_base_cfg.bands[i].gain))
            return false;
    }
    return true;
}

static bool limiter_matches_baseline()
{
    return g_cfg.limiter_enabled == g_base_cfg.limiter_enabled &&
           same_preset_number(g_cfg.limiter_ceiling_db, g_base_cfg.limiter_ceiling_db) &&
           same_preset_number(g_cfg.limiter_release_ms, g_base_cfg.limiter_release_ms) &&
           same_preset_number(g_cfg.limiter_lookahead_ms, g_base_cfg.limiter_lookahead_ms);
}

static void refresh_dirty(HWND hwnd)
{
    bool dirty = !eq_matches_baseline() || g_clip_guard != g_base_clip;
    if (!dirty && g_preset_scope >= kPresetScopeMixer && !mixer_matches_preset(g_base_mixer))
        dirty = true;
    if (!dirty && g_preset_scope >= kPresetScopeFull && !limiter_matches_baseline())
        dirty = true;
    if (dirty == g_unsaved)
        return;
    g_unsaved = dirty;
    if (hwnd)
        InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void merge_baseline_mixer(const PresetMixerState* loaded_mixer)
{
    PresetMixerState live;
    mixer_capture_preset(&live);
    if (loaded_mixer && loaded_mixer->present) {
        PresetMixerState merged = *loaded_mixer;
        if (!merged.has_master && live.has_master) {
            merged.has_master = true;
            merged.master_volume = live.master_volume;
        }
        for (const PresetMixerApp& app : live.apps) {
            bool exists = false;
            for (const PresetMixerApp& base : merged.apps) {
                if (_stricmp(base.app.c_str(), app.app.c_str()) == 0) {
                    exists = true;
                    break;
                }
            }
            if (!exists)
                merged.apps.push_back(app);
        }
        g_base_mixer = merged;
    } else {
        g_base_mixer = live;
    }
}

static void capture_dirty_baseline(const PresetMixerState* loaded_mixer)
{
    g_base_cfg = g_cfg;
    g_base_cfg.preamp_db = g_manual_preamp_db;
    g_base_clip = g_clip_guard;
    merge_baseline_mixer(loaded_mixer);
    g_unsaved = false;
}

// Startup baseline: compare the restored working state against the saved preset.
static void capture_profile_baseline(const LightEqConfig& prof)
{
    g_base_cfg = prof;
    if (!prof.limiter_present) {
        g_base_cfg.limiter_enabled = g_cfg.limiter_enabled;
        g_base_cfg.limiter_ceiling_db = g_cfg.limiter_ceiling_db;
        g_base_cfg.limiter_release_ms = g_cfg.limiter_release_ms;
        g_base_cfg.limiter_lookahead_ms = g_cfg.limiter_lookahead_ms;
    }
    g_base_clip = prof.clip_present ? prof.auto_clip : g_clip_guard;
    merge_baseline_mixer(&prof.mixer);
    g_unsaved = false;
}

static bool save_current_preset_file(const std::string& name)
{
    LightEqConfig out = g_cfg;
    out.preamp_db = g_manual_preamp_db;
    out.auto_clip = g_clip_guard;
    out.clip_present = true;
    PresetMixerState mixer;
    if (g_preset_scope >= kPresetScopeMixer)
        mixer_capture_preset(&mixer);
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return save_profile_file(name, out, g_preset_scope,
                                 g_preset_scope >= kPresetScopeMixer ? &mixer : nullptr);
#endif
    return save_profile_file(name, out, g_preset_scope,
                             g_preset_scope >= kPresetScopeMixer ? &mixer : nullptr);
}

static PresetActionResult action_save_preset(HWND hwnd)
{
    if (g_profile.empty())
        return PresetActionResult::Cancelled;
    KillTimer(hwnd, TIMER_SAVE);
    g_save_pending = false;
    if (g_unsaved)
        snapshot_profile(g_profile);
    bool ok = write_engine_config();
    if (ok && !save_current_preset_file(g_profile))
        ok = false;
    if (ok)
        capture_dirty_baseline(nullptr);
    set_status(ok ? "Preset saved" : "Could not save preset");
    InvalidateRect(hwnd, nullptr, FALSE);
    return ok ? PresetActionResult::Done : PresetActionResult::Failed;
}

static PresetActionResult action_save_named(HWND hwnd, const std::string& initial)
{
    if (g_profile.empty())
        return PresetActionResult::Cancelled;
    std::string raw;
    if (!prompt_text(hwnd, "Save preset", "Preset name:", initial.c_str(), &raw))
        return PresetActionResult::Cancelled;
    std::string name;
    const char* err = "Invalid preset name";
    if (!valid_preset_name(raw, &name, &err)) {
        set_status(err);
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    if (_stricmp(name.c_str(), g_profile.c_str()) == 0) {
        return action_save_preset(hwnd);
    }
    if (profile_exists(name)) {
        if (name == "Default") {
            set_status("Preset already exists");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
        char q[320];
        snprintf(q, sizeof(q), "Preset \"%s\" already exists. Overwrite?", name.c_str());
        if (!prompt_confirm(hwnd, "Overwrite preset", q, "Overwrite"))
            return PresetActionResult::Cancelled;
    }
    KillTimer(hwnd, TIMER_SAVE);
    g_save_pending = false;
    if (profile_exists(name))
        snapshot_profile(name);
    if (!save_current_preset_file(name)) {
        set_status("Could not save preset");
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    g_profile = name;
    capture_dirty_baseline(nullptr);
    scan_profile_dir();
    save_active_profile_name();
    write_engine_config();
    char buf[200];
    snprintf(buf, sizeof(buf), "Preset saved: %s", name.c_str());
    set_status(buf);
    InvalidateRect(hwnd, nullptr, FALSE);
    return PresetActionResult::Done;
}

static PresetActionResult action_save_prompt(HWND hwnd)
{
    return action_save_named(hwnd, g_profile);
}

static PresetActionResult action_save_as(HWND hwnd)
{
    std::string initial = (g_profile.empty() || g_profile == "Default") ? "New preset" : g_profile;
    std::string raw;
    if (!prompt_text(hwnd, "Save preset", "Preset name:", initial.c_str(), &raw))
        return PresetActionResult::Cancelled;
    std::string name;
    const char* err = "Invalid preset name";
    if (!valid_preset_name(raw, &name, &err)) {
        set_status(err);
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    if (profile_exists(name)) {
        if (name == "Default") {
            set_status("Preset already exists");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
        char q[320];
        snprintf(q, sizeof(q), "Preset \"%s\" already exists. Overwrite?", name.c_str());
        if (!prompt_confirm(hwnd, "Overwrite preset", q, "Overwrite"))
            return PresetActionResult::Cancelled;
    }
    KillTimer(hwnd, TIMER_SAVE);
    g_save_pending = false;
    if (profile_exists(name))
        snapshot_profile(name);
    if (!save_current_preset_file(name)) {
        set_status("Could not save preset");
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    g_profile = name;
    capture_dirty_baseline(nullptr);
    scan_profile_dir();
    save_active_profile_name();
    write_engine_config();
    char buf[200];
    snprintf(buf, sizeof(buf), "Preset saved: %s", name.c_str());
    set_status(buf);
    InvalidateRect(hwnd, nullptr, FALSE);
    return PresetActionResult::Done;
}

static PresetActionResult action_rename_named(HWND hwnd, const std::string& target)
{
    if (target == "Default") {
        set_status("Default preset cannot be renamed");
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    std::string raw;
    if (!prompt_text(hwnd, "Rename preset", "New preset name:", target.c_str(), &raw))
        return PresetActionResult::Cancelled;
    std::string name;
    const char* err = "Invalid preset name";
    if (!valid_preset_name(raw, &name, &err)) {
        set_status(err);
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    if (name == target)
        return PresetActionResult::Cancelled;
    if (_stricmp(name.c_str(), "Default") == 0 || profile_exists(name)) {
        set_status("Preset already exists");
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        if (!test_profile_store_has(target)) {
            set_status("Could not rename preset");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
        test_profile_store_rename(target, name);
    } else
#endif
    {
        wchar_t old_path[MAX_PATH], new_path[MAX_PATH];
        if (!profile_path_for(target, old_path) || !profile_path_for(name, new_path) ||
            !MoveFileExW(old_path, new_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            set_status("Could not rename preset");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
    }
    if (_stricmp(g_profile.c_str(), target.c_str()) == 0) {
        g_profile = name;
        save_active_profile_name();
    }
    scan_profile_dir();
    char buf[200];
    snprintf(buf, sizeof(buf), "Preset renamed: %s", name.c_str());
    set_status(buf);
    InvalidateRect(hwnd, nullptr, FALSE);
    return PresetActionResult::Done;
}

static PresetActionResult action_rename_preset(HWND hwnd)
{
    return action_rename_named(hwnd, g_profile);
}

static PresetActionResult action_delete_named(HWND hwnd, const std::string& del)
{
    if (del == "Default") {
        set_status("Default preset cannot be deleted");
        InvalidateRect(hwnd, nullptr, FALSE);
        return PresetActionResult::Failed;
    }
    char q[320];
    snprintf(q, sizeof(q), "Delete preset \"%s\"?", del.c_str());
    if (!prompt_confirm(hwnd, "Delete preset", q, "Delete"))
        return PresetActionResult::Cancelled;
    snapshot_profile(del);
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        if (!test_profile_store_has(del)) {
            set_status("Could not delete preset");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
        test_profile_store_remove(del);
    } else
#endif
    {
        wchar_t path[MAX_PATH];
        if (!profile_path_for(del, path) || !DeleteFileW(path)) {
            set_status("Could not delete preset");
            InvalidateRect(hwnd, nullptr, FALSE);
            return PresetActionResult::Failed;
        }
    }
    bool was_active = _stricmp(g_profile.c_str(), del.c_str()) == 0;
    scan_profile_dir();
    if (was_active) {
        g_profile = profile_exists("Default") ? "Default"
                   : (g_profiles.empty() ? "Default" : g_profiles[0]);
        LightEqConfig cfg;
        bool was_enabled = g_cfg.enabled;
        bool loaded = load_profile_file(g_profile, &cfg);
        if (loaded) {
            apply_loaded_preset(&g_cfg, cfg);
            g_cfg.enabled = was_enabled;
        } else {
            g_cfg = default_lighteq_config();
            g_cfg.enabled = was_enabled;
            g_manual_preamp_db = g_cfg.preamp_db;
            mixer_apply_preset(PresetMixerState());
        }
        KillTimer(hwnd, TIMER_SAVE);
        g_save_pending = false;
        save_active_profile_name();
        capture_dirty_baseline(loaded ? &cfg.mixer : nullptr);
        write_engine_config();
    }
    char buf[200];
    snprintf(buf, sizeof(buf), "Preset deleted: %s", del.c_str());
    set_status(buf);
    InvalidateRect(hwnd, nullptr, FALSE);
    return PresetActionResult::Done;
}

static PresetActionResult action_delete_preset(HWND hwnd)
{
    return action_delete_named(hwnd, g_profile);
}

static void handle_profile_cmd(HWND hwnd, int cmd)
{
    if (cmd >= PROFILE_ID_BASE && cmd < PROFILE_ID_BASE + (int)g_profiles.size()) {
        std::string name = g_profiles[cmd - PROFILE_ID_BASE];
        select_profile(hwnd, name);
    } else if (cmd == PROFILE_ID_SAVE) {
        action_save_prompt(hwnd);
    } else if (cmd == PROFILE_ID_SAVE_AS) {
        action_save_as(hwnd);
    } else if (cmd == PROFILE_ID_RENAME) {
        action_rename_preset(hwnd);
    } else if (cmd == PROFILE_ID_DELETE) {
        action_delete_preset(hwnd);
    } else if (cmd >= HISTORY_ID_BASE && cmd < HISTORY_ID_BASE + (int)g_history_files.size()) {
        apply_history_file(hwnd, g_history_files[cmd - HISTORY_ID_BASE]);
    }
}

static ULONGLONG g_popup_closed_tick = 0;

static void push_menu_separator(std::vector<ThemedMenuItem>& items)
{
    ThemedMenuItem sep;
    sep.separator = true;
    items.push_back(std::move(sep));
}

static void push_menu_item(std::vector<ThemedMenuItem>& items, UINT id, const std::wstring& label,
                           bool enabled = true, bool checked = false)
{
    ThemedMenuItem e;
    e.id = id;
    e.label = label;
    e.enabled = enabled;
    e.checked = checked;
    items.push_back(std::move(e));
}

static int show_anchored_popup_menu(HWND hwnd, const std::vector<ThemedMenuItem>& items, int l,
                                    int t, int r, int b)
{
    if (items.empty())
        return 0;
    // The click that dismisses an open menu must not immediately reopen it.
    if (g_popup_closed_tick != 0 && GetTickCount64() - g_popup_closed_tick < 250)
        return 0;
    POINT top_left = { px((float)l), px((float)t) };
    POINT bottom_left = { px((float)l), px((float)b) };
    ClientToScreen(hwnd, &top_left);
    ClientToScreen(hwnd, &bottom_left);

    int menu_h = themed_menu_height(items);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT work = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    HMONITOR monitor = MonitorFromPoint(bottom_left, MONITOR_DEFAULTTONEAREST);
    if (monitor && GetMonitorInfoW(monitor, &mi))
        work = mi.rcWork;

    int gap = px(8.0f);
    POINT pt = { bottom_left.x, bottom_left.y + gap };
    if (pt.x < work.left)
        pt.x = work.left;
    if (pt.y + menu_h > work.bottom) {
        pt.y = top_left.y - gap - menu_h;
        if (pt.y < work.top)
            pt.y = work.top;
    }
    SetForegroundWindow(hwnd);
    int cmd = (int)themed_menu_show(hwnd, items, pt, r - l);
    g_popup_closed_tick = GetTickCount64();
    PostMessageA(hwnd, WM_NULL, 0, 0);
    return cmd;
}

static void show_profile_menu(HWND hwnd)
{
    std::vector<ThemedMenuItem> menu;
    for (size_t i = 0; i < g_profiles.size(); i++) {
        push_menu_item(menu, PROFILE_ID_BASE + (int)i, utf8_to_wide(g_profiles[i]), true,
                       g_profiles[i] == g_profile);
    }
    list_history_files(g_profile);
    std::vector<ThemedMenuItem> hist_menu;
    if (g_history_files.empty()) {
        push_menu_item(hist_menu, 0, L"(no snapshots)", false);
    } else {
        std::vector<PresetHistoryEntry> entries = build_preset_history(g_profile, g_history_files);
        for (int i = 0; i < (int)entries.size(); i++) {
            push_menu_item(hist_menu, HISTORY_ID_BASE + i, utf8_to_wide(entries[i].label));
        }
    }
    ThemedMenuItem snapshots;
    snapshots.label = L"Snapshots";
    snapshots.submenu = std::move(hist_menu);
    menu.push_back(std::move(snapshots));
    push_menu_separator(menu);
    push_menu_item(menu, PROFILE_ID_SAVE, L"Save preset");
    push_menu_item(menu, PROFILE_ID_SAVE_AS, L"Save as new preset...");
    const bool ro = g_profile == "Default";
    push_menu_item(menu, PROFILE_ID_RENAME, L"Rename preset...", !ro);
    push_menu_item(menu, PROFILE_ID_DELETE, L"Delete preset", !ro);

    int cmd = show_anchored_popup_menu(hwnd, menu, kProfileL, kProfileT, profile_r(), kProfileB);
    handle_profile_cmd(hwnd, cmd);
}

static DWORD reg_get_dword(const wchar_t* name, DWORD def)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return def;
#endif
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, lighteq_reg_key(), 0, KEY_READ, &key) != ERROR_SUCCESS)
        return def;
    DWORD value = def, size = sizeof(value), type = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)&value, &size) != ERROR_SUCCESS ||
        type != REG_DWORD)
        value = def;
    RegCloseKey(key);
    return value;
}

static void reg_set_dword(const wchar_t* name, DWORD value)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)name;
        (void)value;
        return;
    }
#endif
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, lighteq_reg_key(), 0, nullptr, 0,
                        KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return;
    RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
    RegCloseKey(key);
}

static bool quick_panel_enabled()
{
    return reg_get_dword(L"TrayMiniLayout", 1) != 0;
}

static void set_quick_panel_enabled(bool enabled)
{
    reg_set_dword(L"TrayMiniLayout", enabled ? 1 : 0);
}

static std::wstring reg_get_string(const wchar_t* name)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return std::wstring();
#endif
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, lighteq_reg_key(), 0, KEY_READ, &key) != ERROR_SUCCESS)
        return std::wstring();
    DWORD type = 0, size = 0;
    std::wstring value;
    if (RegQueryValueExW(key, name, nullptr, &type, nullptr, &size) == ERROR_SUCCESS &&
        type == REG_SZ && size >= sizeof(wchar_t)) {
        value.resize(size / sizeof(wchar_t));
        if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)&value[0], &size) == ERROR_SUCCESS &&
            type == REG_SZ) {
            while (!value.empty() && value.back() == L'\0')
                value.pop_back();
        } else {
            value.clear();
        }
    }
    RegCloseKey(key);
    return value;
}

static void reg_set_string(const wchar_t* name, const std::wstring& value)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)name;
        (void)value;
        return;
    }
#endif
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, lighteq_reg_key(), 0, nullptr, 0,
                        KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return;
    RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value.c_str(),
                   (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
}

static std::string wide_to_utf8(const std::wstring& w)
{
    if (w.empty())
        return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0)
        return std::string();
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, nullptr, nullptr);
    return out;
}

static std::wstring utf8_to_wide(const std::string& s)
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

static void log_line(const char* fmt, ...)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)fmt;
        return;
    }
#endif
    wchar_t path[MAX_PATH];
    if (swprintf_s(path, MAX_PATH, L"%s\\lightapo.log", lighteq_data_dir()) <= 0)
        return;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &fad) &&
        (fad.nFileSizeHigh > 0 || fad.nFileSizeLow > 512 * 1024)) {
        wchar_t old_path[MAX_PATH];
        if (swprintf_s(old_path, MAX_PATH, L"%s\\lightapo.log.old", lighteq_data_dir()) > 0)
            MoveFileExW(path, old_path, MOVEFILE_REPLACE_EXISTING);
    }
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"ab") != 0 || !f)
        return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(f, "%04u-%02u-%02u %02u:%02u:%02u ",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

static bool is_startup_enabled()
{
    if (lighteq_dev_mode())
        return false;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_READ, &key) != ERROR_SUCCESS)
        return false;
    wchar_t buf[1024];
    DWORD size = sizeof(buf), type = 0;
    bool enabled = false;
    if (RegQueryValueExW(key, L"LightAPO", nullptr, &type, (BYTE*)buf, &size) == ERROR_SUCCESS &&
        type == REG_SZ) {
        size_t chars = size / sizeof(wchar_t);
        if (chars >= 1024)
            buf[1023] = L'\0';
        else
            buf[chars] = L'\0';
        wchar_t exe[MAX_PATH];
        if (GetModuleFileNameW(nullptr, exe, MAX_PATH) != 0) {
            std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --minimized";
            enabled = _wcsicmp(buf, cmd.c_str()) == 0;
        }
    }
    RegCloseKey(key);
    return enabled;
}

static void set_startup_enabled(HWND hwnd, bool enable)
{
    if (lighteq_dev_mode())
        return;
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                        0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        set_status("Could not update startup setting");
        return;
    }
    if (enable) {
        wchar_t exe[MAX_PATH];
        if (GetModuleFileNameW(nullptr, exe, MAX_PATH) == 0) {
            RegCloseKey(key);
            set_status("Could not update startup setting");
            return;
        }
        std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --minimized";
        LONG rc = RegSetValueExW(key, L"LightAPO", 0, REG_SZ,
                                 (const BYTE*)cmd.c_str(),
                                 (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(key);
        set_status(rc == ERROR_SUCCESS ? "Start with Windows enabled" : "Could not update startup setting");
    } else {
        LONG rc = RegDeleteValueW(key, L"LightAPO");
        RegCloseKey(key);
        set_status(rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND
                       ? "Start with Windows disabled" : "Could not update startup setting");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

#ifdef LIGHTAPO_TEST_RENDER
static bool g_fake_shortcut_desktop = false;
static bool g_fake_shortcut_start_menu = false;
#endif

static std::wstring shortcut_path(int csidl, const wchar_t* leaf)
{
    wchar_t dir[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0, dir)))
        return std::wstring();
    return std::wstring(dir) + L"\\" + leaf;
}

static std::wstring shortcut_user_path(bool desktop)
{
    return shortcut_path(desktop ? CSIDL_DESKTOPDIRECTORY : CSIDL_PROGRAMS, L"LightAPO.lnk");
}

static std::wstring shortcut_common_path(bool desktop)
{
    return shortcut_path(desktop ? CSIDL_COMMON_DESKTOPDIRECTORY : CSIDL_COMMON_PROGRAMS,
                         L"LightAPO.lnk");
}

static bool shortcut_file_exists(const std::wstring& path)
{
    return !path.empty() && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool shortcut_exists(bool desktop)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return desktop ? g_fake_shortcut_desktop : g_fake_shortcut_start_menu;
#endif
    if (lighteq_dev_mode())
        return false;
    return shortcut_file_exists(shortcut_user_path(desktop)) ||
           shortcut_file_exists(shortcut_common_path(desktop));
}

static bool create_shortcut_file(const std::wstring& lnk)
{
    if (lnk.empty())
        return false;
    wchar_t exe[MAX_PATH];
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH) == 0)
        return false;
    std::wstring dir(exe);
    size_t slash = dir.find_last_of(L'\\');
    if (slash != std::wstring::npos)
        dir.resize(slash);
    HRESULT ci = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW* link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void**>(&link));
    bool ok = false;
    if (SUCCEEDED(hr) && link) {
        link->SetPath(exe);
        link->SetWorkingDirectory(dir.c_str());
        link->SetDescription(L"LightAPO");
        link->SetIconLocation(exe, 0);
        IPersistFile* file = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file))) &&
            file) {
            ok = SUCCEEDED(file->Save(lnk.c_str(), TRUE));
            file->Release();
        }
        link->Release();
    }
    if (SUCCEEDED(ci))
        CoUninitialize();
    return ok;
}

static bool delete_shortcut_file(const std::wstring& path)
{
    if (path.empty())
        return true;
    if (DeleteFileW(path.c_str()))
        return true;
    DWORD err = GetLastError();
    return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
}

static void set_shortcut_enabled(bool desktop, bool enable)
{
    const char* name = desktop ? "Desktop shortcut" : "Start Menu shortcut";
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        if (desktop)
            g_fake_shortcut_desktop = enable;
        else
            g_fake_shortcut_start_menu = enable;
        set_status(enable ? (desktop ? "Desktop shortcut enabled" : "Start Menu shortcut enabled")
                          : (desktop ? "Desktop shortcut disabled" : "Start Menu shortcut disabled"));
        return;
    }
#endif
    if (lighteq_dev_mode()) {
        set_status("Shortcuts are disabled in DEV builds");
        return;
    }
    if (enable) {
        if (create_shortcut_file(shortcut_user_path(desktop)))
            set_status(desktop ? "Desktop shortcut enabled" : "Start Menu shortcut enabled");
        else
            set_status(desktop ? "Could not create Desktop shortcut"
                               : "Could not create Start Menu shortcut");
        return;
    }
    delete_shortcut_file(shortcut_user_path(desktop));
    const std::wstring common = shortcut_common_path(desktop);
    delete_shortcut_file(common);
    if (shortcut_file_exists(common)) {
        set_status("Run Setup as administrator to remove the all-users shortcut");
        return;
    }
    if (shortcut_file_exists(shortcut_user_path(desktop))) {
        set_status(desktop ? "Could not remove Desktop shortcut"
                           : "Could not remove Start Menu shortcut");
        return;
    }
    set_status(desktop ? "Desktop shortcut disabled" : "Start Menu shortcut disabled");
    (void)name;
}

static void save_window_position(HWND hwnd)
{
    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    if (GetWindowPlacement(hwnd, &wp)) {
        reg_set_dword(L"WindowX", (DWORD)(LONG)wp.rcNormalPosition.left);
        reg_set_dword(L"WindowY", (DWORD)(LONG)wp.rcNormalPosition.top);
        reg_set_dword(L"WindowMaximized", IsZoomed(hwnd) ? 1 : 0);
        return;
    }
    RECT rc;
    if (!GetWindowRect(hwnd, &rc))
        return;
    reg_set_dword(L"WindowX", (DWORD)(LONG)rc.left);
    reg_set_dword(L"WindowY", (DWORD)(LONG)rc.top);
}

static void load_settings()
{
    g_minimize_on_close = reg_get_dword(L"MinimizeOnClose", 1) != 0;
    g_always_on_top = reg_get_dword(L"AlwaysOnTop", 0) != 0;
    g_start_minimized = reg_get_dword(L"StartMinimized", 0) != 0;
    g_remember_pos = reg_get_dword(L"RememberWindowPosition", 0) != 0;
    DWORD rec_src = reg_get_dword(L"RecorderSource", RECORDER_SOURCE_STEREO);
    if (rec_src > RECORDER_SOURCE_BOTH)
        rec_src = RECORDER_SOURCE_STEREO;
    g_rec_source = (int)rec_src;
    recorder_set_app_target(wide_to_utf8(reg_get_string(L"RecorderAppExe")),
                            wide_to_utf8(reg_get_string(L"RecorderAppName")));
    g_rec_auto_level = reg_get_dword(L"RecorderAutoLevel", 0) != 0;
    g_rec_stereo_eq = reg_get_dword(L"RecorderStereoEq", 0) != 0;
    g_rec_output_mp4 = reg_get_dword(L"RecorderMp4", 0) != 0;
    g_clip_guard = reg_get_dword(L"AutoClip", 1) != 0;
    int mic_tenths = (int)reg_get_dword(L"RecorderMicDb", 0);
    int stereo_tenths = (int)reg_get_dword(L"RecorderStereoDb", 0);
    if (mic_tenths < -240) mic_tenths = -240;
    if (mic_tenths > 240) mic_tenths = 240;
    if (stereo_tenths < -240) stereo_tenths = -240;
    if (stereo_tenths > 240) stereo_tenths = 240;
    g_rec_mic_db = (float)mic_tenths / 10.0f;
    g_rec_stereo_db = (float)stereo_tenths / 10.0f;
    g_update_auto = reg_get_dword(L"UpdateCheckEnabled", 1) != 0;
    g_embedded_windows = reg_get_dword(L"EmbeddedWindows", 0) != 0;
    DWORD preset_scope = reg_get_dword(L"PresetScope", kPresetScopeMixer);
    g_preset_scope = preset_scope <= (DWORD)kPresetScopeFull ? (int)preset_scope
                                                              : kPresetScopeMixer;
    g_update_latest = wide_to_utf8(reg_get_string(L"UpdateLatestVersion"));
    g_update_url = wide_to_utf8(reg_get_string(L"UpdateLatestUrl"));
    g_update_checked = reg_get_dword(L"UpdateLastCheck", 0) != 0;
}

static void refresh_settings_cache()
{
    g_minimize_on_close = reg_get_dword(L"MinimizeOnClose", 1) != 0;
    g_always_on_top = reg_get_dword(L"AlwaysOnTop", 0) != 0;
    g_start_minimized = reg_get_dword(L"StartMinimized", 0) != 0;
    g_remember_pos = reg_get_dword(L"RememberWindowPosition", 0) != 0;
    g_update_auto = reg_get_dword(L"UpdateCheckEnabled", 1) != 0;
    g_embedded_windows = reg_get_dword(L"EmbeddedWindows", 0) != 0;
    DWORD preset_scope = reg_get_dword(L"PresetScope", kPresetScopeMixer);
    g_preset_scope = preset_scope <= (DWORD)kPresetScopeFull ? (int)preset_scope
                                                              : kPresetScopeMixer;
    g_realtek_popup_disabled = g_realtek_detected && rtk_popup_disabled();
}

static void load_audio_driver_info()
{
    g_realtek_detected = false;
    g_driver_name.clear();
    g_driver_version.clear();
    HKEY cls = nullptr;
    const wchar_t* cls_path =
        L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e96c-e325-11ce-bfc1-08002be10318}";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, cls_path, 0, KEY_READ, &cls) != ERROR_SUCCESS)
        return;
    for (DWORD i = 0;; i++) {
        wchar_t sub[64];
        DWORD len = 64;
        if (RegEnumKeyExW(cls, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            break;
        HKEY dev = nullptr;
        if (RegOpenKeyExW(cls, sub, 0, KEY_READ, &dev) != ERROR_SUCCESS)
            continue;
        wchar_t desc[256] = {};
        DWORD size = sizeof(desc), type = 0;
        bool match = false;
        if (RegQueryValueExW(dev, L"DriverDesc", nullptr, &type, (BYTE*)desc, &size) == ERROR_SUCCESS &&
            type == REG_SZ) {
            if (wcsstr(desc, L"Realtek") || wcsstr(desc, L"REALTEK") || wcsstr(desc, L"realtek"))
                match = true;
        }
        if (match) {
            g_realtek_detected = true;
            g_driver_name = wide_to_utf8(desc);
            wchar_t ver[128] = {};
            size = sizeof(ver);
            type = 0;
            if (RegQueryValueExW(dev, L"DriverVersion", nullptr, &type, (BYTE*)ver, &size) == ERROR_SUCCESS &&
                type == REG_SZ) {
                g_driver_version = wide_to_utf8(ver);
            }
            RegCloseKey(dev);
            break;
        }
        RegCloseKey(dev);
    }
    RegCloseKey(cls);
    if (g_realtek_detected)
        log_line("audio driver detected: %s %s", g_driver_name.c_str(), g_driver_version.c_str());
    else
        log_line("audio driver: no Realtek driver detected");
}

static bool realtek_popup_disabled()
{
    return rtk_popup_disabled();
}

static void set_realtek_popup_disabled(bool disable)
{
    if (rtk_set_popup_disabled(disable)) {
        g_realtek_popup_disabled = disable;
        set_status(disable ? "Front panel popup disabled" : "Front panel popup enabled");
    } else {
        set_status("Could not update Realtek setting");
    }
}

static bool mpo_disabled()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", 0,
                      KEY_READ, &key) != ERROR_SUCCESS)
        return false;
    DWORD value = 0, size = sizeof(value), type = 0;
    bool disabled = RegQueryValueExW(key, L"OverlayTestMode", nullptr, &type,
                                     (BYTE*)&value, &size) == ERROR_SUCCESS &&
                    type == REG_DWORD && value == 5;
    RegCloseKey(key);
    return disabled;
}

static bool run_elevated_reg(const wchar_t* args)
{
    if (lighteq_dev_mode())
        return false;
    wchar_t reg_exe[MAX_PATH];
    if (GetSystemDirectoryW(reg_exe, MAX_PATH) == 0)
        return false;
    wcscat_s(reg_exe, MAX_PATH, L"\\reg.exe");

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpVerb = L"runas";
    sei.lpFile = reg_exe;
    sei.lpParameters = args;
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei))
        return false;
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, 5000);
        CloseHandle(sei.hProcess);
    }
    return true;
}

static const wchar_t* kMpoTaskDisable = L"LightAPO-MPO-Disable";
static const wchar_t* kMpoTaskRestore = L"LightAPO-MPO-Restore";
static const wchar_t* kRepairTask = L"LightAPO-Repair";

static bool apply_mpo_registry_direct(bool disable)
{
    if (lighteq_dev_mode())
        return false;
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", 0, nullptr, 0,
                        KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr, &key,
                        nullptr) != ERROR_SUCCESS)
        return false;
    bool ok = false;
    if (disable) {
        DWORD value = 5;
        ok = RegSetValueExW(key, L"OverlayTestMode", 0, REG_DWORD, (const BYTE*)&value,
                            sizeof(value)) == ERROR_SUCCESS;
    } else {
        LONG rc = RegDeleteValueW(key, L"OverlayTestMode");
        ok = rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(key);
    if (!ok)
        return false;
    return disable ? mpo_disabled() : !mpo_disabled();
}

static std::wstring trim_ws(const std::wstring& value)
{
    size_t a = 0, b = value.size();
    while (a < b && (value[a] == L' ' || value[a] == L'\t' || value[a] == L'\r' ||
                     value[a] == L'\n'))
        a++;
    while (b > a && (value[b - 1] == L' ' || value[b - 1] == L'\t' ||
                     value[b - 1] == L'\r' || value[b - 1] == L'\n'))
        b--;
    return value.substr(a, b - a);
}

static std::wstring strip_quotes(std::wstring value)
{
    value = trim_ws(value);
    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"')
        value = value.substr(1, value.size() - 2);
    return value;
}

static std::wstring bstr_text(BSTR value)
{
    if (!value)
        return std::wstring();
    std::wstring out(value, SysStringLen(value));
    SysFreeString(value);
    return out;
}

// Runs a one-time elevated task created by Setup after validating that its
// action still points at the expected executable and fixed arguments. Anything
// else is treated as missing so the caller can fall back safely.
static bool run_validated_elevated_task(const wchar_t* task_name, const std::wstring& expected_exe,
                                        const wchar_t* expected_args)
{
    if (lighteq_dev_mode() || !task_name || expected_exe.empty() || !expected_args)
        return false;
    HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool co_init = SUCCEEDED(co_hr);
    ITaskService* service = nullptr;
    ITaskFolder* root = nullptr;
    IRegisteredTask* task = nullptr;
    ITaskDefinition* def = nullptr;
    IActionCollection* actions = nullptr;
    IAction* action = nullptr;
    IExecAction* exec = nullptr;
    bool valid = false;
    bool started = false;
    HRESULT hr = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITaskService, (void**)&service);
    if (SUCCEEDED(hr) && service) {
        VARIANT empty;
        VariantInit(&empty);
        hr = service->Connect(empty, empty, empty, empty);
        if (SUCCEEDED(hr)) {
            BSTR folder = SysAllocString(L"\\");
            hr = service->GetFolder(folder, &root);
            SysFreeString(folder);
        }
        if (SUCCEEDED(hr) && root) {
            BSTR name = SysAllocString(task_name);
            hr = root->GetTask(name, &task);
            SysFreeString(name);
        }
        if (SUCCEEDED(hr) && task) {
            hr = task->get_Definition(&def);
            if (SUCCEEDED(hr) && def) {
                hr = def->get_Actions(&actions);
                if (SUCCEEDED(hr) && actions) {
                    hr = actions->get_Item(1, &action);
                    if (SUCCEEDED(hr) && action)
                        hr = action->QueryInterface(IID_IExecAction, (void**)&exec);
                }
            }
        }
        if (SUCCEEDED(hr) && exec) {
            BSTR path = nullptr, args = nullptr;
            if (SUCCEEDED(exec->get_Path(&path)) && SUCCEEDED(exec->get_Arguments(&args))) {
                std::wstring task_exe = strip_quotes(bstr_text(path));
                std::wstring task_args = trim_ws(bstr_text(args));
                valid = _wcsicmp(task_exe.c_str(), expected_exe.c_str()) == 0 &&
                        _wcsicmp(task_args.c_str(), expected_args) == 0;
            } else {
                if (path) SysFreeString(path);
                if (args) SysFreeString(args);
            }
        }
        if (valid && task) {
            VARIANT params;
            VariantInit(&params);
            IRunningTask* running = nullptr;
            if (SUCCEEDED(task->Run(params, &running))) {
                started = true;
                if (running)
                    running->Release();
            }
        }
    }
    if (exec) exec->Release();
    if (action) action->Release();
    if (actions) actions->Release();
    if (def) def->Release();
    if (task) task->Release();
    if (root) root->Release();
    if (service) service->Release();
    if (co_init)
        CoUninitialize();
    return started;
}

// Runs the one-time elevated MPO task created by Setup. The task action must
// point at this exact installed executable and the fixed MPO argument; anything
// else is treated as missing so the caller falls back to the UAC prompt.
static bool run_mpo_task(bool disable)
{
    if (lighteq_dev_mode())
        return false;
    wchar_t module[MAX_PATH] = {};
    DWORD module_len = GetModuleFileNameW(nullptr, module, MAX_PATH);
    if (module_len == 0 || module_len >= MAX_PATH)
        return false;
    if (!run_validated_elevated_task(disable ? kMpoTaskDisable : kMpoTaskRestore, module,
                                     disable ? L"--mpo-apply disable" : L"--mpo-apply restore"))
        return false;
    for (int i = 0; i < 50; ++i) {
        if (disable ? mpo_disabled() : !mpo_disabled())
            return true;
        Sleep(100);
    }
    return false;
}

static bool run_repair_task(const std::wstring& uninstaller)
{
    return run_validated_elevated_task(kRepairTask, uninstaller, L"--quiet --relaunch");
}

static bool set_mpo_disabled(bool disable)
{
    if (lighteq_dev_mode())
        return false;
    if (run_mpo_task(disable))
        return true;
    // Fallback only when the one-time elevated task is missing/invalid.
    wchar_t args[512];
    if (disable) {
        swprintf_s(args, L"add \"HKLM\\SOFTWARE\\Microsoft\\Windows\\Dwm\" /v OverlayTestMode "
                         L"/t REG_DWORD /d 5 /f");
    } else {
        swprintf_s(args, L"delete \"HKLM\\SOFTWARE\\Microsoft\\Windows\\Dwm\" /v OverlayTestMode /f");
    }
    if (!run_elevated_reg(args))
        return false;
    return disable ? mpo_disabled() : !mpo_disabled();
}

#ifdef LIGHTAPO_TEST_RENDER
// Tests render seam: fake switch states so paint never reads registry/COM.
static bool g_fake_settings_enabled = false;
static bool g_fake_settings[16] = {};
#endif

static bool setting_is_on(int id)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_fake_settings_enabled)
        return id >= SETTINGS_ID_STARTUP && id < SETTINGS_ID_STARTUP + 16
                   ? g_fake_settings[id - SETTINGS_ID_STARTUP]
                   : false;
#endif
    switch (id) {
    case SETTINGS_ID_REALTEK_POPUP: return g_realtek_detected && g_realtek_popup_disabled;
    case SETTINGS_ID_MPO: return mpo_disabled();
    case SETTINGS_ID_STARTUP: return is_startup_enabled();
    case SETTINGS_ID_DESKTOP_SHORTCUT: return shortcut_exists(true);
    case SETTINGS_ID_STARTMENU_SHORTCUT: return shortcut_exists(false);
    case SETTINGS_ID_CLOSE_TRAY: return reg_get_dword(L"MinimizeOnClose", 1) != 0;
    case SETTINGS_ID_TOPMOST: return reg_get_dword(L"AlwaysOnTop", 0) != 0;
    case SETTINGS_ID_START_MIN: return reg_get_dword(L"StartMinimized", 0) != 0;
    case SETTINGS_ID_REMEMBER_POS: return reg_get_dword(L"RememberWindowPosition", 0) != 0;
    case SETTINGS_ID_UPDATE_AUTO: return g_update_auto;
    case SETTINGS_ID_EMBEDDED_WINDOWS: return g_embedded_windows;
    }
    return false;
}

static void toggle_setting(HWND hwnd, int id)
{
    if (id == SETTINGS_ID_REALTEK_POPUP) {
        if (!g_realtek_detected) {
            set_status("Realtek audio driver not detected");
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
        set_realtek_popup_disabled(!rtk_popup_disabled());
    } else if (id == SETTINGS_ID_MPO) {
        bool target = !mpo_disabled();
        if (set_mpo_disabled(target)) {
            // Tells the uninstaller whether this system-wide change came from LightAPO.
            reg_set_dword(L"MpoDisabledByApp", target ? 1 : 0);
            prompt_alert(hwnd, "Restart required",
                         target ? "MPO disabled.\n\nRestart Windows to apply the change."
                                : "MPO restored.\n\nRestart Windows to apply the change.");
            set_status(target ? "MPO disabled - restart required"
                              : "MPO restored - restart required");
        } else {
            set_status("Could not update MPO setting (administrator permission required)");
        }
    } else if (id == SETTINGS_ID_STARTUP) {
        set_startup_enabled(hwnd, !is_startup_enabled());
    } else if (id == SETTINGS_ID_DESKTOP_SHORTCUT) {
        set_shortcut_enabled(true, !shortcut_exists(true));
    } else if (id == SETTINGS_ID_STARTMENU_SHORTCUT) {
        set_shortcut_enabled(false, !shortcut_exists(false));
    } else if (id == SETTINGS_ID_CLOSE_TRAY) {
        g_minimize_on_close = reg_get_dword(L"MinimizeOnClose", 1) == 0;
        reg_set_dword(L"MinimizeOnClose", g_minimize_on_close ? 1 : 0);
        set_status(g_minimize_on_close ? "Close to tray enabled" : "Close will quit");
    } else if (id == SETTINGS_ID_TOPMOST) {
        g_always_on_top = reg_get_dword(L"AlwaysOnTop", 0) == 0;
        reg_set_dword(L"AlwaysOnTop", g_always_on_top ? 1 : 0);
        SetWindowPos(hwnd, g_always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        set_status(g_always_on_top ? "Always on top enabled" : "Always on top disabled");
    } else if (id == SETTINGS_ID_START_MIN) {
        g_start_minimized = reg_get_dword(L"StartMinimized", 0) == 0;
        reg_set_dword(L"StartMinimized", g_start_minimized ? 1 : 0);
        set_status(g_start_minimized ? "Start minimized enabled" : "Start minimized disabled");
    } else if (id == SETTINGS_ID_REMEMBER_POS) {
        g_remember_pos = reg_get_dword(L"RememberWindowPosition", 0) == 0;
        reg_set_dword(L"RememberWindowPosition", g_remember_pos ? 1 : 0);
        if (g_remember_pos)
            save_window_position(hwnd);
        set_status(g_remember_pos ? "Remember window position enabled"
                                  : "Remember window position disabled");
    } else if (id == SETTINGS_ID_UPDATE_AUTO) {
        g_update_auto = !g_update_auto;
        reg_set_dword(L"UpdateCheckEnabled", g_update_auto ? 1 : 0);
        set_status(g_update_auto ? "Automatic update check enabled"
                                 : "Automatic update check disabled");
        if (g_update_auto)
            maybe_auto_update_check(hwnd);
    } else if (id == SETTINGS_ID_EMBEDDED_WINDOWS) {
        g_embedded_windows = !g_embedded_windows;
        reg_set_dword(L"EmbeddedWindows", g_embedded_windows ? 1 : 0);
        set_status(g_embedded_windows ? "Windows open inside the main window"
                                      : "Windows open in separate windows");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static std::string mic_format_label(const RtkCaptureFormat& f)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%dHz %dBits", f.sample_rate, f.bits);
    return buf;
}

static bool mic_format_same(const RtkCaptureFormat& a, const RtkCaptureFormat& b)
{
    return a.sample_rate == b.sample_rate && a.bits == b.bits && a.channels == b.channels;
}

static void refresh_microphone_state()
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        // Flow harness: keep the fake microphone state, never touch COM.
        g_mic_hover = MIC_CTL_NONE;
        g_mic_pressed = MIC_CTL_NONE;
        g_mic_dragging_volume = false;
        return;
    }
#endif
    g_mic_available = rtk_audio_init() && !rtk_mic_endpoint_id().empty();
    if (!g_mic_available) {
        g_mic_boost_ok = false;
        g_mic_ns_ok = false;
        g_mic_aec_ok = false;
        g_mic_format_ok = false;
        g_mic_formats.clear();
        g_mic_hover = MIC_CTL_NONE;
        g_mic_pressed = MIC_CTL_NONE;
        g_mic_dragging_volume = false;
        return;
    }
    float scalar = 1.0f;
    bool muted = false;
    if (rtk_mic_read_volume(&scalar, &muted)) {
        g_mic_volume = scalar;
        g_mic_muted = muted;
    }
    float db = 0.0f, mn = 0.0f, mx = 0.0f, st = 0.0f;
    g_mic_boost_ok = rtk_mic_read_boost(&db, &mn, &mx, &st);
    if (g_mic_boost_ok) {
        g_mic_boost_db = db;
        g_mic_boost_min = mn;
        g_mic_boost_max = mx;
        g_mic_boost_step = st > 0.0f ? st : 1.0f;
    }
    g_mic_ns_ok = rtk_mic_read_ns(&g_mic_ns);
    g_mic_aec_ok = rtk_mic_read_aec(&g_mic_aec);
    g_mic_format_ok = rtk_mic_get_format(&g_mic_format);
    rtk_mic_list_formats(&g_mic_formats);
    if (g_mic_format_ok) {
        bool found = false;
        for (auto& f : g_mic_formats) {
            if (mic_format_same(f, g_mic_format)) {
                found = true;
                break;
            }
        }
        if (!found) {
            g_mic_formats.push_back(g_mic_format);
            std::sort(g_mic_formats.begin(), g_mic_formats.end(),
                      [](const RtkCaptureFormat& a, const RtkCaptureFormat& b) {
                          if (a.sample_rate != b.sample_rate)
                              return a.sample_rate < b.sample_rate;
                          return a.bits < b.bits;
                      });
        }
    }
}

static void refresh_connectors_state()
{
    g_conn_hover = CONN_CTL_NONE;
    g_conn_pressed = CONN_CTL_NONE;
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        // Flow harness: keep the fake connector state, never touch COM.
        return;
    }
#endif
    if (!g_realtek_detected) {
        g_conn_popup_disabled = false;
        g_realtek_popup_disabled = false;
        g_conn_rec_separate = false;
        g_conn_pins.clear();
        return;
    }
    g_conn_popup_disabled = rtk_popup_disabled();
    g_realtek_popup_disabled = g_conn_popup_disabled;
    g_conn_rec_separate = false;
    rtk_get_recording_separate(&g_conn_rec_separate);
    g_conn_pins.clear();
    rtk_get_jack_pins(&g_conn_pins);
}

static void set_mic_format_by_index(HWND hwnd, int index)
{
    if (index < 0 || index >= (int)g_mic_formats.size())
        return;
    RtkCaptureFormat target = g_mic_formats[index];
    if (rtk_mic_set_format(target)) {
        refresh_microphone_state();
        std::string msg = "Default format: " + mic_format_label(target);
        set_status(msg.c_str());
    } else {
        set_status("Could not change default format");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void show_mic_format_menu(HWND hwnd)
{
    if (!g_mic_format_ok || g_mic_formats.empty()) {
        set_status("Microphone format unavailable");
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    std::vector<ThemedMenuItem> menu;
    for (size_t i = 0; i < g_mic_formats.size(); i++) {
        std::string label = mic_format_label(g_mic_formats[i]);
        bool checked = g_mic_format_ok && mic_format_same(g_mic_formats[i], g_mic_format);
        push_menu_item(menu, FORMAT_ID_BASE + (int)i, utf8_to_wide(label), true, checked);
    }
    int cmd = show_anchored_popup_menu(hwnd, menu, kMicFmtFieldL, kMicFmtFieldT,
                                       kMicFmtFieldR, kMicFmtFieldB);
    if (cmd >= FORMAT_ID_BASE && cmd < FORMAT_ID_BASE + (int)g_mic_formats.size())
        set_mic_format_by_index(hwnd, cmd - FORMAT_ID_BASE);
}

static std::string recorder_source_name(int src)
{
    const std::string app = recorder_app_name();
    if (!app.empty()) {
        if (src == RECORDER_SOURCE_MIC || src == RECORDER_SOURCE_BOTH)
            return "Application: " + app + " + Microphone";
        return "Application: " + app;
    }
    switch (src) {
    case RECORDER_SOURCE_MIC: return "Microphone";
    case RECORDER_SOURCE_BOTH: return "Stereo mix + Microphone";
    default: return "Stereo mix";
    }
}

static void select_recorder_source(HWND hwnd, int source)
{
    g_rec_source = source;
    reg_set_dword(L"RecorderSource", (DWORD)g_rec_source);
    std::string msg = std::string("Recording source: ") + recorder_source_name(g_rec_source);
    set_status(msg.c_str());
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void select_recorder_app(HWND hwnd, const std::string& exe, const std::string& name)
{
    recorder_set_app_target(exe, name);
    if (exe.empty()) {
        reg_set_string(L"RecorderAppExe", L"");
        reg_set_string(L"RecorderAppName", L"");
    } else {
        reg_set_string(L"RecorderAppExe", utf8_to_wide(exe));
        reg_set_string(L"RecorderAppName", utf8_to_wide(name));
    }
    std::string msg = std::string("Recording source: ") + recorder_source_name(g_rec_source);
    set_status(msg.c_str());
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void toggle_recorder_auto_level(HWND hwnd)
{
    if (recorder_is_recording())
        return;
    g_rec_auto_level = !g_rec_auto_level;
    reg_set_dword(L"RecorderAutoLevel", g_rec_auto_level ? 1 : 0);
    recorder_set_auto_level(g_rec_auto_level);
    set_status(g_rec_auto_level ? "Auto-level enabled for mic + stereo mix"
                                : "Auto-level disabled - manual levels");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void show_native_notification(HWND hwnd, const char* title, const char* body)
{
    (void)hwnd;
    show_tray_notification(title, body);
}

enum UpdateStage {
    UPDATE_STAGE_IDLE = 0,
    UPDATE_STAGE_CHECKING = 1,
    UPDATE_STAGE_DOWNLOADING = 2,
    UPDATE_STAGE_VERIFYING = 3,
    UPDATE_STAGE_INSTALLING = 4
};

struct UpdateResult {
    bool manual;
    bool ok;
    std::string latest;
    std::string url;
    std::string setup_url;
    std::string sha_url;
};

struct UpdateJob {
    HWND hwnd;
    bool manual;
};

struct UpdateInstallJob {
    HWND hwnd;
    std::string version;
    std::string setup_url;
    std::string sha_url;
};

struct UpdateInstallResult {
    bool ok;
    bool canceled;
    std::string message;
};

#ifdef LIGHTAPO_TEST_RENDER
static int g_test_update_check_count = 0;
static int g_test_update_install_count = 0;
#endif

static bool update_busy()
{
    return g_update_stage != UPDATE_STAGE_IDLE;
}

static bool update_button_disabled()
{
    return update_busy() || lighteq_dev_mode();
}

static bool update_available()
{
    if (g_update_latest.empty())
        return false;
    AppVersion current{ LIGHTAPO_VERSION_MAJOR, LIGHTAPO_VERSION_MINOR, LIGHTAPO_VERSION_PATCH };
    return version_is_newer(g_update_latest.c_str(), current);
}

static bool update_has_valid_assets()
{
    return is_allowed_release_asset_url(g_update_setup_url, g_update_latest,
                                        "LightAPO-Setup.exe") &&
           is_allowed_release_asset_url(g_update_sha_url, g_update_latest,
                                        "LightAPO-Setup.exe.sha256");
}

struct HttpGetHandles {
    HINTERNET session = nullptr;
    HINTERNET connect = nullptr;
    HINTERNET request = nullptr;

    ~HttpGetHandles()
    {
        close_request();
        if (session)
            WinHttpCloseHandle(session);
    }

    void close_request()
    {
        if (request) {
            WinHttpCloseHandle(request);
            request = nullptr;
        }
        if (connect) {
            WinHttpCloseHandle(connect);
            connect = nullptr;
        }
    }
};

static bool http_crack_https(const std::wstring& url, std::wstring& host, std::wstring& path,
                             INTERNET_PORT& port)
{
    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    uc.dwHostNameLength = (DWORD)-1;
    uc.dwUrlPathLength = (DWORD)-1;
    uc.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc))
        return false;
    if (uc.nScheme != INTERNET_SCHEME_HTTPS || !uc.lpszHostName || uc.dwHostNameLength == 0)
        return false;
    host.assign(uc.lpszHostName, uc.dwHostNameLength);
    path.clear();
    if (uc.lpszUrlPath && uc.dwUrlPathLength > 0)
        path.assign(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.lpszExtraInfo && uc.dwExtraInfoLength > 0)
        path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    if (path.empty())
        path = L"/";
    port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
    return true;
}

static bool http_host_allowed(const std::wstring& host, bool api_request)
{
    if (api_request)
        return _wcsicmp(host.c_str(), L"api.github.com") == 0;
    if (_wcsicmp(host.c_str(), L"github.com") == 0)
        return true;
    static const wchar_t* suffix = L".githubusercontent.com";
    const size_t suffix_len = wcslen(suffix);
    if (host.size() > suffix_len &&
        _wcsicmp(host.c_str() + host.size() - suffix_len, suffix) == 0)
        return true;
    return false;
}

static bool http_open_get(const std::wstring& url, bool api_request, HttpGetHandles& h,
                          std::string& error)
{
    h.session = WinHttpOpen(L"LightAPO/" LIGHTAPO_VERSION_WIDE,
                            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h.session)
        h.session = WinHttpOpen(L"LightAPO/" LIGHTAPO_VERSION_WIDE,
                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h.session) {
        error = "Could not initialize HTTP.";
        return false;
    }
    WinHttpSetTimeouts(h.session, 10000, 10000, 10000, 30000);
    std::wstring current = url;
    for (int hop = 0; hop < 8; hop++) {
        std::wstring host, path;
        INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
        if (!http_crack_https(current, host, path, port)) {
            error = "Invalid update URL.";
            return false;
        }
        if (!http_host_allowed(host, api_request)) {
            error = "Blocked update host.";
            return false;
        }
        h.connect = WinHttpConnect(h.session, host.c_str(), port, 0);
        if (!h.connect) {
            error = "Could not connect to the update server.";
            return false;
        }
        h.request = WinHttpOpenRequest(h.connect, L"GET", path.c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       WINHTTP_FLAG_SECURE);
        if (!h.request) {
            error = "Could not create the HTTP request.";
            return false;
        }
        const wchar_t* headers = api_request
            ? L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n"
            : L"Accept: application/octet-stream\r\n";
        if (!WinHttpSendRequest(h.request, headers, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0,
                                0) ||
            !WinHttpReceiveResponse(h.request, nullptr)) {
            error = "Could not reach the update server.";
            return false;
        }
        DWORD status = 0, status_size = sizeof(status);
        if (!WinHttpQueryHeaders(h.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                                 WINHTTP_NO_HEADER_INDEX)) {
            error = "Could not read the HTTP status.";
            return false;
        }
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            std::vector<wchar_t> buffer(2048, L'\0');
            DWORD size = (DWORD)(buffer.size() * sizeof(wchar_t));
            if (!WinHttpQueryHeaders(h.request, WINHTTP_QUERY_LOCATION,
                                     WINHTTP_HEADER_NAME_BY_INDEX, buffer.data(), &size,
                                     WINHTTP_NO_HEADER_INDEX)) {
                error = "Update redirect had no Location header.";
                return false;
            }
            buffer.back() = L'\0';
            std::wstring location = trim_ws(buffer.data());
            if (location.rfind(L"https://", 0) != 0) {
                if (!location.empty() && location[0] == L'/') {
                    location = L"https://" + host + location;
                } else {
                    error = "Blocked update redirect.";
                    return false;
                }
            }
            h.close_request();
            current = location;
            continue;
        }
        if (status != 200) {
            error = "Update server returned HTTP " + std::to_string(status) + ".";
            return false;
        }
        return true;
    }
    error = "Too many update redirects.";
    return false;
}

static bool http_get_text(const std::wstring& url, bool api_request, std::string& body,
                          size_t max_bytes, std::string& error)
{
    body.clear();
    HttpGetHandles h;
    if (!http_open_get(url, api_request, h, error))
        return false;
    DWORD available = 0;
    while (WinHttpQueryDataAvailable(h.request, &available) && available > 0) {
        if (body.size() + available > max_bytes) {
            error = "Update server response was too large.";
            return false;
        }
        std::string chunk((size_t)available, '\0');
        DWORD read = 0;
        if (!WinHttpReadData(h.request, &chunk[0], available, &read) || read == 0)
            break;
        body.append(chunk.data(), (size_t)read);
    }
    if (body.empty()) {
        error = "Update server returned an empty response.";
        return false;
    }
    return true;
}

static bool http_download_file(const std::wstring& url, const std::wstring& path, HWND hwnd,
                               std::string& error)
{
    HttpGetHandles h;
    if (!http_open_get(url, false, h, error))
        return false;
    long long total = -1;
    DWORD length = 0, length_size = sizeof(length);
    if (WinHttpQueryHeaders(h.request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &length, &length_size,
                            WINHTTP_NO_HEADER_INDEX) &&
        length > 0)
        total = (long long)length;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = "Could not create the update download file.";
        return false;
    }
    std::vector<char> buffer(64 * 1024);
    unsigned long long received = 0;
    int last_percent = -2;
    if (hwnd)
        PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_DOWNLOADING,
                     total > 0 ? 0 : -1);
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(h.request, buffer.data(), (DWORD)buffer.size(), &got)) {
            error = "The update download was interrupted.";
            CloseHandle(file);
            SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(path.c_str());
            return false;
        }
        if (got == 0)
            break;
        DWORD offset = 0;
        while (offset < got) {
            DWORD written = 0;
            if (!WriteFile(file, buffer.data() + offset, got - offset, &written, nullptr) ||
                written == 0) {
                error = "Could not write the update download.";
                CloseHandle(file);
                SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(path.c_str());
                return false;
            }
            offset += written;
        }
        received += got;
        if (total > 0) {
            int percent = (int)((received * 100ULL) / (unsigned long long)total);
            if (percent > 100)
                percent = 100;
            if (percent != last_percent) {
                last_percent = percent;
                if (hwnd)
                    PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_DOWNLOADING, percent);
            }
        }
    }
    FlushFileBuffers(file);
    CloseHandle(file);
    if (total > 0 && last_percent != 100 && hwnd)
        PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_DOWNLOADING, 100);
    return true;
}

static bool sha256_file_hex(const std::wstring& path, std::string& hex_lower)
{
    hex_lower.clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && alg) {
        DWORD object_len = 0, hash_len = 0, cb = 0;
        if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_len, sizeof(object_len),
                              &cb, 0) >= 0 &&
            BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, (PUCHAR)&hash_len, sizeof(hash_len),
                              &cb, 0) >= 0 &&
            object_len > 0 && hash_len > 0) {
            std::vector<UCHAR> object(object_len);
            std::vector<UCHAR> digest(hash_len);
            if (BCryptCreateHash(alg, &hash, object.data(), object_len, nullptr, 0, 0) >= 0 &&
                hash) {
                std::vector<UCHAR> buffer(64 * 1024);
                bool read_ok = true;
                for (;;) {
                    DWORD read = 0;
                    if (!ReadFile(file, buffer.data(), (DWORD)buffer.size(), &read, nullptr)) {
                        read_ok = false;
                        break;
                    }
                    if (read == 0)
                        break;
                    if (BCryptHashData(hash, buffer.data(), read, 0) < 0) {
                        read_ok = false;
                        break;
                    }
                }
                if (read_ok &&
                    BCryptFinishHash(hash, digest.data(), hash_len, 0) >= 0) {
                    static const char* hex = "0123456789abcdef";
                    for (UCHAR byte : digest) {
                        hex_lower.push_back(hex[(byte >> 4) & 0xF]);
                        hex_lower.push_back(hex[byte & 0xF]);
                    }
                    ok = true;
                }
                BCryptDestroyHash(hash);
            }
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    CloseHandle(file);
    return ok;
}

static DWORD WINAPI update_check_thread(LPVOID param)
{
    UpdateJob* job = (UpdateJob*)param;
    HWND hwnd = job->hwnd;
    UpdateResult* res = new UpdateResult();
    res->manual = job->manual;
    res->ok = false;
    delete job;

    std::string body, error;
    if (http_get_text(L"https://api.github.com/repos/LightSuite/LightAPO/releases/latest", true,
                      body, 262144, error)) {
        ReleaseInfo info;
        if (parse_latest_release_info(body, &info)) {
            res->ok = true;
            res->latest = info.version;
            res->url = info.url;
            res->setup_url = info.setup_url;
            res->sha_url = info.sha256_url;
        }
    }
    if (!PostMessageA(hwnd, WM_UPDATE_RESULT, 0, (LPARAM)res))
        delete res;
    return 0;
}

static void start_update_check(HWND hwnd, bool manual)
{
    if (lighteq_dev_mode())
        return;
    if (update_busy())
        return;
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_update_check_count++;
        g_update_checked = true;
        g_update_checking = false;
        g_update_error = false;
        g_update_error = false;
        g_update_install_error.clear();
        set_status(update_available() ? "Update available" : "LightAPO is up to date");
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
#endif
    g_update_stage = UPDATE_STAGE_CHECKING;
    g_update_checking = true;
    g_update_error = false;
    g_update_install_error.clear();
    g_update_percent = -1;
    if (manual)
        set_status("Checking for updates...");
    UpdateJob* job = new UpdateJob();
    job->hwnd = hwnd;
    job->manual = manual;
    HANDLE thread = CreateThread(nullptr, 0, update_check_thread, job, 0, nullptr);
    if (!thread) {
        delete job;
        g_update_checking = false;
        g_update_stage = UPDATE_STAGE_IDLE;
        g_update_error = true;
        log_line("update check: could not start worker thread");
        if (manual)
            set_status("Could not check for updates");
        return;
    }
    CloseHandle(thread);
    if (g_view == 1)
        InvalidateRect(hwnd, nullptr, FALSE);
}

static void notify_update_once(HWND hwnd)
{
    if (!update_available())
        return;
    std::wstring latest_w = utf8_to_wide(g_update_latest);
    if (reg_get_string(L"UpdateNotifiedVersion") == latest_w)
        return;
    std::string body = "Version " + g_update_latest + " is available. Open Settings to download and install it.";
    show_native_notification(hwnd, "LightAPO update available", body.c_str());
    reg_set_string(L"UpdateNotifiedVersion", latest_w);
}

static void maybe_auto_update_check(HWND hwnd)
{
    if (lighteq_dev_mode())
        return;
    if (!g_update_auto || update_busy())
        return;
    DWORD now = (DWORD)time(nullptr);
    DWORD last = reg_get_dword(L"UpdateLastCheck", 0);
    bool recent = last != 0 && now >= last && (now - last) < 86400;
    if (recent) {
        notify_update_once(hwnd);
        return;
    }
    start_update_check(hwnd, false);
}

static std::wstring create_update_temp_dir()
{
    wchar_t temp[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, temp);
    if (n == 0 || n >= MAX_PATH)
        return std::wstring();
    for (int attempt = 0; attempt < 16; attempt++) {
        wchar_t name[100];
        swprintf_s(name, L"LightAPO-update-%lu-%llu-%d", GetCurrentProcessId(),
                   (unsigned long long)GetTickCount64(), attempt);
        std::wstring dir = std::wstring(temp) + name;
        if (CreateDirectoryW(dir.c_str(), nullptr))
            return dir;
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return std::wstring();
    }
    return std::wstring();
}

static void remove_update_temp(const std::wstring& dir, const std::wstring& file)
{
    if (!file.empty()) {
        SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(file.c_str());
    }
    if (!dir.empty())
        RemoveDirectoryW(dir.c_str());
}

static bool launch_downloaded_setup(const std::wstring& file, DWORD* exit_code,
                                    std::string& error)
{
    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpFile = file.c_str();
    sei.lpParameters = L"--quiet --relaunch --self-delete";
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei)) {
        error = "Could not start the downloaded installer.";
        return false;
    }
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        DWORD code = 1;
        if (!GetExitCodeProcess(sei.hProcess, &code))
            code = 1;
        CloseHandle(sei.hProcess);
        *exit_code = code;
    }
    return true;
}

static DWORD WINAPI update_install_thread(LPVOID param)
{
    UpdateInstallJob* job = (UpdateInstallJob*)param;
    HWND hwnd = job->hwnd;
    UpdateInstallResult* res = new UpdateInstallResult();
    res->ok = false;
    res->canceled = false;
    std::string version = job->version;
    std::string setup_url = job->setup_url;
    std::string sha_url = job->sha_url;
    delete job;

    std::wstring dir, file;
    auto fail = [&](const std::string& message) {
        res->ok = false;
        res->message = message;
        remove_update_temp(dir, file);
        if (!PostMessageA(hwnd, WM_UPDATE_INSTALL_RESULT, 0, (LPARAM)res))
            delete res;
        return 0;
    };

    if (lighteq_dev_mode())
        return fail("Updates are disabled in DEV builds.");
    if (!is_allowed_release_asset_url(setup_url, version, "LightAPO-Setup.exe") ||
        !is_allowed_release_asset_url(sha_url, version, "LightAPO-Setup.exe.sha256"))
        return fail("Invalid update URL.");
    dir = create_update_temp_dir();
    if (dir.empty())
        return fail("Could not create a temporary folder for the update.");
    file = dir + L"\\LightAPO-Setup.exe";

    if (hwnd)
        PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_DOWNLOADING, 0);
    std::string error;
    if (!http_download_file(utf8_to_wide(setup_url), file, hwnd, error))
        return fail(error.empty() ? "The update download failed." : error);

    if (hwnd)
        PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_VERIFYING, -1);
    std::string sidecar;
    if (!http_get_text(utf8_to_wide(sha_url), false, sidecar, 4096, error))
        return fail("Could not verify the update (SHA-256 sidecar missing).");
    std::string expected;
    if (!parse_sha256_sidecar(sidecar, &expected))
        return fail("Could not verify the update (invalid SHA-256 sidecar).");
    std::string actual;
    if (!sha256_file_hex(file, actual))
        return fail("Could not verify the update (hashing failed).");
    if (_stricmp(actual.c_str(), expected.c_str()) != 0)
        return fail("Update download failed verification (SHA-256 mismatch).");

    if (hwnd)
        PostMessageW(hwnd, WM_UPDATE_PROGRESS, UPDATE_STAGE_INSTALLING, -1);
    DWORD exit_code = 1;
    if (!launch_downloaded_setup(file, &exit_code, error)) {
        remove_update_temp(dir, file);
        return fail(error);
    }
    // Setup deletes itself (--self-delete); clean up if it somehow survived or the
    // application is still alive after a failed/cancelled install.
    remove_update_temp(dir, file);
    if (exit_code == 0) {
        res->ok = true;
        res->message = "Update installed. Restart LightAPO to use the new version.";
    } else if (exit_code == 2) {
        res->canceled = true;
        res->message = "Elevation was canceled.";
    } else {
        res->message = "The installer failed (exit code " + std::to_string(exit_code) + ").";
    }
    if (!PostMessageA(hwnd, WM_UPDATE_INSTALL_RESULT, 0, (LPARAM)res))
        delete res;
    return 0;
}

static void start_update_install(HWND hwnd)
{
    if (lighteq_dev_mode())
        return;
    if (update_busy())
        return;
    if (!update_available() || !update_has_valid_assets()) {
        start_update_check(hwnd, true);
        return;
    }
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_update_install_count++;
        g_update_stage = UPDATE_STAGE_INSTALLING;
        g_update_percent = -1;
        g_update_install_error.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
#endif
    g_update_stage = UPDATE_STAGE_DOWNLOADING;
    g_update_percent = 0;
    g_update_error = false;
    g_update_install_error.clear();
    g_update_pending_install = false;
    UpdateInstallJob* job = new UpdateInstallJob();
    job->hwnd = hwnd;
    job->version = g_update_latest;
    job->setup_url = g_update_setup_url;
    job->sha_url = g_update_sha_url;
    HANDLE thread = CreateThread(nullptr, 0, update_install_thread, job, 0, nullptr);
    if (!thread) {
        delete job;
        g_update_stage = UPDATE_STAGE_IDLE;
        g_update_install_error = "Could not start the update worker.";
        log_line("update install: could not start worker thread");
        if (g_view == 1)
            InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    CloseHandle(thread);
    if (g_view == 1)
        InvalidateRect(hwnd, nullptr, FALSE);
}

static void handle_update_result(HWND hwnd, UpdateResult* res)
{
    g_update_checking = false;
    g_update_stage = UPDATE_STAGE_IDLE;
    g_update_percent = -1;
    g_update_checked = true;
    if (res->ok) {
        g_update_error = false;
        g_update_install_error.clear();
        reg_set_dword(L"UpdateLastCheck", (DWORD)time(nullptr));
        g_update_latest = res->latest;
        g_update_url = res->url;
        g_update_setup_url = res->setup_url;
        g_update_sha_url = res->sha_url;
        reg_set_string(L"UpdateLatestVersion", utf8_to_wide(g_update_latest));
        reg_set_string(L"UpdateLatestUrl", utf8_to_wide(g_update_url));
        log_line("update check ok (%s): latest=%s current=" LIGHTAPO_VERSION_ANSI,
                 res->manual ? "manual" : "auto", g_update_latest.c_str());
        if (update_available()) {
            notify_update_once(hwnd);
            if (res->manual)
                set_status("Update available");
            if (g_update_pending_install && update_has_valid_assets()) {
                start_update_install(hwnd);
            }
        } else if (res->manual) {
            set_status("LightAPO is up to date");
        }
    } else {
        g_update_error = true;
        g_update_pending_install = false;
        log_line("update check failed (%s)", res->manual ? "manual" : "auto");
        if (res->manual)
            set_status("Could not check for updates");
    }
    if (g_view == 1)
        InvalidateRect(hwnd, nullptr, FALSE);
}

static void handle_update_install_result(HWND hwnd, UpdateInstallResult* res)
{
    g_update_stage = UPDATE_STAGE_IDLE;
    g_update_percent = -1;
    if (res->ok) {
        g_update_install_error.clear();
        g_update_error = false;
        g_update_checked = true;
        set_status("Update installed");
    } else {
        g_update_install_error = res->message.empty() ? "The update failed." : res->message;
        log_line("update install failed: %s", g_update_install_error.c_str());
        set_status(res->canceled ? "Update canceled" : "Update failed");
    }
    if (g_view == 1)
        InvalidateRect(hwnd, nullptr, FALSE);
}

static void open_update_url()
{
    if (g_update_url.rfind("https://github.com/LightSuite/LightAPO/releases/", 0) != 0)
        return;
    std::wstring url = utf8_to_wide(g_update_url);
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

#ifdef LIGHTAPO_TEST_RENDER
static int g_test_about_link_opens = 0;
#endif

static void open_about_link()
{
    if (lighteq_dev_mode()) {
        set_status("Links are disabled in DEV builds");
        return;
    }
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_about_link_opens++;
        return;
    }
#endif
    ShellExecuteW(nullptr, L"open", L"https://github.com/LightSuite/LightAPO", nullptr, nullptr,
                  SW_SHOWNORMAL);
}

#ifdef LIGHTAPO_TEST_RENDER
static bool g_fake_readiness_enabled = false;
static ReadinessState g_fake_readiness;
static int g_test_repair_launches = 0;
#endif

static const wchar_t* kApoClsidW = L"{71D47AA9-D7AF-41F5-AE25-1C079DF0E33A}";
static const wchar_t* kEfxValueNameW = L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},7";

static bool reg_read_sz(HKEY root, const wchar_t* subkey, const wchar_t* name,
                        std::wstring& out)
{
    out.clear();
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
        return false;
    DWORD type = 0, bytes = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, nullptr, &bytes) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && bytes >= sizeof(wchar_t)) {
        std::wstring value(bytes / sizeof(wchar_t), L'\0');
        if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)&value[0], &bytes) ==
            ERROR_SUCCESS) {
            while (!value.empty() && value.back() == L'\0')
                value.pop_back();
            out = value;
        }
    }
    RegCloseKey(key);
    return !out.empty();
}

static ReadinessState collect_readiness_state()
{
    ReadinessState s;
    std::wstring install_location, version;
    reg_read_sz(HKEY_LOCAL_MACHINE,
                L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LightAPO",
                L"InstallLocation", install_location);
    reg_read_sz(HKEY_LOCAL_MACHINE,
                L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LightAPO",
                L"DisplayVersion", version);
    s.installed_version = wide_to_utf8(version);
    while (!install_location.empty() &&
           (install_location.back() == L'\\' || install_location.back() == L'/'))
        install_location.pop_back();
    if (!install_location.empty()) {
        std::wstring exe = install_location + L"\\LightAPO.exe";
        s.installed = GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    std::wstring dll_path;
    const std::wstring clsid = kApoClsidW;
    if (reg_read_sz(HKEY_LOCAL_MACHINE,
                    (L"SOFTWARE\\Classes\\CLSID\\" + clsid + L"\\InprocServer32").c_str(),
                    nullptr, dll_path)) {
        s.apo_dll_exists = GetFileAttributesW(dll_path.c_str()) != INVALID_FILE_ATTRIBUTES;
    }
    HKEY apo_key = nullptr;
    const std::wstring apo_path =
        L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\" + clsid;
    s.apo_registered =
        RegOpenKeyExW(HKEY_LOCAL_MACHINE, apo_path.c_str(), 0, KEY_READ, &apo_key) ==
        ERROR_SUCCESS;
    if (apo_key)
        RegCloseKey(apo_key);

    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm) {
        SC_HANDLE svc = OpenServiceW(scm, L"Audiosrv", SERVICE_QUERY_STATUS);
        if (svc) {
            s.audio_service_exists = true;
            SERVICE_STATUS status = {};
            if (QueryServiceStatus(svc, &status) &&
                status.dwCurrentState == SERVICE_RUNNING)
                s.audio_service_running = true;
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
    }

    const wchar_t* render_root =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render";
    HKEY root = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, render_root, 0, KEY_READ | KEY_WOW64_64KEY, &root) ==
        ERROR_SUCCESS) {
        for (DWORD index = 0;; index++) {
            wchar_t guid[128] = {};
            DWORD len = 128;
            if (RegEnumKeyExW(root, index, guid, &len, nullptr, nullptr, nullptr, nullptr) !=
                ERROR_SUCCESS)
                break;
            std::wstring base = std::wstring(render_root) + L"\\" + guid;
            HKEY ep = nullptr;
            bool active = false;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, base.c_str(), 0,
                              KEY_READ | KEY_WOW64_64KEY, &ep) == ERROR_SUCCESS) {
                DWORD state = 0, size = sizeof(state), type = 0;
                active = RegQueryValueExW(ep, L"DeviceState", nullptr, &type, (BYTE*)&state,
                                          &size) == ERROR_SUCCESS &&
                         type == REG_DWORD && state == 1;
                RegCloseKey(ep);
            }
            if (!active)
                continue;
            s.active_render_devices++;
            std::wstring efx;
            if (reg_read_sz(HKEY_LOCAL_MACHINE, (base + L"\\FxProperties").c_str(),
                            kEfxValueNameW, efx) &&
                _wcsicmp(efx.c_str(), kApoClsidW) == 0)
                s.active_render_devices_with_apo++;
        }
        RegCloseKey(root);
    }
    return s;
}

static void refresh_readiness()
{
    g_readiness_valid = false;
}

static ReadinessState readiness_snapshot()
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_fake_readiness_enabled)
        return g_fake_readiness;
#endif
    if (!g_readiness_valid) {
        g_cached_readiness = collect_readiness_state();
        g_readiness_valid = true;
    }
    return g_cached_readiness;
}

static bool repair_installation(HWND hwnd)
{
    if (lighteq_dev_mode()) {
        set_status("Repair is disabled in DEV builds");
        return false;
    }
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_repair_launches++;
        set_status("Repair started");
        if (hwnd)
            InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
#endif
    std::wstring uninstaller;
    std::wstring install_location;
    if (reg_read_sz(HKEY_LOCAL_MACHINE,
                    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LightAPO",
                    L"InstallLocation", install_location) &&
        !install_location.empty()) {
        while (!install_location.empty() &&
               (install_location.back() == L'\\' || install_location.back() == L'/'))
            install_location.pop_back();
        uninstaller = install_location + L"\\Uninstall.exe";
    } else {
        wchar_t program_files[MAX_PATH] = {};
        DWORD n = GetEnvironmentVariableW(L"ProgramFiles", program_files, MAX_PATH);
        if (n > 0 && n < MAX_PATH)
            uninstaller = std::wstring(program_files) + L"\\LightAPO\\Uninstall.exe";
    }
    if (uninstaller.empty() ||
        GetFileAttributesW(uninstaller.c_str()) == INVALID_FILE_ATTRIBUTES) {
        set_status("Reinstall LightAPO Setup to repair");
        if (hwnd)
            InvalidateRect(hwnd, nullptr, FALSE);
        return false;
    }
    if (run_repair_task(uninstaller)) {
        log_line("repair installation started");
        set_status("Repairing installation...");
        if (hwnd)
            InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    // Fallback only when the one-time elevated repair task is missing/invalid.
    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpVerb = L"runas";
    sei.lpFile = uninstaller.c_str();
    sei.lpParameters = L"--quiet --relaunch";
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei)) {
        DWORD err = GetLastError();
        set_status(err == ERROR_CANCELLED ? "Repair canceled"
                                          : "Repair requires administrator permission");
        if (hwnd)
            InvalidateRect(hwnd, nullptr, FALSE);
        return false;
    }
    if (sei.hProcess)
        CloseHandle(sei.hProcess);
    log_line("repair installation started");
    set_status("Repairing installation...");
    if (hwnd)
        InvalidateRect(hwnd, nullptr, FALSE);
    return true;
}

static DiagnosticsSnapshot collect_diagnostics_snapshot()
{
    DiagnosticsSnapshot s;
    s.ui_scale = g_scale;
    s.dark = g_dark;
    s.eq_enabled = g_cfg.enabled;
    s.preamp_db = g_cfg.preamp_db;
    s.lowshelf_gain_db = g_cfg.lowshelf_gain_db;
    s.lowshelf_fc = g_cfg.lowshelf_fc;
    s.band_count = (int)g_cfg.bands.size();
    s.limiter_enabled = g_cfg.limiter_enabled;
    s.limiter_ceiling_db = g_cfg.limiter_ceiling_db;
    s.limiter_release_ms = g_cfg.limiter_release_ms;
    s.profile = g_profile;
    s.profile_count = (int)g_profiles.size();
    s.clip_guard = g_clip_guard;
    s.startup_enabled = is_startup_enabled();
    s.minimize_on_close = g_minimize_on_close;
    s.always_on_top = g_always_on_top;
    s.start_minimized = g_start_minimized;
    s.remember_pos = g_remember_pos;
    s.mpo_disabled = mpo_disabled();
    s.realtek_detected = g_realtek_detected;
    s.driver_name = g_driver_name;
    s.driver_version = g_driver_version;
    s.mic_available = g_mic_available;
    s.realtek_popup_disabled = g_realtek_detected ? rtk_popup_disabled() : false;
    s.connector_count = (int)g_conn_pins.size();
    s.pin_config_present = rtk_pin_config_present();
    s.mic_format_ok = g_mic_format_ok;
    s.mic_sample_rate = g_mic_format.sample_rate;
    s.mic_bits = g_mic_format.bits;
    s.mic_channels = g_mic_format.channels;
    s.mic_boost_db = g_mic_boost_db;
    s.recorder_source = recorder_source_name(g_rec_source);
    s.rec_auto_level = g_rec_auto_level;
    s.rec_mic_db = g_rec_mic_db;
    s.rec_stereo_db = g_rec_stereo_db;
    s.update_auto = g_update_auto;
    s.update_checking = g_update_checking;
    s.update_error = g_update_error;
    s.update_available = update_available();
    s.update_checked = g_update_checked;
    s.update_last_check = (unsigned long)reg_get_dword(L"UpdateLastCheck", 0);
    s.update_latest = g_update_latest;
    s.update_url = g_update_url;
    return s;
}

static void complete_recording_ui(HWND hwnd, bool copy_to_clipboard, bool notify,
                                  bool show_prompts)
{
    g_rec_stop_pending = false;
    g_rec_ui_active = false;
    // TIMER_RECORDER stops with the recording, so clear its meters here
    // instead of letting the timer decay them.
    g_rec_meter_l = g_rec_meter_r = g_rec_num_l = g_rec_num_r = 0.0f;
    set_ui_timers(hwnd, hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd));
    if (hwnd)
        SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
    const std::string err = recorder_last_error();
    if (!err.empty()) {
        log_line("recording save failed: %s", err.c_str());
        if (show_prompts)
            prompt_alert(hwnd, "Recorder", err.c_str());
        set_status("Could not save the recording");
        return;
    }
    log_line("recording saved: %s", recorder_last_file().c_str());
    std::string file = recorder_last_file();
    std::string name = file;
    size_t slash = name.find_last_of("\\/");
    if (slash != std::string::npos)
        name = name.substr(slash + 1);
    bool copied = false;
    if (copy_to_clipboard && !file.empty())
        copied = copy_file_to_clipboard(hwnd, utf8_to_wide(file));
    if (copied)
        set_status("Recording saved and copied to clipboard");
    else
        set_status("Recording saved to Music\\LightAPO Recordings");
    if (notify) {
        if (copied) {
            char body[320];
            snprintf(body, sizeof(body), "%s\nCopied to clipboard. Press Ctrl+V to paste.",
                     name.c_str());
            show_native_notification(hwnd, "Recording saved and copied", body);
        } else {
            show_native_notification(hwnd, "Recording saved", name.c_str());
        }
    }
    update_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
}

static void finish_recording_ui(HWND hwnd, bool copy_to_clipboard, bool notify,
                                bool show_prompts = true)
{
    if (g_rec_stop_pending)
        return;
    set_status("Saving recording...");
    g_rec_ui_active = false;
    if (hwnd) {
        InvalidateRect(hwnd, nullptr, FALSE);
        UpdateWindow(hwnd);
    }
    recorder_request_stop();
    if (recorder_stop_poll()) {
        complete_recording_ui(hwnd, copy_to_clipboard, notify, show_prompts);
        return;
    }
    g_rec_stop_pending = true;
    g_rec_stop_copy = copy_to_clipboard;
    g_rec_stop_notify = notify;
    g_rec_stop_prompts = show_prompts;
    if (hwnd) {
        set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
        SetTimer(hwnd, TIMER_RECORDER, 50, nullptr);
    }
}

static void toggle_recording(HWND hwnd, bool show_prompts = true)
{
    if (g_rec_stop_pending)
        return;
    if (recorder_is_recording()) {
        finish_recording_ui(hwnd, true, true, show_prompts);
    } else {
        g_rec_meter_l = 0.0f;
        g_rec_meter_r = 0.0f;
        recorder_set_manual_gains(g_rec_mic_db, g_rec_stereo_db);
        if (!recorder_start(g_rec_source, g_rec_auto_level, g_rec_stereo_eq, g_rec_output_mp4)) {
            const std::string err = recorder_last_error();
            log_line("recorder start failed: %s",
                     err.empty() ? "unknown error" : err.c_str());
            if (show_prompts)
                prompt_alert(hwnd, "Recorder",
                             err.empty() ? "Could not start recording." : err.c_str());
            set_status("Could not start recording");
        } else {
            g_rec_ui_active = true;
            set_status("Recording...");
        }
    }
    update_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
    set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
    InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void toggle_recorder_stereo_eq(HWND hwnd)
{
    if (recorder_is_recording())
        return;
    g_rec_stereo_eq = !g_rec_stereo_eq;
    reg_set_dword(L"RecorderStereoEq", g_rec_stereo_eq ? 1 : 0);
    set_status(g_rec_stereo_eq ? "Stereo mix recordings include the EQ"
                               : "Stereo mix recordings are flat");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void toggle_recorder_output(HWND hwnd)
{
    if (recorder_is_recording())
        return;
    g_rec_output_mp4 = !g_rec_output_mp4;
    reg_set_dword(L"RecorderMp4", g_rec_output_mp4 ? 1 : 0);
    set_status(g_rec_output_mp4 ? "Recording output: MP4" : "Recording output: MP3");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void open_recorder_setup(HWND hwnd)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_opened_window = "setup";
        return;
    }
#endif
    RecorderSetupHost host;
    host.icon_big = g_icon_big;
    host.icon_small = g_icon_small;
    host.theme = &g_theme;
    host.scale = &g_scale;
    host.font = &g_font;
    host.small_font = &g_small_font;
    host.small_bold_font = &g_small_bold_font;
    host.header_font = &g_header_font;
    host.button_font = &g_button_font;
    host.icon_font = &g_icon_font;
    host.fill_round = fill_round;
    host.draw_text = draw_text;
    host.draw_plain_button = draw_plain_button;
    host.style_title_bar = apply_title_bar;
    host.get_source = []() -> int { return g_rec_source; };
    host.set_source = [](int source) { select_recorder_source(g_main_hwnd, source); };
    host.get_auto_level = []() -> bool { return g_rec_auto_level; };
    host.toggle_auto_level = []() { toggle_recorder_auto_level(g_main_hwnd); };
    host.get_stereo_eq = []() -> bool { return g_rec_stereo_eq; };
    host.toggle_stereo_eq = []() { toggle_recorder_stereo_eq(g_main_hwnd); };
    host.get_output_mp4 = []() -> bool { return g_rec_output_mp4; };
    host.toggle_output_mp4 = []() { toggle_recorder_output(g_main_hwnd); };
    host.set_app = [](const std::string& exe, const std::string& name) {
        select_recorder_app(g_main_hwnd, exe, name);
    };
    host.status = []() -> const char* { return g_status; };
    host.embedded_windows = g_embedded_windows;
    open_recorder_setup_window(hwnd, host);
}

static void toggle_recording_pause(HWND hwnd)
{
    if (!recorder_is_recording())
        return;
    if (recorder_is_paused()) {
        recorder_resume();
        set_status("Recording resumed");
    } else {
        recorder_pause();
        set_status("Recording paused");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void update_rec_slider_from_x(HWND hwnd, int x, int which)
{
    int l = which == 0 ? kRecMicL : kRecStereoL;
    int r = which == 0 ? kRecMicR : kRecStereoR;
    double frac = clamp_d((double)(x - l) / (double)(r - l), 0.0, 1.0);
    double db = snap_d(-24.0 + frac * 48.0, 0.5);
    if (db < -24.0) db = -24.0;
    if (db > 24.0) db = 24.0;
    if (which == 0)
        g_rec_mic_db = (float)db;
    else
        g_rec_stereo_db = (float)db;

    bool was_auto = g_rec_auto_level;
    g_rec_auto_level = false;
    reg_set_dword(L"RecorderAutoLevel", 0);
    if (which == 0)
        reg_set_dword(L"RecorderMicDb", (DWORD)(int)std::lround(g_rec_mic_db * 10.0f));
    else
        reg_set_dword(L"RecorderStereoDb", (DWORD)(int)std::lround(g_rec_stereo_db * 10.0f));
    recorder_set_auto_level(false);
    recorder_set_manual_gains(g_rec_mic_db, g_rec_stereo_db);
    if (was_auto)
        set_status("Manual volume mode");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void adjust_mic_boost(HWND hwnd, float delta)
{
    if (!g_mic_boost_ok)
        return;
    float target = (float)clamp_d(g_mic_boost_db + delta, g_mic_boost_min, g_mic_boost_max);
    if (std::fabs(target - g_mic_boost_db) < 0.01f)
        return;
    if (rtk_mic_set_boost(target)) {
        refresh_microphone_state();
        char buf[64];
        if (g_mic_boost_db >= 0.0f)
            snprintf(buf, sizeof(buf), "Microphone boost: +%.0f dB", g_mic_boost_db);
        else
            snprintf(buf, sizeof(buf), "Microphone boost: %.0f dB", g_mic_boost_db);
        set_status(buf);
    } else {
        set_status("Could not update microphone boost");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void toggle_mic_ns(HWND hwnd)
{
    if (!g_mic_ns_ok)
        return;
    bool target = !g_mic_ns;
    if (rtk_mic_set_ns(target)) {
        refresh_microphone_state();
        set_status(target ? "Noise suppression enabled" : "Noise suppression disabled");
    } else {
        set_status("Could not update noise suppression");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void toggle_mic_aec(HWND hwnd)
{
    if (!g_mic_aec_ok)
        return;
    bool target = !g_mic_aec;
    if (rtk_mic_set_aec(target)) {
        refresh_microphone_state();
        set_status(target ? "Acoustic echo cancellation enabled"
                          : "Acoustic echo cancellation disabled");
    } else {
        set_status("Could not update acoustic echo cancellation");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void reset_mic_format(HWND hwnd)
{
    if (rtk_mic_reset_format()) {
        refresh_microphone_state();
        set_status("Default format reset");
    } else {
        set_status("Could not reset default format");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void toggle_connector_popup(HWND hwnd)
{
    if (!g_realtek_detected) {
        set_status("Realtek audio driver not detected");
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    bool target = !rtk_popup_disabled();
    if (rtk_set_popup_disabled(target)) {
        g_conn_popup_disabled = target;
        g_realtek_popup_disabled = target;
        set_status(target ? "Front panel popup disabled" : "Front panel popup enabled");
    } else {
        set_status("Could not update Realtek setting");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void set_recording_separate(HWND hwnd, bool separate)
{
    if (!g_realtek_detected) {
        set_status("Realtek audio driver not detected");
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (rtk_set_recording_separate(separate)) {
        g_conn_rec_separate = separate;
        set_status(separate ? "Input jacks separated" : "Input jacks tied up");
    } else {
        set_status("Could not update recording device mode");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void show_jack_role_menu(HWND hwnd, int pin_index)
{
    if (pin_index < 0 || pin_index >= (int)g_conn_pins.size())
        return;
    unsigned widget = g_conn_pins[pin_index].widget;
    unsigned current = g_conn_pins[pin_index].role;
    unsigned mask = g_conn_pins[pin_index].supported_mask;
    static const unsigned kRoles[] = { 0, 1, 2, 4, 5, 6, 7 };
    std::vector<ThemedMenuItem> menu;
    for (unsigned role : kRoles) {
        if ((mask & (1u << role)) == 0 && role != current)
            continue;
        push_menu_item(menu, JACK_ROLE_ID_BASE + (int)role, utf8_to_wide(rtk_role_name(role)),
                       true, role == current);
    }
    if (menu.empty())
        return;
    int l = 0, t = 0, r = 0, b = 0;
    connector_jack_rect(pin_index, &l, &t, &r, &b);
    int cmd = show_anchored_popup_menu(hwnd, menu, l, t, r, b);
    if (cmd >= JACK_ROLE_ID_BASE && cmd < JACK_ROLE_ID_BASE + 8) {
        unsigned role = (unsigned)(cmd - JACK_ROLE_ID_BASE);
        if (rtk_retask_jack(widget, role)) {
            refresh_connectors_state();
            char buf[128];
            snprintf(buf, sizeof(buf), "Connector set to %s", rtk_role_name(role));
            set_status(buf);
        } else {
            set_status("Could not retask connector");
        }
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

static void update_mic_volume_from_x(HWND hwnd, int x)
{
    if (!g_mic_available)
        return;
    float t = (float)(x - kMicVolTrackL) / (float)(kMicVolTrackR - kMicVolTrackL);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    if (std::fabs(t - g_mic_volume) < 0.002f)
        return;
    if (rtk_mic_set_volume(t)) {
        g_mic_volume = t;
        char buf[64];
        snprintf(buf, sizeof(buf), "Microphone volume: %.0f%%", t * 100.0f);
        set_status(buf);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

static void toggle_eq(HWND hwnd)
{
    g_cfg.enabled = !g_cfg.enabled;
    KillTimer(hwnd, TIMER_SAVE);
    g_save_pending = false;
    if (write_engine_config()) {
        set_status(g_cfg.enabled ? "EQ enabled" : "EQ bypassed");
    } else {
        set_status("Could not write config.txt");
    }
    update_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
    InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void toggle_clip_guard(HWND hwnd)
{
    g_clip_guard = !g_clip_guard;
    reg_set_dword(L"AutoClip", g_clip_guard ? 1 : 0);
    if (!g_clip_guard) {
        g_clip_last_tick = 0;
        g_clip_last_reduce = 0;
        // Turning anti-clip off drops its automatic attenuation, keeping the manual setting.
        if (g_cfg.preamp_db != g_manual_preamp_db) {
            g_cfg.preamp_db = g_manual_preamp_db;
            write_engine_config();
        }
    }
    // Auto clip belongs to the EQ, so every preset scope saves it.
    refresh_dirty(hwnd);
    save_working_state();
    set_status(g_clip_guard ? "Auto clip enabled" : "Auto clip disabled");
    set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
    InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void apply_auto_clip(bool enabled)
{
    if (g_clip_guard != enabled) {
        g_clip_guard = enabled;
        reg_set_dword(L"AutoClip", g_clip_guard ? 1 : 0);
        if (!g_clip_guard) {
            g_clip_last_tick = 0;
            g_clip_last_reduce = 0;
        }
        if (g_main_hwnd)
            InvalidateRect(g_main_hwnd, nullptr, FALSE);
    }
    if (g_main_hwnd)
        set_ui_timers(g_main_hwnd, IsWindowVisible(g_main_hwnd) && !IsIconic(g_main_hwnd));
}

static void unsilence(HWND hwnd)
{
    if (!g_silent)
        return;
    // Leaving --silent startup: restore the tray icon (visible=1).
    g_silent = false;
    add_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
    lightlink_publish_state();
}

static void bring_window_to_front(HWND hwnd)
{
    if (!hwnd)
        return;
    if (IsIconic(hwnd))
        ShowWindow(hwnd, SW_RESTORE);
    else
        ShowWindow(hwnd, SW_SHOW);
    DWORD fg_tid = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
    DWORD target_tid = GetWindowThreadProcessId(hwnd, nullptr);
    DWORD self_tid = GetCurrentThreadId();
    bool attach_fg = fg_tid && fg_tid != self_tid && AttachThreadInput(self_tid, fg_tid, TRUE);
    bool attach_target = target_tid && target_tid != self_tid && target_tid != fg_tid &&
                         AttachThreadInput(self_tid, target_tid, TRUE);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    const bool topmost = (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (topmost) {
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    } else {
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    SwitchToThisWindow(hwnd, TRUE);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    if (attach_target)
        AttachThreadInput(self_tid, target_tid, FALSE);
    if (attach_fg)
        AttachThreadInput(self_tid, fg_tid, FALSE);
}

static void tray_show_window(HWND hwnd)
{
    unsilence(hwnd);
    bring_window_to_front(hwnd);
}

static void tray_open_update(HWND hwnd)
{
    (void)hwnd;
    open_update_url();
}

static void tray_set_limiter_enabled(HWND hwnd, bool enabled)
{
    g_cfg.limiter_enabled = enabled;
    refresh_dirty(hwnd);
    bool ok = write_engine_config();
    set_status(ok ? (g_cfg.limiter_enabled ? "Output limiter enabled" : "Output limiter disabled")
                  : "Could not write config.txt");
    set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
    InvalidateRect(hwnd, nullptr, FALSE);
    lightlink_publish_state();
}

static void tray_set_limiter_ceiling(HWND hwnd, double ceiling)
{
    g_cfg.limiter_ceiling_db = ceiling;
    refresh_dirty(hwnd);
    bool ok = write_engine_config();
    char msg[64];
    snprintf(msg, sizeof(msg), "Limiter ceiling %.0f dB", g_cfg.limiter_ceiling_db);
    set_status(ok ? msg : "Could not write config.txt");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void tray_set_limiter_release(HWND hwnd, double release_ms)
{
    g_cfg.limiter_release_ms = release_ms;
    refresh_dirty(hwnd);
    bool ok = write_engine_config();
    char msg[64];
    if (g_cfg.limiter_release_ms <= 0.0)
        snprintf(msg, sizeof(msg), "Limiter release auto");
    else
        snprintf(msg, sizeof(msg), "Limiter release %.0f ms", g_cfg.limiter_release_ms);
    set_status(ok ? msg : "Could not write config.txt");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static RecordingsHost recordings_host()
{
    RecordingsHost host;
    host.icon_big = g_icon_big;
    host.icon_small = g_icon_small;
    host.theme = &g_theme;
    host.scale = &g_scale;
    host.font = &g_font;
    host.small_font = &g_small_font;
    host.small_bold_font = &g_small_bold_font;
    host.header_font = &g_header_font;
    host.fill_round = fill_round;
    host.draw_text = draw_text;
    host.draw_plain_button = draw_plain_button;
    host.draw_action_button = draw_action_button;
    host.style_title_bar = apply_title_bar;
    host.wide_to_utf8 = wide_to_utf8;
    host.embedded_windows = g_embedded_windows;
    return host;
}

static void tray_open_recordings(HWND hwnd)
{
    open_recordings_window(hwnd, recordings_host());
}

static void tray_open_settings(HWND hwnd)
{
    g_view = 1;
    reset_page_interaction();
    refresh_settings_cache();
    refresh_readiness();
    maybe_auto_update_check(hwnd);
    set_status("");
    InvalidateRect(hwnd, nullptr, FALSE);
    bring_window_to_front(hwnd);
}

static void tray_toggle_record(HWND hwnd)
{
    if (recorder_is_recording())
        finish_recording_ui(hwnd, true, true);
    else
        toggle_recording(hwnd);
}

static void tray_set_auto_level(HWND hwnd, bool enabled)
{
    g_rec_auto_level = enabled;
    reg_set_dword(L"RecorderAutoLevel", g_rec_auto_level ? 1 : 0);
    recorder_set_auto_level(g_rec_auto_level);
    set_status(g_rec_auto_level ? "Auto-level enabled for mic + stereo mix"
                                : "Auto-level disabled - manual levels");
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void tray_set_rec_source(HWND hwnd, int source)
{
    if (!recorder_is_recording()) {
        g_rec_source = source;
        reg_set_dword(L"RecorderSource", (DWORD)g_rec_source);
        std::string msg = std::string("Recording source: ") + recorder_source_name(g_rec_source);
        set_status(msg.c_str());
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

static void tray_quit(HWND hwnd)
{
    g_really_quit = true;
    DestroyWindow(hwnd);
}

static void tray_toggle_quick_panel(HWND hwnd)
{
    (void)hwnd;
    set_quick_panel_enabled(!quick_panel_enabled());
}

static void present_tray_menu(HWND hwnd)
{
    TrayMenuHost host = {};
    host.hwnd = hwnd;
    host.flags.update_available = update_available();
    host.flags.update_version = g_update_latest.c_str();
    host.flags.eq_enabled = g_cfg.enabled;
    host.flags.auto_clip = g_clip_guard;
    host.flags.limiter_enabled = g_cfg.limiter_enabled;
    host.flags.limiter_ceiling_db = g_cfg.limiter_ceiling_db;
    host.flags.limiter_release_ms = g_cfg.limiter_release_ms;
    host.flags.recording = recorder_is_recording();
    host.flags.paused = recorder_is_paused();
    host.flags.auto_level = g_rec_auto_level;
    host.flags.rec_source = g_rec_source;
    host.flags.show_quick_panel = quick_panel_enabled();
    host.profiles = &g_profiles;
    host.profile = &g_profile;
    host.show_window = tray_show_window;
    host.open_update = tray_open_update;
    host.toggle_eq = toggle_eq;
    host.toggle_clip_guard = toggle_clip_guard;
    host.set_limiter_enabled = tray_set_limiter_enabled;
    host.set_limiter_ceiling = tray_set_limiter_ceiling;
    host.set_limiter_release = tray_set_limiter_release;
    host.open_presets = open_presets_window;
    host.open_mixer = open_mixer;
    host.open_settings = tray_open_settings;
    host.open_recordings = tray_open_recordings;
    host.toggle_record = tray_toggle_record;
    host.toggle_pause = toggle_recording_pause;
    host.set_auto_level = tray_set_auto_level;
    host.set_rec_source = tray_set_rec_source;
    host.select_profile = select_profile;
    host.toggle_show_quick_panel = tray_toggle_quick_panel;
    host.quit = tray_quit;
    show_tray_menu(host);
}

static bool read_config_stamp(ULONGLONG& mtime, DWORD& size)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(lighteq_config_path(), GetFileExInfoStandard, &fad))
        return false;
    ULARGE_INTEGER t;
    t.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    t.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    mtime = t.QuadPart;
    size = fad.nFileSizeLow;
    return true;
}

static void remember_config_stamp()
{
    ULONGLONG mtime = 0;
    DWORD size = 0;
    if (read_config_stamp(mtime, size)) {
        g_config_mtime = mtime;
        g_config_size = size;
        g_config_stamp_valid = true;
    } else {
        g_config_stamp_valid = false;
    }
}

// Full working state (including bypassed settings, auto clip and mixer) so
// unsaved edits survive closing and reopening the app.
static bool save_working_state()
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return true;
#endif
    LightEqConfig out = g_cfg;
    out.preamp_db = g_manual_preamp_db;
    out.auto_clip = g_clip_guard;
    out.clip_present = true;
    PresetMixerState mixer;
    mixer_capture_preset(&mixer);
    CreateDirectoryW(lighteq_data_dir(), nullptr);
    const wchar_t* final_path = lighteq_working_path();
    wchar_t tmp_path[MAX_PATH];
    wcscpy_s(tmp_path, final_path);
    wcscat_s(tmp_path, L".tmp");
    if (!save_preset_config(tmp_path, out, kPresetScopeFull, mixer))
        return false;
    for (int i = 0; i < 20; i++) {
        if (MoveFileExW(tmp_path, final_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION)
            return false;
        Sleep(10);
    }
    return false;
}

static bool write_engine_config()
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode)
        return true;
#endif
    LightEqConfig out = g_cfg;
    if (!out.enabled) {
        bool limiter = out.limiter_enabled;
        double ceiling = out.limiter_ceiling_db;
        double release = out.limiter_release_ms;
        double lookahead = out.limiter_lookahead_ms;
        out = default_lighteq_config();
        out.enabled = false;
        out.limiter_enabled = limiter;
        out.limiter_ceiling_db = ceiling;
        out.limiter_release_ms = release;
        out.limiter_lookahead_ms = lookahead;
    }
    bool ok = save_atomic(out);
    if (ok)
        remember_config_stamp();
    save_working_state();
    return ok;
}

static void check_external_config_change(HWND hwnd)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        (void)hwnd;
        return;
    }
#endif
    if (g_drag_kind != DRAG_NONE || g_save_pending)
        return;
    ULONGLONG mtime = 0;
    DWORD size = 0;
    if (!read_config_stamp(mtime, size))
        return;
    if (g_config_stamp_valid && mtime == g_config_mtime && size == g_config_size)
        return;
    LightEqConfig cfg;
    if (!load_lighteq_config(lighteq_config_path(), &cfg) || cfg.bands.empty())
        return; // External write may still be in progress.
    g_cfg = cfg;
    g_manual_preamp_db = g_cfg.preamp_db;
    set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
    capture_dirty_baseline(nullptr);
    remember_config_stamp();
    save_working_state();
    log_line("config reloaded from disk");
    update_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void schedule_save(HWND hwnd)
{
    g_save_pending = true;
    SetTimer(hwnd, TIMER_SAVE, 180, nullptr);
}

static int px(float v)
{
    return (int)std::lround(v * g_scale);
}

static void invalidate_logical(HWND hwnd, int l, int t, int r, int b)
{
    RECT rc = { px((float)l), px((float)t), px((float)r), px((float)b) };
    InvalidateRect(hwnd, &rc, FALSE);
}

static void invalidate_meter(HWND hwnd)
{
    RECT r = { 0, px((float)kMeterCardY - 4), px((float)kClientW),
               px((float)(kMeterCardY + kMeterCardH + 4)) };
    InvalidateRect(hwnd, &r, FALSE);
}

static void update_from_mouse(HWND hwnd, int x, int y)
{
    // Bail out when the snapped value did not change: high-rate mice emit
    // many moves inside one snap step, and each used to full-invalidate,
    // re-arm the save timer and refresh dirty config.
    if (g_drag_kind == DRAG_PREAMP) {
        double t = clamp_d((double)(x - kTrackX) / (double)kTrackW, 0.0, 1.0);
        const double value = snap_d(kPreampMin + t * (kPreampMax - kPreampMin), kPreampStep);
        if (value == g_cfg.preamp_db)
            return;
        g_cfg.preamp_db = value;
        g_manual_preamp_db = g_cfg.preamp_db;
        char buf[96];
        snprintf(buf, sizeof(buf), "Preamp: %.2f dB", g_cfg.preamp_db);
        set_status(buf);
        InvalidateRect(hwnd, nullptr, FALSE);
        schedule_save(hwnd);
    } else if (g_drag_kind == DRAG_BASS_GAIN) {
        double t = clamp_d((double)(x - kTrackX) / (double)kTrackW, 0.0, 1.0);
        const double value =
            snap_d(kBassGainMin + t * (kBassGainMax - kBassGainMin), kBassGainStep);
        if (value == g_cfg.lowshelf_gain_db)
            return;
        g_cfg.lowshelf_gain_db = value;
        char buf[96];
        snprintf(buf, sizeof(buf), "Bass gain: %.2f dB", g_cfg.lowshelf_gain_db);
        set_status(buf);
        InvalidateRect(hwnd, nullptr, FALSE);
        schedule_save(hwnd);
    } else if (g_drag_kind == DRAG_BASS_FREQ) {
        double t = clamp_d((double)(x - kTrackX) / (double)kTrackW, 0.0, 1.0);
        const double value =
            snap_d(kBassFreqMin + t * (kBassFreqMax - kBassFreqMin), kBassFreqStep);
        if (value == g_cfg.lowshelf_fc)
            return;
        g_cfg.lowshelf_fc = value;
        char buf[96];
        snprintf(buf, sizeof(buf), "Bass freq: %.0f Hz", g_cfg.lowshelf_fc);
        set_status(buf);
        InvalidateRect(hwnd, nullptr, FALSE);
        schedule_save(hwnd);
    } else if (g_drag_kind == DRAG_BAND && g_drag_band >= 0 &&
               g_drag_band < (int)g_cfg.bands.size()) {
        double gain = band_gain_for_y(y);
        if (gain == g_cfg.bands[g_drag_band].gain)
            return;
        g_cfg.bands[g_drag_band].gain = gain;
        char buf[128];
        snprintf(buf, sizeof(buf), "%.0f Hz: %.1f dB", g_cfg.bands[g_drag_band].freq, gain);
        set_status(buf);
        InvalidateRect(hwnd, nullptr, FALSE);
        schedule_save(hwnd);
    }
    refresh_dirty(hwnd);
}

static Gdiplus::Color gp(COLORREF c, BYTE a = 255)
{
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void rounded_path(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float radius)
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

// One reused Gdiplus::Graphics per (DC, clip, scale) instead of constructing
// one per rounded rect (~170 per paint). Validated against the DC's current
// clip box so a recycled DC handle with a different clip never reuses stale
// state; transform is reset on every reuse.
static Gdiplus::Graphics* cached_graphics(HDC dc)
{
    thread_local Gdiplus::Graphics* g = nullptr;
    thread_local HDC g_dc = nullptr;
    thread_local RECT g_clip{};
    thread_local float g_scale_cached = 0.0f;
    RECT clip{};
    const int clip_kind = GetClipBox(dc, &clip);
    if (g && g_dc == dc && g_scale_cached == g_scale && clip_kind != ERROR &&
        clip.left == g_clip.left && clip.top == g_clip.top && clip.right == g_clip.right &&
        clip.bottom == g_clip.bottom) {
        g->ResetTransform();
        return g;
    }
    delete g;
    g = new Gdiplus::Graphics(dc);
    g->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g_dc = dc;
    g_clip = clip;
    g_scale_cached = g_scale;
    return g;
}

// Anti-aliased rounded rectangle in logical coordinates.
static void fill_round(HDC dc, float l, float t, float r, float b, float radius,
                       COLORREF fill, const COLORREF* border = nullptr)
{
    if (r <= l || b <= t)
        return;
    Gdiplus::Graphics& g = *cached_graphics(dc);
    g.ScaleTransform(g_scale, g_scale);

    Gdiplus::GraphicsPath path;
    rounded_path(path, l, t, r - l, b - t, radius);
    Gdiplus::SolidBrush brush(gp(fill));
    g.FillPath(&brush, &path);

    if (border) {
        Gdiplus::GraphicsPath edge;
        rounded_path(edge, l + 0.5f, t + 0.5f, r - l - 1.0f, b - t - 1.0f, radius);
        Gdiplus::Pen pen(gp(*border), 1.0f);
        g.DrawPath(&pen, &edge);
    }
}

static void fill_circle(HDC dc, float cx, float cy, float radius, COLORREF fill,
                        const COLORREF* border = nullptr)
{
    fill_round(dc, cx - radius, cy - radius, cx + radius, cy + radius, radius, fill, border);
}

static void draw_text(HDC dc, const std::string& s, int x, int y, int w, int h, UINT fmt,
                      HFONT font, COLORREF color)
{
    std::wstring ws = utf8_to_wide(s);
    RECT r = { px((float)x), px((float)y), px((float)(x + w)), px((float)(y + h)) };
    const UINT final_fmt = fmt | DT_NOPREFIX | DT_NOCLIP;
    if (ui_text_draw(dc, ws, r, final_fmt, font, color))
        return;
    HFONT old = (HFONT)SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, ws.c_str(), (int)ws.size(), &r, final_fmt);
    SelectObject(dc, old);
}

// WinUI-style slider thumb. The inner dot grows on hover and shrinks while pressed.
static void draw_thumb(HDC dc, float cx, float cy, float radius, bool hover, bool pressed)
{
    fill_circle(dc, cx, cy, radius, g_theme.thumb, &g_theme.control_border);
    float k = pressed ? 0.45f : (hover ? 0.72f : 0.58f);
    fill_circle(dc, cx, cy, radius * k, g_theme.accent);
}

static void draw_top_slider(HDC dc, const char* label, double value, double lo, double hi,
                            int center_y, const char* value_text, int kind,
                            int label_x, int label_w, int track_x, int track_w,
                            int value_x, int value_w)
{
    draw_text(dc, label, label_x, center_y - 10, label_w, 20,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);

    float cy = (float)center_y;
    fill_round(dc, (float)track_x, cy - 2, (float)(track_x + track_w), cy + 2, 2, g_theme.track);

    float hx = (float)(track_x + clamp_d((value - lo) / (hi - lo), 0.0, 1.0) * track_w);
    fill_round(dc, (float)track_x, cy - 2, hx, cy + 2, 2, g_theme.accent);

    draw_thumb(dc, hx, cy, 10.0f, g_hover_kind == kind, g_drag_kind == kind);

    draw_text(dc, value_text, value_x, center_y - 10, value_w, 20,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
}

static void draw_settings_button(HDC dc)
{
    COLORREF fill = g_settings_pressed && g_settings_hover ? g_theme.control_pressed
                    : g_settings_hover ? g_theme.control_hover : g_theme.control;
    fill_round(dc, (float)kSettingsL, (float)kSettingsT, (float)kSettingsR, (float)kSettingsB, 4,
               fill, &g_theme.control_border);
    draw_text(dc, "Settings", kSettingsL, kSettingsT, kSettingsR - kSettingsL,
              kSettingsB - kSettingsT, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
              g_button_font, g_theme.text);
}

static void draw_mixer_button(HDC dc)
{
    COLORREF fill = g_mixer_pressed && g_mixer_hover ? g_theme.control_pressed
                    : g_mixer_hover ? g_theme.control_hover : g_theme.control;
    fill_round(dc, (float)kMixerL, (float)kMixerT, (float)kMixerR, (float)kMixerB, 4,
               fill, &g_theme.control_border);
    draw_text(dc, "Mixer", kMixerL, kMixerT, kMixerR - kMixerL, kMixerB - kMixerT,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font, g_theme.text);
}

static const LightEqMeterShared* mixer_meter()
{
    return g_meter && g_meter->magic == LIGHTEQ_METER_MAGIC ? g_meter : nullptr;
}

static MixerLimiter mixer_get_limiter()
{
    MixerLimiter l;
    l.enabled = g_cfg.limiter_enabled;
    l.ceiling_db = g_cfg.limiter_ceiling_db;
    l.lookahead_ms = g_cfg.limiter_lookahead_ms;
    l.release_ms = g_cfg.limiter_release_ms;
    return l;
}

static bool mixer_set_limiter(const MixerLimiter& l)
{
    g_cfg.limiter_enabled = l.enabled;
    g_cfg.limiter_ceiling_db = l.ceiling_db;
    g_cfg.limiter_lookahead_ms = l.lookahead_ms;
    g_cfg.limiter_release_ms = l.release_ms;
    if (g_main_hwnd)
        set_ui_timers(g_main_hwnd, IsWindowVisible(g_main_hwnd) && !IsIconic(g_main_hwnd));
    refresh_dirty(g_main_hwnd);
    InvalidateRect(g_main_hwnd, nullptr, FALSE);
    return write_engine_config();
}

static void mixer_mark_unsaved()
{
    refresh_dirty(g_main_hwnd);
    if (g_main_hwnd) {
        schedule_save(g_main_hwnd);
        InvalidateRect(g_main_hwnd, nullptr, FALSE);
    }
}

static void open_mixer(HWND hwnd)
{
#ifdef LIGHTAPO_TEST_RENDER
    if (g_test_flow_mode) {
        g_test_opened_window = "mixer";
        return;
    }
#endif
    MixerHost host;
    host.owner = hwnd;
    host.icon_big = g_icon_big;
    host.icon_small = g_icon_small;
    host.meter = mixer_meter;
    host.get_limiter = mixer_get_limiter;
    host.set_limiter = mixer_set_limiter;
    host.profile = []() -> const std::string* { return &g_profile; };
    host.unsaved = []() -> bool { return g_unsaved; };
    host.open_presets = open_presets_window;
    host.save_prompt = [](HWND owner) { action_save_prompt(owner); };
    host.reload_profile = [](HWND owner) { select_profile(owner, g_profile); };
    host.mark_unsaved = mixer_mark_unsaved;
    host.style_title_bar = apply_title_bar;
    host.embedded_windows = g_embedded_windows;
    mixer_open(host, g_theme);
}

static void draw_bypass_button(HDC dc)
{
    bool enabled = g_cfg.enabled;
    COLORREF fill, border, text;
    if (enabled) {
        fill = g_bypass_pressed && g_bypass_hover ? shade_color(g_theme.accent, 0.82f)
               : g_bypass_hover ? shade_color(g_theme.accent, 1.10f) : g_theme.accent;
        border = shade_color(g_theme.accent, 0.78f);
        text = g_theme.on_accent;
    } else {
        fill = g_bypass_pressed && g_bypass_hover ? g_theme.control_pressed
               : g_bypass_hover ? g_theme.control_hover : g_theme.control;
        border = g_theme.control_border;
        text = g_theme.text;
    }
    fill_round(dc, (float)kBypassL, (float)kBypassT, (float)kBypassR, (float)kBypassB, 4,
               fill, &border);

    // Power symbol (on/off).
    float cx = (float)(kBypassL + kBypassR) * 0.5f;
    float cy = (float)(kBypassT + kBypassB) * 0.5f;
    float r = 6.5f;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.ScaleTransform(g_scale, g_scale);
    Gdiplus::Pen pen(gp(text), 2.0f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawArc(&pen, cx - r, cy - r, r * 2.0f, r * 2.0f, -55.0f, 290.0f);
    g.DrawLine(&pen, cx, cy - r - 1.5f, cx, cy - 0.5f);
}

static void draw_profile_button(HDC dc)
{
    COLORREF fill = g_profile_pressed && g_profile_hover ? g_theme.control_pressed
                    : g_profile_hover ? g_theme.control_hover : g_theme.control;
    const int pr = profile_r();
    fill_round(dc, (float)kProfileL, (float)kProfileT, (float)pr, (float)kProfileB, 4,
               fill, &g_theme.control_border);
    const int text_l = kProfileL + 10;
    const int text_w = pr - kProfileL - 34;
    if (g_unsaved) {
        // Keep the unsaved marker visible even when the name is ellipsized.
        const int suffix_w = 14;
        int name_w = text_w - suffix_w;
        if (name_w < 0)
            name_w = 0;
        draw_text(dc, g_profile, text_l, kProfileT, name_w, kProfileB - kProfileT,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
        draw_text(dc, " *", text_l + name_w, kProfileT, suffix_w, kProfileB - kProfileT,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    } else {
        draw_text(dc, g_profile, text_l, kProfileT, text_w, kProfileB - kProfileT,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
    }

    draw_chevron(dc, pr - 16, (kProfileT + kProfileB) / 2, false);
}

static COLORREF shade_color(COLORREF c, float f)
{
    int r = (int)(GetRValue(c) * f);
    int g = (int)(GetGValue(c) * f);
    int b = (int)(GetBValue(c) * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return RGB(r, g, b);
}

static void draw_action_button(HDC dc, int l, int t, int r, int b, const char* text,
                               COLORREF base, bool hover, bool pressed)
{
    COLORREF fill = pressed && hover ? shade_color(base, 0.82f)
                    : hover ? shade_color(base, 1.10f) : base;
    COLORREF border = shade_color(base, 0.78f);
    fill_round(dc, (float)l, (float)t, (float)r, (float)b, 4, fill, &border);
    COLORREF text_color = g_theme.on_accent;
    draw_text(dc, text, l, t, r - l, b - t, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
              g_button_font, text_color);
}

static void draw_save_button(HDC dc)
{
    if (!g_unsaved)
        return;
    COLORREF base = g_theme.accent;
    COLORREF fill = g_save_pressed && g_save_hover ? shade_color(base, 0.82f)
                    : g_save_hover ? shade_color(base, 1.10f) : base;
    COLORREF border = shade_color(base, 0.78f);
    fill_round(dc, (float)kSaveL, (float)kSaveT, (float)kSaveR, (float)kSaveB, 4,
               fill, &border);
    COLORREF icon = g_theme.on_accent;
    float cx = (float)(kSaveL + kSaveR) * 0.5f;
    float cy = (float)(kSaveT + kSaveB) * 0.5f;
    float x = cx - 7.0f, y = cy - 7.0f;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.ScaleTransform(g_scale, g_scale);
    Gdiplus::Pen pen(gp(icon), 1.6f);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::PointF floppy[5] = {
        Gdiplus::PointF(x, y), Gdiplus::PointF(x + 10, y),
        Gdiplus::PointF(x + 14, y + 4), Gdiplus::PointF(x + 14, y + 14),
        Gdiplus::PointF(x, y + 14)
    };
    g.DrawPolygon(&pen, floppy, 5);
    g.DrawLine(&pen, x + 4.0f, y, x + 4.0f, y + 5.0f);
    g.DrawLine(&pen, x + 9.0f, y, x + 9.0f, y + 5.0f);
    g.DrawLine(&pen, x + 4.0f, y + 5.0f, x + 9.0f, y + 5.0f);
    g.DrawLine(&pen, x + 3.5f, y + 9.0f, x + 10.5f, y + 9.0f);
}

static void draw_ignore_button(HDC dc)
{
    if (!g_unsaved)
        return;
    COLORREF fill = g_ignore_pressed && g_ignore_hover ? g_theme.control_pressed
                    : g_ignore_hover ? g_theme.control_hover : g_theme.control;
    fill_round(dc, (float)kIgnoreL, (float)kIgnoreT, (float)kIgnoreR, (float)kIgnoreB, 4,
               fill, &g_theme.control_border);
    COLORREF icon = g_theme.text;
    float cx = (float)(kIgnoreL + kIgnoreR) * 0.5f;
    float cy = (float)(kIgnoreT + kIgnoreB) * 0.5f;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.ScaleTransform(g_scale, g_scale);
    Gdiplus::Pen pen(gp(icon), 2.0f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&pen, cx - 5.5f, cy - 5.5f, cx + 5.5f, cy + 5.5f);
    g.DrawLine(&pen, cx + 5.5f, cy - 5.5f, cx - 5.5f, cy + 5.5f);
}



static void paint_prompt_button(HDC dc, int l, int t, int r, int b, const char* text,
                                bool hover, bool pressed)
{
    COLORREF fill = pressed ? g_theme.control_pressed
                    : hover ? g_theme.control_hover : g_theme.control;
    fill_round(dc, (float)l, (float)t, (float)r, (float)b, 4, fill, &g_theme.control_border);
    draw_text(dc, text, l, t, r - l, b - t, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
              g_button_font, g_theme.text);
}

static void paint_prompt(HDC dc, PromptState* st)
{
    fill_round(dc, 0, 0, 420, 150, 0, g_theme.bg);
    fill_round(dc, 10, 10, 410, 140, 8, g_theme.card, &g_theme.card_border);
    if (!st)
        return;
    if (st->input) {
        draw_text(dc, st->label, kPromptContentX, 22, kPromptContentW, 18,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
        fill_round(dc, kPromptContentX, 46, kPromptContentX + kPromptContentW, 80, 4,
                   g_theme.control, &g_theme.control_border);
    } else {
        RECT calc = { 0, 0, px((float)kPromptContentW), 0 };
        HFONT old = (HFONT)SelectObject(dc, g_font);
        DrawTextA(dc, st->label, -1, &calc, DT_CENTER | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
        SelectObject(dc, old);
        int th = (int)std::lround((calc.bottom - calc.top) / g_scale);
        if (th < 18)
            th = 18;
        int y = 22 + (70 - th) / 2;
        draw_text(dc, st->label, kPromptContentX, y, kPromptContentW, th,
                  DT_CENTER | DT_WORDBREAK, g_font, g_theme.text);
    }
    if (st->alert) {
        paint_prompt_button(dc, kPromptAlertOkL, 98, kPromptAlertOkR, 128, st->ok_text,
                            st->hover_ok, st->pressed_ok);
    } else {
        paint_prompt_button(dc, kPromptOkL, 98, kPromptOkR, 128, st->ok_text,
                            st->hover_ok, st->pressed_ok);
        paint_prompt_button(dc, kPromptCancelL, 98, kPromptCancelR, 128, st->cancel_text,
                            st->hover_cancel, st->pressed_cancel);
    }
}

static void draw_band_card(HDC dc)
{
    static const int marks[] = { 30, 15, 0, -15, -30 };
    for (int i = 0; i < 5; i++) {
        int y = (int)std::lround(band_y_for_gain((double)marks[i]));
        char buf[16];
        snprintf(buf, sizeof(buf), marks[i] > 0 ? "+%d" : "%d", marks[i]);
        draw_text(dc, buf, kCardX + 10, y - 8, 30, 16, DT_RIGHT | DT_VCENTER | DT_SINGLELINE,
                  g_small_font, g_theme.text2);
        fill_round(dc, (float)kBandLeft, (float)y, (float)kBandRight, (float)y + 1, 0,
                   marks[i] == 0 ? g_theme.control_border : g_theme.grid);
    }
    draw_text(dc, "dB", kCardX + 10, kValuesY, 30, 16, DT_RIGHT | DT_VCENTER | DT_SINGLELINE,
              g_small_font, g_theme.text2);
    draw_text(dc, "Hz", kCardX + 10, kFreqLabelY, 30, 16, DT_RIGHT | DT_VCENTER | DT_SINGLELINE,
              g_small_font, g_theme.text2);

    int count = (int)g_cfg.bands.size();
    if (count <= 0)
        return;
    float col_w = band_col_width();
    float radius = col_w / 2.0f - 4.0f;
    if (radius > 9.0f) radius = 9.0f;
    if (radius < 4.0f) radius = 4.0f;
    float y0 = band_y_for_gain(0.0);
    int active = g_drag_kind == DRAG_BAND ? g_drag_band
                 : (g_hover_kind == DRAG_BAND ? g_hover_band : -1);
    int label_w = (int)col_w + 6;

    for (int i = 0; i < count; i++) {
        float cx = band_center_x(i);
        int icx = (int)std::lround(cx);
        float cy = band_y_for_gain(clamp_d(g_cfg.bands[i].gain, kBandMin, kBandMax));
        bool is_active = i == active;

        if (is_active)
            fill_round(dc, cx - col_w / 2, (float)kValuesY - 4, cx + col_w / 2,
                       (float)kFreqLabelY + 20, 6, g_theme.column_hover);

        fill_round(dc, cx - 2, (float)kFaderTop, cx + 2, (float)kFaderBottom, 2, g_theme.track);
        fill_round(dc, cx - 2, cy < y0 ? cy : y0, cx + 2, cy < y0 ? y0 : cy, 2, g_theme.accent);
        draw_thumb(dc, cx, cy, radius, is_active, is_active && g_drag_kind == DRAG_BAND);

        std::string g = gain_label(g_cfg.bands[i].gain);
        if (g_cfg.bands[i].gain >= 0.05)
            g = "+" + g;
        draw_text(dc, g, icx - label_w / 2, kValuesY, label_w, 16,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  is_active ? g_theme.accent : g_theme.text);
        draw_text(dc, freq_label(g_cfg.bands[i].freq), icx - label_w / 2, kFreqLabelY, label_w, 16,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  is_active ? g_theme.accent : g_theme.text2);
    }
}

static const char* const kMeterTicks[5] = { "-60", "-45", "-30", "-15", "0 dBFS" };

// Map peak amplitude to a -60..0 dBFS bar so the bar reflects perceived level.
static float meter_bar_fraction(float peak)
{
    if (peak <= 1e-5f)
        return 0.0f;
    float db = 20.0f * std::log10(peak);
    if (db <= -60.0f)
        return 0.0f;
    if (db >= 0.0f)
        return 1.0f;
    return (db + 60.0f) / 60.0f;
}

static void draw_meter(HDC dc)
{
    draw_mixer_button(dc);
    if (g_cfg.limiter_enabled) {
        char gr_buf[40];
        snprintf(gr_buf, sizeof(gr_buf), "GR %.1f dB", g_limiter_gr_db);
        draw_text(dc, gr_buf, kMixerL, kMeterCardY + 60, kMixerR - kMixerL, 18,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    }

    float peaks[2] = { g_disp_l, g_disp_r };
    float num_peaks[2] = { g_num_l, g_num_r };
    float max_peaks[2] = { 0.0f, 0.0f };
    bool clip = false;
    if (g_meter) {
        LONG ct = InterlockedCompareExchange(&g_meter->clip_tick, 0, 0);
        if (ct != 0) {
            LONG diff = (LONG)(GetTickCount() - (DWORD)ct);
            if (diff >= 0 && diff < 1500)
                clip = true;
        }
        max_peaks[0] = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->max_l_bits, 0, 0));
        max_peaks[1] = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->max_r_bits, 0, 0));
    }

    const int live_x = kMeterBarL + kMeterBarW + 16;
    const int max_x = live_x + 80;
    draw_text(dc, "Live", live_x, kMeterCardY + 3, 76, 14,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, "Max", max_x, kMeterCardY + 3, 76, 14,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

    for (int r = 0; r < 2; r++) {
        int by = r == 0 ? kMeterBarY1 : kMeterBarY2;
        draw_text(dc, r == 0 ? "L" : "R", kMeterBarL - 28, by - 6, 18, 18,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

        fill_round(dc, (float)kMeterBarL, (float)by, (float)(kMeterBarL + kMeterBarW),
                   (float)(by + kMeterBarH), 3, g_theme.track);

        float peak = peaks[r];
        float frac = meter_bar_fraction(peak);
        float w = frac * kMeterBarW;
        if (w > 4) {
            float db = peak > 1e-6f ? 20.0f * std::log10(peak) : -200.0f;
            COLORREF color = peak >= 1.0f ? g_theme.red
                             : (db > -3.0f ? g_theme.yellow : g_theme.green);
            fill_round(dc, (float)kMeterBarL, (float)by, kMeterBarL + w,
                       (float)(by + kMeterBarH), 3, color);
        }

        char live_buf[64];
        float live_peak = num_peaks[r];
        if (live_peak <= 1e-5f)
            snprintf(live_buf, sizeof(live_buf), "-inf dBFS");
        else {
            float db = 20.0f * std::log10(live_peak);
            snprintf(live_buf, sizeof(live_buf), db >= 0.0f ? "+%.1f dBFS" : "%.1f dBFS", db);
        }
        draw_text(dc, live_buf, live_x, by - 6, 76, 18,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  live_peak >= 1.0f ? g_theme.red : g_theme.text);

        char max_buf[64];
        float max_peak = max_peaks[r];
        if (max_peak <= 1e-5f)
            snprintf(max_buf, sizeof(max_buf), "-inf dBFS");
        else {
            float db = 20.0f * std::log10(max_peak);
            snprintf(max_buf, sizeof(max_buf), db >= 0.0f ? "+%.1f dBFS" : "%.1f dBFS", db);
        }
        draw_text(dc, max_buf, max_x, by - 6, 76, 18,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  max_peak >= 1.0f ? g_theme.red : g_theme.accent);
    }

    // Bar scale is -60..0 dBFS with evenly spaced 15 dB ticks.
    for (int i = 0; i < 5; i++) {
        int cx = kMeterBarL + (kMeterBarW * i) / 4;
        draw_text(dc, kMeterTicks[i], cx - 30, 568, 60, 16,
                  DT_CENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    }

    COLORREF clip_fill, clip_border, clip_text;
    if (clip) {
        clip_fill = g_theme.red;
        clip_border = shade_color(g_theme.red, 0.78f);
        clip_text = g_dark ? RGB(0, 0, 0) : RGB(255, 255, 255);
    } else if (g_clip_guard) {
        clip_fill = g_clip_pressed ? shade_color(g_theme.accent, 0.82f)
                    : g_clip_hover ? shade_color(g_theme.accent, 1.10f) : g_theme.accent;
        clip_border = shade_color(g_theme.accent, 0.78f);
        clip_text = g_theme.on_accent;
    } else {
        clip_fill = g_clip_pressed ? g_theme.control_pressed
                    : g_clip_hover ? g_theme.control_hover : g_theme.control;
        clip_border = g_theme.control_border;
        clip_text = g_theme.text2;
    }
    fill_round(dc, 880, 536, 928, 564, 4, clip_fill, &clip_border);
    draw_text(dc, "CLIP", 880, 536, 48, 28, DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_small_font,
              clip_text);
}

static void draw_card(HDC dc, int y, int h)
{
    fill_round(dc, (float)kCardX, (float)y, (float)(kCardX + kCardW), (float)(y + h), 8,
               g_theme.card, &g_theme.card_border);
}

static void draw_card_rect(HDC dc, int x, int y, int w, int h)
{
    fill_round(dc, (float)x, (float)y, (float)(x + w), (float)(y + h), 8,
               g_theme.card, &g_theme.card_border);
}

static const int kSettingIds[kSetRowCount] = {
    SETTINGS_ID_REALTEK_POPUP,
    SETTINGS_ID_MPO,
    SETTINGS_ID_STARTUP,
    SETTINGS_ID_CLOSE_TRAY,
    SETTINGS_ID_TOPMOST,
    SETTINGS_ID_START_MIN,
    SETTINGS_ID_REMEMBER_POS,
    SETTINGS_ID_UPDATE_AUTO,
    SETTINGS_ID_EMBEDDED_WINDOWS
};

static const char* kSettingLabels[kSetRowCount] = {
    "Disable front panel popup dialog",
    "Disable MPO (Multi-Plane Overlay)",
    "Start with Windows (minimized)",
    "Minimize to tray on close",
    "Always on top",
    "Start minimized to tray",
    "Remember window position",
    "Check for updates automatically",
    "Open windows inside the main window"
};

static const char* kSettingDescs[kSetRowCount] = {
    "Keep front and rear outputs active without the jack popup.",
    "Sets OverlayTestMode = 5. Restart Windows to apply.",
    "Start LightAPO in the system tray when you sign in.",
    "Keep LightAPO running in the tray when you close the window.",
    "Keep the LightAPO window above other windows.",
    "Open LightAPO hidden in the tray on every launch.",
    "Restore the last window position when LightAPO opens.",
    "Check GitHub Releases once a day for updates.",
    "Show Presets, Mixer and Recordings inside the main window."
};

static void draw_switch(HDC dc, int x, int y, bool on, bool disabled)
{
    COLORREF track = disabled ? g_theme.track : (on ? g_theme.accent : g_theme.track);
    COLORREF border = disabled ? g_theme.control_border
                               : (on ? g_theme.accent : g_theme.control_border);
    fill_round(dc, (float)x, (float)y, (float)(x + 40), (float)(y + 20), 10, track, &border);
    float cx = (on && !disabled) ? (float)(x + 30) : (float)(x + 10);
    float cy = (float)(y + 10);
    fill_round(dc, cx - 6, cy - 6, cx + 6, cy + 6, 6, RGB(255, 255, 255), nullptr);
}

static void draw_plain_button(HDC dc, int l, int t, int r, int b, const char* text,
                              bool hover, bool pressed, bool disabled)
{
    COLORREF fill = disabled ? g_theme.control
                    : (pressed && hover ? g_theme.control_pressed
                       : hover ? g_theme.control_hover : g_theme.control);
    fill_round(dc, (float)l, (float)t, (float)r, (float)b, 4, fill, &g_theme.control_border);
    draw_text(dc, text, l, t, r - l, b - t, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
              g_button_font, disabled ? g_theme.text2 : g_theme.text);
}

static void draw_chevron(HDC dc, int cx, int cy, bool up)
{
    // Segoe Fluent Icons / MDL2 Assets chevron, antialiased by DirectWrite.
    const char* glyph = up ? "\xEE\x9C\x8E" : "\xEE\x9C\x8D";
    draw_text(dc, glyph, cx - 8, cy - 8, 16, 16,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_icon_font, g_theme.text2);
}

static void paint_page_header(HDC dc, const char* title, const char* subtitle = nullptr)
{
    // Same header geometry as Presets/Recordings: card 6..70, title 8..42,
    // subtitle 42..58, Back button centered at 23..53.
    draw_card_rect(dc, kCardX, kHeaderCardY, kCardW, 64);
    draw_text(dc, title, kCardX + 16, 8, kBackL - (kCardX + 16) - 8, 34,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_header_font, g_theme.text);
    const char* second_line = (g_status && g_status[0]) ? g_status
                                  : (subtitle ? subtitle : "");
    draw_text(dc, second_line, kCardX + 16, 42, kBackL - (kCardX + 16) - 8, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

    COLORREF back_fill = g_back_pressed && g_back_hover ? g_theme.control_pressed
                         : g_back_hover ? g_theme.control_hover : g_theme.control;
    fill_round(dc, (float)kBackL, (float)kBackT, (float)kBackR, (float)kBackB, 4,
               back_fill, &g_theme.control_border);
    draw_text(dc, "Back", kBackL, kBackT, kBackR - kBackL, kBackB - kBackT,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font, g_theme.text);
}

static void paint_settings(HDC dc)
{
    paint_page_header(dc, "Settings", "App preferences, updates and diagnostics.");

    // System readiness card with Realtek shortcuts and a one-click repair path.
    ReadinessState ready = readiness_snapshot();
    bool ready_ok = readiness_all_ok(ready);
    draw_card_rect(dc, kCardX, kReadyCardY, kCardW, kReadyCardH);
    draw_text(dc, "System readiness", 44, kReadyCardY + 8, 300, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, readiness_summary_line(ready), 44, kReadyCardY + 26, 532, 22,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
              ready_ok ? g_theme.green : g_theme.red);
    draw_text(dc, readiness_detail_line(ready), 44, kReadyCardY + 52, 532, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_small_font,
              g_theme.text2);
    std::string driver_line = g_realtek_detected
        ? ("Realtek: " + g_driver_name + " " + g_driver_version)
        : std::string("Realtek audio driver not detected");
    draw_text(dc, driver_line, 44, kReadyCardY + 72, 532, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_small_font,
              g_theme.text2);
    draw_plain_button(dc, kMicNavL, kMicNavT, kMicNavR, kMicNavB, "Microphone",
                      g_mic_nav_hover, g_mic_nav_pressed, false);
    draw_plain_button(dc, kConnNavL, kConnNavT, kConnNavR, kConnNavB, "Connectors",
                      g_conn_nav_hover, g_conn_nav_pressed, false);
    draw_plain_button(dc, kRepairBtnL, kRepairBtnT, kRepairBtnR, kRepairBtnB, "Repair",
                      g_repair_btn_hover, g_repair_btn_pressed, lighteq_dev_mode());

    for (int group_index = 0; group_index < kSettingGroupCount; ++group_index) {
        const SettingGroupLayout& group = kSettingGroups[group_index];
        const int group_h = kSetRowsOffset + group.row_count * kSetRowH + 16;
        draw_card_rect(dc, group.x, group.y, group.width, group_h);
        draw_text(dc, group.title, group.x + 16, group.y + 12, group.width - 32, 16,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

        for (int group_row = 0; group_row < group.row_count; ++group_row) {
            const int setting_index = group.row_indices[group_row];
            const int ry = group.y + kSetRowsOffset + group_row * kSetRowH;
            const int id = kSettingIds[setting_index];
            const int text_x = group.x + 16;
            const int switch_x = group.x + group.width - 56;
            const int text_w = switch_x - text_x - 12;
            const bool on = setting_is_on(id);
            const bool disabled = (id == SETTINGS_ID_REALTEK_POPUP && !g_realtek_detected);
            if (g_hover_setting == setting_index || g_pressed_setting == setting_index) {
                fill_round(dc, (float)(group.x + 8), (float)ry,
                           (float)(group.x + group.width - 8), (float)(ry + kSetRowH),
                           2, g_theme.control_hover);
            }
            COLORREF label_color = disabled ? g_theme.text2 : g_theme.text;
            const char* desc = kSettingDescs[setting_index];
            if (disabled)
                desc = "Realtek audio driver not detected.";
            draw_text(dc, kSettingLabels[setting_index], text_x, ry + 2, text_w, 20,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, label_color);
            draw_text(dc, desc, text_x, ry + 24, text_w, 16,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                      g_small_font, g_theme.text2);

            draw_switch(dc, switch_x, ry + 16, on, disabled);

            if (group_row < group.row_count - 1) {
                fill_round(dc, (float)text_x, (float)(ry + kSetRowH - 1),
                           (float)(group.x + group.width - 16), (float)(ry + kSetRowH),
                           0, g_theme.card_border);
            }
        }
    }

    // Preset contents card: what Save writes into a preset file.
    draw_card_rect(dc, kCardX, kPresetCardY, kCardW, kPresetCardH);
    draw_text(dc, "Preset contents", 44, kPresetCardY + 8, 300, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, "Choose what Save stores in a preset.", 44, kPresetCardY + 24, 480, 22,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    draw_text(dc, "Loading always applies everything stored in the file.", 44,
              kPresetCardY + 48, 480, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

    fill_round(dc, (float)kScopeL, (float)kScopeT, (float)kScopeR, (float)kScopeB, 4,
               g_theme.control, &g_theme.control_border);
    static const char* kScopeLabels[3] = { "EQ", "EQ + Mixer", "EQ + Mixer + Limiter" };
    for (int i = 0; i < 3; i++) {
        bool selected = g_preset_scope == i;
        bool hover = g_scope_hover == i || g_scope_pressed == i;
        if (selected) {
            COLORREF fill = g_scope_pressed == i ? shade_color(g_theme.accent, 0.82f)
                                                  : g_theme.accent;
            fill_round(dc, (float)kScopeSegL[i], (float)(kScopeT + 2), (float)kScopeSegR[i],
                       (float)(kScopeB - 2), 3, fill, &g_theme.accent);
        } else if (hover) {
            fill_round(dc, (float)kScopeSegL[i], (float)(kScopeT + 2), (float)kScopeSegR[i],
                       (float)(kScopeB - 2), 3, g_theme.control_hover, nullptr);
        }
        draw_text(dc, kScopeLabels[i], kScopeSegL[i], kScopeT + 2, kScopeSegR[i] - kScopeSegL[i],
                  kScopeB - kScopeT - 4, DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font,
                  selected ? g_theme.on_accent : g_theme.text);
    }

    // Updates and diagnostics share one card with both buttons on the same row.
    draw_card_rect(dc, kCardX, kUpdateCardY, kCardW, kUpdateCardH);
    draw_text(dc, "Updates & diagnostics", 44, kUpdateCardY + 8, 400, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

    bool available = update_available();
    int stage = g_update_stage;
    std::string status_line;
    std::string hint_line;
    COLORREF status_color = g_theme.text;
    if (lighteq_dev_mode()) {
        status_line = "DEV build";
        status_color = g_theme.text2;
        hint_line = "Network checks, downloads and installs are disabled in DEV builds.";
    } else if (stage == UPDATE_STAGE_DOWNLOADING) {
        status_line = "Downloading update...";
        if (g_update_percent >= 0)
            status_line += " " + std::to_string(g_update_percent) + "%";
        status_color = g_theme.accent;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Downloading the setup from GitHub Releases.";
    } else if (stage == UPDATE_STAGE_VERIFYING) {
        status_line = "Verifying download...";
        status_color = g_theme.accent;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Checking the SHA-256 checksum before running the installer.";
    } else if (stage == UPDATE_STAGE_INSTALLING) {
        status_line = "Installing update...";
        status_color = g_theme.accent;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". The installer asks for administrator permission once.";
    } else if (stage == UPDATE_STAGE_CHECKING || g_update_checking) {
        status_line = "Checking for updates...";
        status_color = g_theme.text2;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI ". Contacting GitHub Releases.";
    } else if (!g_update_install_error.empty()) {
        status_line = g_update_install_error;
        status_color = g_theme.red;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Click the button to retry the update.";
    } else if (available) {
        status_line = "Update available: v" + g_update_latest;
        status_color = g_theme.accent;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Downloads the setup, verifies SHA-256, then installs it.";
    } else if (g_update_error) {
        status_line = "Could not check for updates";
        status_color = g_theme.text2;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Check your internet connection and try again.";
    } else if (g_update_checked) {
        status_line = "You're up to date";
        status_color = g_theme.text2;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Checks GitHub Releases once a day. No personal data is sent.";
    } else {
        status_line = "Not checked yet";
        status_color = g_theme.text2;
        hint_line = "Installed v" LIGHTAPO_VERSION_ANSI
                    ". Checks GitHub Releases once a day. No personal data is sent.";
    }
    draw_text(dc, status_line.c_str(), 44, kUpdateCardY + 26, 536, 22,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font, status_color);
    draw_text(dc, hint_line.c_str(), 44, kUpdateCardY + 50, 536, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_small_font,
              g_theme.text2);

    if (stage == UPDATE_STAGE_DOWNLOADING && g_update_percent >= 0) {
        fill_round(dc, (float)kUpdateProgressL, (float)kUpdateProgressT,
                   (float)kUpdateProgressR, (float)kUpdateProgressB, 3, g_theme.track);
        float frac = (float)g_update_percent / 100.0f;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        if (frac > 0.02f) {
            fill_round(dc, (float)kUpdateProgressL, (float)kUpdateProgressT,
                       kUpdateProgressL + frac * (kUpdateProgressR - kUpdateProgressL),
                       (float)kUpdateProgressB, 3, g_theme.accent);
        }
    }

    const char* btn_label = "Check now";
    if (stage == UPDATE_STAGE_CHECKING || g_update_checking)
        btn_label = "Checking...";
    else if (stage == UPDATE_STAGE_DOWNLOADING)
        btn_label = "Downloading...";
    else if (stage == UPDATE_STAGE_VERIFYING)
        btn_label = "Verifying...";
    else if (stage == UPDATE_STAGE_INSTALLING)
        btn_label = "Installing...";
    else if (available)
        btn_label = "Download & Install";
    draw_plain_button(dc, kUpdateBtnL, kUpdateBtnT, kUpdateBtnR, kUpdateBtnB, btn_label,
                      g_update_btn_hover, g_update_btn_pressed, update_button_disabled());
    draw_plain_button(dc, kDiagBtnL, kDiagBtnT, kDiagBtnR, kDiagBtnB, "Copy report",
                      g_diag_btn_hover, g_diag_btn_pressed, false);

}

static void paint_microphone(HDC dc)
{
    paint_page_header(dc, "Microphone");
    if (!g_mic_available) {
        draw_card_rect(dc, kCardX, kReadyCardY, kCardW, 180);
        draw_text(dc, "No Realtek microphone detected", 44, kReadyCardY + 30, 840, 24,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text2);
        draw_text(dc, "A compatible Realtek audio driver is required.", 44,
                  kReadyCardY + 60, 840, 18,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
        return;
    }

    // Main volume, mute and microphone boost.
    draw_card_rect(dc, kCardX, kMicVolCardY, kCardW, kMicVolCardH);
    draw_text(dc, "Main Volume", 44, kMicVolCardY + 10, 300, 20,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    char buf[64];
    snprintf(buf, sizeof(buf), "%.0f%%", g_mic_volume * 100.0f);
    draw_text(dc, buf, 700, kMicVolCardY + 10, 120, 20,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);

    float cy = (float)kMicVolY;
    fill_round(dc, (float)kMicVolTrackL, cy - 2, (float)kMicVolTrackR, cy + 2, 2, g_theme.track);
    float hx = (float)(kMicVolTrackL + clamp_d(g_mic_volume, 0.0, 1.0) * (kMicVolTrackR - kMicVolTrackL));
    fill_round(dc, (float)kMicVolTrackL, cy - 2, hx, cy + 2, 2, g_theme.accent);
    draw_thumb(dc, hx, cy, 9.0f, g_mic_hover == MIC_CTL_VOLUME || g_mic_dragging_volume,
               g_mic_pressed == MIC_CTL_VOLUME || g_mic_dragging_volume);

    if (g_mic_hover == MIC_CTL_MUTE || g_mic_pressed == MIC_CTL_MUTE) {
        fill_round(dc, (float)(kMicMuteL - 6), (float)(kMicVolY - 15),
                   (float)(kMicMuteR), (float)(kMicVolY + 15), 4, g_theme.control_hover);
    }
    int cbx = kMicMuteL, cby = kMicVolY - 9;
    fill_round(dc, (float)cbx, (float)cby, (float)(cbx + 18), (float)(cby + 18), 3,
               g_mic_muted ? g_theme.accent : g_theme.control,
               g_mic_muted ? &g_theme.accent : &g_theme.control_border);
    if (g_mic_muted) {
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HPEN old = (HPEN)SelectObject(dc, pen);
        MoveToEx(dc, px((float)(cbx + 4)), px((float)(cby + 9)), nullptr);
        LineTo(dc, px((float)(cbx + 8)), px((float)(cby + 13)));
        LineTo(dc, px((float)(cbx + 15)), px((float)(cby + 5)));
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    draw_text(dc, "Mute", kMicMuteL + 26, kMicVolY - 12, 60, 24,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);

    draw_text(dc, "Microphone Boost", 44, kMicBoostT + 8, 170, 20,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    fill_round(dc, (float)kMicBoostL, (float)kMicBoostT, (float)kMicBoostR, (float)kMicBoostB, 4,
               g_theme.control, &g_theme.control_border);
    if (g_mic_boost_ok) {
        if (g_mic_boost_db >= 0.0f)
            snprintf(buf, sizeof(buf), "+%.0f dB", g_mic_boost_db);
        else
            snprintf(buf, sizeof(buf), "%.0f dB", g_mic_boost_db);
    } else {
        snprintf(buf, sizeof(buf), "-- dB");
    }
    int btn_x = kMicBoostR - 28;
    draw_text(dc, buf, kMicBoostL + 6, kMicBoostT, btn_x - kMicBoostL - 12,
              kMicBoostB - kMicBoostT, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
              g_font, g_mic_boost_ok ? g_theme.text : g_theme.text2);
    fill_round(dc, (float)btn_x, (float)(kMicBoostT + 3), (float)(btn_x + 1),
               (float)(kMicBoostB - 3), 0, g_theme.card_border);
    int up_h = (kMicBoostB - kMicBoostT) / 2;
    if (g_mic_hover == MIC_CTL_BOOST_UP || g_mic_pressed == MIC_CTL_BOOST_UP)
        fill_round(dc, (float)(btn_x + 2), (float)(kMicBoostT + 2), (float)(kMicBoostR - 2),
                   (float)(kMicBoostT + up_h), 3, g_theme.control_hover);
    if (g_mic_hover == MIC_CTL_BOOST_DOWN || g_mic_pressed == MIC_CTL_BOOST_DOWN)
        fill_round(dc, (float)(btn_x + 2), (float)(kMicBoostT + up_h), (float)(kMicBoostR - 2),
                   (float)(kMicBoostB - 2), 3, g_theme.control_hover);
    draw_chevron(dc, btn_x + 14, kMicBoostT + up_h / 2, true);
    draw_chevron(dc, btn_x + 14, kMicBoostT + up_h + up_h / 2, false);

    // Microphone effects.
    draw_card_rect(dc, kCardX, kMicFxCardY, kCardW, kMicFxCardH);
    draw_text(dc, "Microphone Effects", 44, kMicFxCardY + 10, 400, 22,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);

    struct EffectRow { int top; const char* label; const char* desc; bool on; bool available; int ctl; };
    EffectRow rows[2] = {
        { kMicNsRowT, "Noise suppression",
          "Reduces ambient stationary noise while recording.", g_mic_ns, g_mic_ns_ok, MIC_CTL_NS },
        { kMicAecRowT, "Acoustic Echo Cancellation (AEC)",
          "Removes speaker echo picked up by the microphone.", g_mic_aec, g_mic_aec_ok, MIC_CTL_AEC }
    };
    for (int i = 0; i < 2; i++) {
        const EffectRow& row = rows[i];
        if (g_mic_hover == row.ctl || g_mic_pressed == row.ctl) {
            fill_round(dc, 28, (float)(row.top + 2), 932, (float)(row.top + kMicRowH - 2),
                       6, g_theme.control_hover);
        }
        draw_text(dc, row.label, 44, row.top + 4, 800, 20,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font,
                  row.available ? g_theme.text : g_theme.text2);
        draw_text(dc, row.desc, 44, row.top + 24, 800, 18,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
        draw_switch(dc, kMicToggleX, row.top + 12, row.on, !row.available);
    }
    draw_text(dc, "The function will become valid starting from the next recording.", 44,
              kMicAecRowT + 52, 800, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

    // Default format.
    draw_card_rect(dc, kCardX, kMicFmtCardY, kCardW, kMicFmtCardH);
    draw_text(dc, "Default Format", 44, kMicFmtCardY + 10, 400, 22,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    draw_text(dc, "Select the sample rate and bit depth to be used when running in shared mode.",
              44, kMicFmtCardY + 34, 840, 18,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    bool fmt_hover = (g_mic_hover == MIC_CTL_FORMAT || g_mic_hover == MIC_CTL_RESET) && g_mic_format_ok;
    (void)fmt_hover;
    bool f_hover = g_mic_hover == MIC_CTL_FORMAT && g_mic_format_ok;
    bool f_pressed = g_mic_pressed == MIC_CTL_FORMAT && g_mic_format_ok;
    COLORREF f_fill = !g_mic_format_ok ? g_theme.control
                      : (f_pressed && f_hover ? g_theme.control_pressed
                         : f_hover ? g_theme.control_hover : g_theme.control);
    fill_round(dc, (float)kMicFmtFieldL, (float)kMicFmtFieldT, (float)kMicFmtFieldR,
               (float)kMicFmtFieldB, 4, f_fill, &g_theme.control_border);
    std::string fmt_label = g_mic_format_ok ? mic_format_label(g_mic_format) : "--";
    draw_text(dc, fmt_label, kMicFmtFieldL + 12, kMicFmtFieldT,
              kMicFmtFieldR - kMicFmtFieldL - 42, kMicFmtFieldB - kMicFmtFieldT,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font,
              g_mic_format_ok ? g_theme.text : g_theme.text2);
    draw_chevron(dc, kMicFmtFieldR - 18, (kMicFmtFieldT + kMicFmtFieldB) / 2, false);
    draw_plain_button(dc, kMicFmtResetL, kMicFmtFieldT, kMicFmtResetR, kMicFmtFieldB,
                      "Reset", g_mic_hover == MIC_CTL_RESET, g_mic_pressed == MIC_CTL_RESET,
                      !g_mic_format_ok);
}

static COLORREF connector_role_color(const RtkJackPin& pin)
{
    (void)pin;
    switch (pin.role) {
    case 0: return RGB(34, 184, 255);
    case 1: return RGB(255, 92, 168);
    case 2:
    case 4: return RGB(34, 232, 122);
    case 5: return RGB(80, 90, 116);
    case 6: return RGB(255, 152, 32);
    case 7: return RGB(155, 168, 192);
    default: return RGB(127, 139, 176);
    }
}

static void paint_connectors(HDC dc)
{
    paint_page_header(dc, "Connectors");

    // Connector settings toggle.
    draw_card_rect(dc, kCardX, kConnPopupCardY, kCardW, kConnPopupCardH);
    if (g_conn_hover == CONN_CTL_POPUP || g_conn_pressed == CONN_CTL_POPUP) {
        fill_round(dc, (float)kSetRowX, (float)(kConnPopupCardY + 2),
                   (float)(kSetRowX + kSetRowW), (float)(kConnPopupCardY + kConnPopupCardH - 2),
                   6, g_theme.control_hover);
    }
    draw_text(dc, "Connector Settings", 44, kConnPopupCardY + 8, 300, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, "Disable front panel popup dialog", 44, kConnPopupCardY + 26, 760, 20,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font,
              g_realtek_detected ? g_theme.text : g_theme.text2);
    draw_text(dc, "Keep front and rear outputs active without the jack popup.", 44,
              kConnPopupCardY + 48, 760, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_switch(dc, 880, kConnPopupCardY + 30, g_conn_popup_disabled, !g_realtek_detected);

    // Connector retasking.
    const int retask_h = connector_retask_card_h();
    draw_card_rect(dc, kCardX, kConnRetaskCardY, kCardW, retask_h);
    draw_text(dc, "Connector Retasking", 44, kConnRetaskCardY + 8, 400, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, "Back Panel", 44, kConnRetaskCardY + 36, 300, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    draw_text(dc, "Front Panel", 480, kConnRetaskCardY + 36, 300, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    if (g_conn_pins.empty()) {
        const char* msg = g_realtek_detected
            ? "Jack information is unavailable on this audio driver"
            : "No Realtek audio driver detected";
        draw_text(dc, msg, 44, kConnRetaskCardY + 72, 840, 20,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text2);
    }
    for (int i = 0; i < (int)g_conn_pins.size(); i++) {
        int l = 0, t = 0, r = 0, b = 0;
        if (!connector_jack_rect(i, &l, &t, &r, &b))
            continue;
        int ctl = CONN_CTL_JACK_BASE + i;
        if (g_conn_hover == ctl || g_conn_pressed == ctl)
            fill_round(dc, (float)l, (float)t, (float)r, (float)b, 4, g_theme.control_hover);
        int cy = (t + b) / 2;
        fill_circle(dc, (float)(l + 18), (float)cy, 6.0f, connector_role_color(g_conn_pins[i]),
                    &g_theme.control_border);
        draw_text(dc, rtk_role_name(g_conn_pins[i].role), l + 34, t, r - l - 60, b - t,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font, g_theme.text);
        draw_chevron(dc, r - 18, cy, false);
    }

    // Recording device mode.
    const int rec_y = connector_rec_card_y();
    const int rec_tie_t = connector_rec_tie_t();
    const int rec_sep_t = connector_rec_sep_t();
    draw_card_rect(dc, kCardX, rec_y, kCardW, kConnRecCardH);
    draw_text(dc, "Recording Device", 44, rec_y + 8, 400, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    struct RecOption { int top; bool selected; int ctl; const char* label; };
    RecOption opts[2] = {
        { rec_tie_t, !g_conn_rec_separate, CONN_CTL_REC_TIE,
          "Tie up same type of input jacks, i.e. line-in or microphone, as an input device." },
        { rec_sep_t, g_conn_rec_separate, CONN_CTL_REC_SEP,
          "Separate all input jacks as independent input devices." }
    };
    for (int i = 0; i < 2; i++) {
        const RecOption& opt = opts[i];
        if (g_conn_hover == opt.ctl || g_conn_pressed == opt.ctl) {
            fill_round(dc, 28, (float)(opt.top + 2), 932, (float)(opt.top + kConnRecH - 2),
                       6, g_theme.control_hover);
        }
        int cy = opt.top + kConnRecH / 2;
        int cx = 60;
        COLORREF border = opt.selected ? g_theme.accent : g_theme.control_border;
        fill_circle(dc, (float)cx, (float)cy, 8.0f, g_theme.control, &border);
        if (opt.selected)
            fill_circle(dc, (float)cx, (float)cy, 4.0f,
                        g_realtek_detected ? g_theme.accent : g_theme.text2, nullptr);
        draw_text(dc, opt.label, 82, opt.top, 830, kConnRecH,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font,
                  g_realtek_detected ? g_theme.text : g_theme.text2);
    }
}

static double header_band_db(double f)
{
    if (g_cfg.bands.empty())
        return 0.0;
    if (f <= g_cfg.bands.front().freq)
        return g_cfg.bands.front().gain;
    for (size_t i = 1; i < g_cfg.bands.size(); i++) {
        double f0 = g_cfg.bands[i - 1].freq;
        double f1 = g_cfg.bands[i].freq;
        if (f <= f1) {
            double base = f0 > 1.0 ? f0 : 1.0;
            double denom = f1 / base;
            if (denom < 1.01) denom = 1.01;
            double t = std::log(f / base) / std::log(denom);
            return g_cfg.bands[i - 1].gain +
                   (g_cfg.bands[i].gain - g_cfg.bands[i - 1].gain) * t;
        }
    }
    return g_cfg.bands.back().gain;
}

static double header_eq_db(double f)
{
    double db = g_cfg.preamp_db + header_band_db(f);
    if (std::fabs(g_cfg.lowshelf_gain_db) > 0.001) {
        double fc = g_cfg.lowshelf_fc > 20.0 ? g_cfg.lowshelf_fc : 20.0;
        double ratio = f / fc;
        db += g_cfg.lowshelf_gain_db / (1.0 + ratio * ratio);
    }
    return db;
}

static void draw_header_panel(HDC dc)
{
    draw_card_rect(dc, kCardX, kHeaderCardY, kTitleCardW, kHeaderCardH);
    bool enabled = g_cfg.enabled;

    if (g_status[0]) {
        draw_text(dc, g_status, kCardX + 16, 12, kTitleCardW - 32, 15,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                  g_small_font, g_theme.text);
    } else {
        draw_text(dc, "EQ response", kCardX + 16, 12, 150, 15,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
        draw_text(dc, enabled ? "Active" : "Bypassed", kCardX + kTitleCardW - 100, 12, 84, 15,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  enabled ? g_theme.accent : g_theme.text2);
    }

    const float l = (float)(kCardX + 16);
    const float r = (float)(kCardX + kTitleCardW - 16);
    const float t = 30.0f;
    const float b = 55.0f;
    const float mid = (t + b) * 0.5f;
    const float half_h = (b - t) * 0.5f - 1.0f;
    const int N = 96;
    Gdiplus::PointF pts[N];
    for (int i = 0; i < N; i++) {
        double frac = (double)i / (double)(N - 1);
        double f = 20.0 * std::pow(1000.0, frac);
        double db = clamp_d(header_eq_db(f), -12.0, 12.0);
        pts[i].X = l + (r - l) * (float)frac;
        pts[i].Y = mid - (float)(db / 12.0) * half_h;
    }

    COLORREF curve_color = enabled ? g_theme.accent : g_theme.text2;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.ScaleTransform(g_scale, g_scale);

    // Single 0 dB reference line; no background grid.
    Gdiplus::Pen zero_pen(gp(g_theme.card_border), 1.0f);
    g.DrawLine(&zero_pen, l, mid, r, mid);

    // Fill between the curve and the 0 dB line (deviation from flat), so a flat
    // response stays a hairline at every DPI instead of a band under the line.
    Gdiplus::GraphicsPath fill_path;
    fill_path.SetFillMode(Gdiplus::FillModeWinding);
    fill_path.AddLines(pts, N);
    fill_path.AddLine(pts[N - 1], Gdiplus::PointF(pts[N - 1].X, mid));
    fill_path.AddLine(Gdiplus::PointF(pts[N - 1].X, mid), Gdiplus::PointF(pts[0].X, mid));
    fill_path.CloseFigure();
    Gdiplus::Color fill_color((BYTE)58, GetRValue(curve_color), GetGValue(curve_color), GetBValue(curve_color));
    Gdiplus::SolidBrush fill_brush(fill_color);
    g.FillPath(&fill_brush, &fill_path);

    Gdiplus::GraphicsPath line_path;
    line_path.AddLines(pts, N);
    Gdiplus::Pen curve_pen(gp(curve_color), 2.0f);
    curve_pen.SetStartCap(Gdiplus::LineCapRound);
    curve_pen.SetEndCap(Gdiplus::LineCapRound);
    curve_pen.SetLineJoin(Gdiplus::LineJoinRound);
    g.DrawPath(&curve_pen, &line_path);
}

static void paint_recorder_module(HDC dc)
{
    draw_card_rect(dc, kCardX, kRecCardY, kCardW, kRecCardH);
    bool recording = recorder_is_recording();
    bool paused = recorder_is_paused();

    draw_text(dc, "Recorder", 44, kRecCardY + 20, 100, 20,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    if (recording) {
        draw_text(dc, paused ? "PAUSED" : "REC", kRecTimerX, kRecTimerY - 10, kRecTimerW, 16,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_small_bold_font,
                  paused ? g_theme.yellow : g_theme.red);
    }
    std::string src_label = recorder_source_name(g_rec_source);
    if (g_rec_source == RECORDER_SOURCE_BOTH && recorder_app_exe().empty())
        src_label += g_rec_auto_level ? " (auto-level)" : " (manual)";
    draw_text(dc, src_label, 44, kRecCardY + 38, 220, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_small_font, g_theme.text2);
    std::string last = recorder_last_file();
    size_t slash = last.find_last_of("\\/");
    if (slash != std::string::npos)
        last = last.substr(slash + 1);
    last = last.empty() ? "No recordings yet" : "Saved: " + last;
    draw_text(dc, last, 44, kRecCardY + 54, 220, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
              g_small_font, g_theme.text2);

    draw_plain_button(dc, kRecSettingsL, kRecSettingsT, kRecSettingsR, kRecSettingsB, "Setup",
                      g_rec_hover == REC_CTL_SETTINGS, g_rec_pressed == REC_CTL_SETTINGS, recording);
    draw_plain_button(dc, kRecListBtnL, kRecListBtnT, kRecListBtnR, kRecListBtnB, "Recordings",
                      g_rec_hover == REC_CTL_LIST, g_rec_pressed == REC_CTL_LIST, false);

    if (recording) {
        draw_plain_button(dc, kRecButtonL, kRecButtonT, kRecButtonR, kRecButtonB, "Stop",
                          g_rec_hover == REC_CTL_RECORD, g_rec_pressed == REC_CTL_RECORD, false);
    } else {
        draw_action_button(dc, kRecButtonL, kRecButtonT, kRecButtonR, kRecButtonB, "Record",
                           g_theme.accent, g_rec_hover == REC_CTL_RECORD,
                           g_rec_pressed == REC_CTL_RECORD);
    }

    draw_plain_button(dc, kRecPauseL, kRecPauseT, kRecPauseR, kRecPauseB,
                      paused ? "Resume" : "Pause",
                      g_rec_hover == REC_CTL_PAUSE, g_rec_pressed == REC_CTL_PAUSE, !recording);

    int total = recording ? (int)recorder_elapsed_seconds() : 0;
    char timer[32];
    snprintf(timer, sizeof(timer), "%02d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
    draw_text(dc, timer, kRecTimerX, kRecTimerY, kRecTimerW, kRecTimerH,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_header_font, g_theme.text);

    // Manual source volumes (moving either slider switches auto-level off).
    struct RecSlider { int l, r, ctl; const char* label; float db; };
    RecSlider sliders[2] = {
        { kRecMicL, kRecMicR, REC_CTL_MIC_SLIDER, "Mic", g_rec_mic_db },
        { kRecStereoL, kRecStereoR, REC_CTL_STEREO_SLIDER, "Stereo", g_rec_stereo_db }
    };
    for (int i = 0; i < 2; i++) {
        const RecSlider& sl = sliders[i];
        draw_text(dc, sl.label, sl.l, kRecSliderLabelY, 80, 16,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
        char val[32];
        snprintf(val, sizeof(val), sl.db >= 0.0f ? "+%.1f dB" : "%.1f dB", sl.db);
        draw_text(dc, val, sl.r - 80, kRecSliderLabelY, 80, 16,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text);
        float frac = (float)clamp_d((sl.db + 24.0) / 48.0, 0.0, 1.0);
        float x = (float)sl.l + frac * (float)(sl.r - sl.l);
        float cy = (float)kRecSliderTrackY;
        fill_round(dc, (float)sl.l, cy - 2.0f, (float)sl.r, cy + 2.0f, 2.0f, g_theme.track);
        fill_round(dc, (float)sl.l, cy - 2.0f, x, cy + 2.0f, 2.0f, g_theme.accent);
        draw_thumb(dc, x, cy, 8.0f, g_rec_hover == sl.ctl, g_rec_pressed == sl.ctl);
    }

    // Recording level meter (L/R), same style and dBFS scale as the peak meter.
    float peaks[2] = { g_rec_meter_l, g_rec_meter_r };
    float num_peaks[2] = { g_rec_num_l, g_rec_num_r };
    const int value_x = kRecMeterBarL + kRecMeterBarW + 8;
    for (int r = 0; r < 2; r++) {
        int by = r == 0 ? kRecMeterBarY1 : kRecMeterBarY2;
        draw_text(dc, r == 0 ? "L" : "R", kRecMeterBarL - 28, by - 6, 18, 18,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);

        fill_round(dc, (float)kRecMeterBarL, (float)by,
                   (float)(kRecMeterBarL + kRecMeterBarW), (float)(by + kRecMeterBarH),
                   3, g_theme.track);
        float peak = peaks[r];
        float frac = meter_bar_fraction(peak);
        float w = frac * (float)kRecMeterBarW;
        if (w > 4.0f) {
            float db = peak > 1e-6f ? 20.0f * std::log10(peak) : -200.0f;
            COLORREF color = peak >= 1.0f ? g_theme.red
                             : (db > -3.0f ? g_theme.yellow : g_theme.green);
            fill_round(dc, (float)kRecMeterBarL, (float)by,
                       (float)kRecMeterBarL + w, (float)(by + kRecMeterBarH), 3, color);
        }
        char val[32];
        float live_peak = num_peaks[r];
        if (live_peak <= 1e-5f)
            snprintf(val, sizeof(val), "-inf dBFS");
        else {
            float db = 20.0f * std::log10(live_peak);
            snprintf(val, sizeof(val), db >= 0.0f ? "+%.1f dBFS" : "%.1f dBFS", db);
        }
        draw_text(dc, val, value_x, by - 6, 84, 18,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_small_font,
                  live_peak >= 1.0f ? g_theme.red : g_theme.text);
    }
    int scale_y = kRecCardY + 180;
    for (int i = 0; i < 5; i++) {
        int cx = kRecMeterBarL + (kRecMeterBarW * i) / 4;
        draw_text(dc, kMeterTicks[i], cx - 30, scale_y, 60, 14,
                  DT_CENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    }
}

// Embedded mode: Presets/Recordings/Mixer run as child windows inside the
// main window; while one is open the main page paints only its background.
static HWND embedded_child_hwnd()
{
    HWND h = presets_window_hwnd();
    if (h && IsWindow(h))
        return h;
    h = recordings_window_hwnd();
    if (h && IsWindow(h))
        return h;
    h = mixer_window_hwnd();
    if (h && IsWindow(h))
        return h;
    h = recorder_setup_window_hwnd();
    if (h && IsWindow(h))
        return h;
    return nullptr;
}

static void paint_all(HDC dc)
{
    RECT all = { 0, 0, px((float)kClientW), px((float)kClientH) };
    HBRUSH bg = CreateSolidBrush(g_theme.bg);
    FillRect(dc, &all, bg);
    DeleteObject(bg);
    if (embedded_child_hwnd())
        return;

    if (g_view == 1) {
        paint_settings(dc);
        return;
    }
    if (g_view == 2) {
        paint_microphone(dc);
        return;
    }
    if (g_view == 3) {
        paint_connectors(dc);
        return;
    }

    draw_header_panel(dc);
    draw_card_rect(dc, kPresetCardX, kHeaderCardY, kPresetCardW, kHeaderCardH);
    draw_profile_button(dc);
    draw_save_button(dc);
    draw_ignore_button(dc);
    draw_settings_button(dc);
    draw_bypass_button(dc);

    draw_card(dc, kTopCardY, kTopCardH);
    draw_card(dc, kBandCardY, kBandCardH);
    draw_card(dc, kMeterCardY, kMeterCardH);

    char buf[64];
    snprintf(buf, sizeof(buf), "%.2f dB", g_cfg.preamp_db);
    draw_top_slider(dc, "Preamp", g_cfg.preamp_db, kPreampMin, kPreampMax, kPreampY, buf,
                    DRAG_PREAMP, kTopLabelX, 100, kTrackX, kTrackW, kValueX, 76);

    snprintf(buf, sizeof(buf), "%.2f dB", g_cfg.lowshelf_gain_db);
    draw_top_slider(dc, "Bass gain", g_cfg.lowshelf_gain_db, kBassGainMin, kBassGainMax,
                    kBassGainY, buf, DRAG_BASS_GAIN, kTopLabelX, 100, kTrackX, kTrackW,
                    kValueX, 76);

    snprintf(buf, sizeof(buf), "%.0f Hz", g_cfg.lowshelf_fc);
    draw_top_slider(dc, "Bass freq", g_cfg.lowshelf_fc, kBassFreqMin, kBassFreqMax, kBassFreqY,
                    buf, DRAG_BASS_FREQ, kTopLabelX, 100, kTrackX, kTrackW, kValueX, 76);

    draw_band_card(dc);
    draw_meter(dc);
    paint_recorder_module(dc);
}

// ---- Windows theme, accent color and DPI ------------------------------------

static COLORREF blend_color(COLORREF base, COLORREF tint, float amount)
{
    auto mix = [amount](int a, int b) {
        int v = (int)std::lround(a * (1.0f - amount) + b * amount);
        return v < 0 ? 0 : (v > 255 ? 255 : v);
    };
    return RGB(mix(GetRValue(base), GetRValue(tint)),
               mix(GetGValue(base), GetGValue(tint)),
               mix(GetBValue(base), GetBValue(tint)));
}

static void load_theme(int force_dark = -1)
{
    DWORD light = 1, size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,
                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    // force_dark >= 0 only from the tests render mode; production uses -1.
    g_dark = force_dark >= 0 ? force_dark != 0 : light == 0;

    if (g_dark) {
        g_theme = { RGB(32, 32, 32), RGB(43, 43, 43), RGB(29, 29, 29),
                    RGB(255, 255, 255), RGB(200, 200, 200),
                    RGB(96, 205, 255), RGB(0, 0, 0),
                    RGB(55, 55, 55), RGB(61, 61, 61), RGB(50, 50, 50), RGB(72, 72, 72),
                    RGB(69, 69, 69), RGB(84, 84, 84), RGB(58, 58, 58), RGB(56, 56, 56),
                    RGB(108, 203, 95), RGB(252, 225, 0), RGB(255, 153, 164) };
    } else {
        g_theme = { RGB(243, 243, 243), RGB(251, 251, 251), RGB(229, 229, 229),
                    RGB(26, 26, 26), RGB(96, 96, 96),
                    RGB(0, 95, 184), RGB(255, 255, 255),
                    RGB(255, 255, 255), RGB(246, 246, 246), RGB(240, 240, 240), RGB(210, 210, 210),
                    RGB(255, 255, 255), RGB(196, 196, 196), RGB(234, 234, 234), RGB(240, 240, 240),
                    RGB(15, 123, 15), RGB(157, 93, 0), RGB(196, 43, 28) };
    }

    // User accent color. Windows uses "Light 2" on dark and "Dark 1" on light.
    BYTE palette[32];
    DWORD bytes = sizeof(palette);
    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     L"AccentPalette", RRF_RT_REG_BINARY, nullptr, palette, &bytes) == ERROR_SUCCESS &&
        bytes == sizeof(palette)) {
        const BYTE* c = palette + (g_dark ? 1 : 4) * 4;
        g_theme.accent = RGB(c[0], c[1], c[2]);
    }

    // Meter/status colors keep their green -> amber -> red meaning while picking up
    // the current Windows accent, so they stay in the same palette as the rest of the UI.
    g_theme.green = blend_color(g_theme.green, g_theme.accent, 0.20f);
    g_theme.yellow = blend_color(g_theme.yellow, g_theme.accent, 0.20f);
    g_theme.red = blend_color(g_theme.red, g_theme.accent, 0.20f);

    // Flat Win11 popup menu tokens (light near-white / dark #2C2C2C, hairline border).
    if (g_dark) {
        g_theme.menu_text = RGB(242, 242, 242);
        g_theme.menu_bg = blend_color(RGB(44, 44, 44), g_theme.accent, 0.015f);
        g_theme.menu_border =
            blend_color(blend_color(g_theme.menu_bg, g_theme.menu_text, 0.07f), g_theme.accent,
                        0.01f);
        g_theme.menu_hover = blend_color(RGB(62, 64, 67), g_theme.accent, 0.12f);
        g_theme.menu_sep = blend_color(g_theme.menu_bg, g_theme.menu_text, 0.085f);
        g_theme.menu_disabled = RGB(124, 124, 124);
        g_theme.menu_shortcut = RGB(160, 160, 160);
        g_theme.menu_check = g_theme.accent;
    } else {
        g_theme.menu_text = RGB(26, 26, 26);
        g_theme.menu_bg = blend_color(RGB(250, 250, 250), g_theme.accent, 0.01f);
        g_theme.menu_border =
            blend_color(blend_color(g_theme.menu_bg, g_theme.menu_text, 0.085f), g_theme.accent,
                        0.01f);
        g_theme.menu_hover = blend_color(RGB(240, 240, 240), g_theme.accent, 0.10f);
        g_theme.menu_sep = blend_color(g_theme.menu_bg, g_theme.menu_text, 0.085f);
        g_theme.menu_disabled = RGB(160, 160, 160);
        g_theme.menu_shortcut = RGB(96, 96, 96);
        g_theme.menu_check = g_theme.accent;
    }
}

// Title bar matching the window. Loaded at run time; ignored on older Windows.
static void apply_title_bar(HWND hwnd)
{
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm)
        return;
    typedef HRESULT (WINAPI *SetAttr)(HWND, DWORD, LPCVOID, DWORD);
    SetAttr set_attr = reinterpret_cast<SetAttr>(
        reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (set_attr) {
        BOOL dark = g_dark ? TRUE : FALSE;
        set_attr(hwnd, 20, &dark, sizeof(dark));                   // immersive dark mode
        set_attr(hwnd, 35, &g_theme.bg, sizeof(g_theme.bg));       // caption color
        set_attr(hwnd, 36, &g_theme.text, sizeof(g_theme.text));   // caption text
    }
    FreeLibrary(dwm);
}

static void* user32_proc(const char* name)
{
    return reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), name));
}

static void enable_dpi_awareness()
{
    typedef BOOL (WINAPI *Fn)(HANDLE);
    Fn fn = reinterpret_cast<Fn>(user32_proc("SetProcessDpiAwarenessContext"));
    if (!fn || !fn(reinterpret_cast<HANDLE>(-4)))   // per monitor v2
        SetProcessDPIAware();
}

static UINT window_dpi(HWND hwnd)
{
    typedef UINT (WINAPI *Fn)(HWND);
    Fn fn = reinterpret_cast<Fn>(user32_proc("GetDpiForWindow"));
    if (fn)
        return fn(hwnd);
    HDC dc = GetDC(hwnd);
    UINT dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(hwnd, dc);
    return dpi;
}

static SIZE window_size_for_client(DWORD style, UINT dpi, int client_h)
{
    RECT rc = { 0, 0, px((float)kClientW), px((float)client_h) };
    typedef BOOL (WINAPI *Fn)(LPRECT, DWORD, BOOL, DWORD, UINT);
    Fn fn = reinterpret_cast<Fn>(user32_proc("AdjustWindowRectExForDpi"));
    if (fn)
        fn(&rc, style, FALSE, 0, dpi);
    else
        AdjustWindowRect(&rc, style, FALSE);
    SIZE s = { rc.right - rc.left, rc.bottom - rc.top };
    return s;
}

// Use the monitor's DPI, but scale with the work area on high-resolution
// displays and never make the window larger than the work area.
static float fit_scale(UINT dpi, const RECT& work)
{
    return lightapo::fit_ui_scale(dpi, static_cast<int>(work.right - work.left),
                                  static_cast<int>(work.bottom - work.top), kClientW, kClientH,
                                  16, 40);
}

static HFONT make_font(int size, int weight, const wchar_t* face, const wchar_t* fallback)
{
    HFONT font = CreateFontW(-px((float)size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH, face);
    // Windows 10 has no Segoe UI Variable: check what was really selected.
    HDC dc = GetDC(nullptr);
    HGDIOBJ old = SelectObject(dc, font);
    wchar_t actual[LF_FACESIZE] = {};
    GetTextFaceW(dc, LF_FACESIZE, actual);
    SelectObject(dc, old);
    ReleaseDC(nullptr, dc);
    if (lstrcmpiW(actual, face) != 0) {
        DeleteObject(font);
        font = CreateFontW(-px((float)size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH, fallback);
    }
    return font;
}

static void create_gdi_objects()
{
    g_font = make_font(14, FW_NORMAL, L"Segoe UI Variable Text", L"Segoe UI");
    g_small_font = make_font(11, FW_NORMAL, L"Segoe UI Variable Small", L"Segoe UI");
    g_small_bold_font = make_font(11, FW_SEMIBOLD, L"Segoe UI Variable Small", L"Segoe UI");
    g_title_font = make_font(14, FW_SEMIBOLD, L"Segoe UI Variable Text", L"Segoe UI");
    g_header_font = make_font(26, FW_SEMIBOLD, L"Segoe UI Variable Display", L"Segoe UI");
    g_button_font = make_font(13, FW_SEMIBOLD, L"Segoe UI Variable Text", L"Segoe UI");
    g_icon_font = make_font(12, FW_NORMAL, L"Segoe Fluent Icons", L"Segoe MDL2 Assets");
    themed_menu_set_style(&g_theme, g_font, g_small_font, g_icon_font, g_scale);
}

static void destroy_gdi_objects()
{
    if (g_font) DeleteObject(g_font);
    if (g_small_font) DeleteObject(g_small_font);
    if (g_small_bold_font) DeleteObject(g_small_bold_font);
    if (g_title_font) DeleteObject(g_title_font);
    if (g_header_font) DeleteObject(g_header_font);
    if (g_button_font) DeleteObject(g_button_font);
    if (g_icon_font) DeleteObject(g_icon_font);
    g_font = g_small_font = g_small_bold_font = g_title_font = g_header_font = g_button_font = g_icon_font = nullptr;
    ui_text_clear_font_cache();
}

static void apply_ui_scale(HWND hwnd, UINT dpi, const RECT& work, int x, int y)
{
    g_scale = fit_scale(dpi, work);
    destroy_gdi_objects();
    create_gdi_objects();
    const SIZE size = window_size_for_client(static_cast<DWORD>(GetWindowLongA(hwnd, GWL_STYLE)),
                                             dpi, kClientH);
    const int max_x = static_cast<int>(work.right) - size.cx;
    const int max_y = static_cast<int>(work.bottom) - size.cy;
    if (x > max_x) x = max_x;
    if (x < static_cast<int>(work.left)) x = static_cast<int>(work.left);
    if (y > max_y) y = max_y;
    if (y < static_cast<int>(work.top)) y = static_cast<int>(work.top);
    SetWindowPos(hwnd, nullptr, x, y, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void update_hover(HWND hwnd, int x, int y)
{
    int kind = DRAG_NONE, band = -1;
    if (point_in_preamp_slider(x, y))
        kind = DRAG_PREAMP;
    else if (point_in_bass_gain_slider(x, y))
        kind = DRAG_BASS_GAIN;
    else if (point_in_bass_freq_slider(x, y))
        kind = DRAG_BASS_FREQ;
    else if (point_in(x, y, kBandLeft, kFaderTop - 8, kBandRight, kFaderBottom + 8)) {
        kind = DRAG_BAND;
        band = nearest_band(x);
    }
    bool profile = point_in_profile(x, y);
    bool mixer = point_in_mixer(x, y);
    bool save = point_in_save(x, y);
    bool ignore = point_in_ignore(x, y);
    bool settings = point_in_settings(x, y);
    bool bypass = point_in_bypass(x, y);
    bool clip = point_in_clip(x, y);
    int rec = recorder_control_at(x, y);
    if (kind != g_hover_kind || band != g_hover_band ||
        profile != g_profile_hover || mixer != g_mixer_hover || save != g_save_hover ||
        ignore != g_ignore_hover || settings != g_settings_hover || bypass != g_bypass_hover ||
        clip != g_clip_hover || rec != g_rec_hover) {
        g_hover_kind = kind;
        g_hover_band = band;
        g_profile_hover = profile;
        g_mixer_hover = mixer;
        g_save_hover = save;
        g_ignore_hover = ignore;
        g_settings_hover = settings;
        g_bypass_hover = bypass;
        g_clip_hover = clip;
        g_rec_hover = rec;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

static int logical_x(int physical)
{
    return (int)std::lround(physical / g_scale);
}

static void hit_test_and_begin_drag(HWND hwnd, int x, int y)
{
    if (point_in_bypass(x, y)) {
        g_bypass_pressed = true;
        g_bypass_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_clip(x, y)) {
        g_clip_pressed = true;
        g_clip_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    int rec = recorder_control_at(x, y);
    if (rec != REC_CTL_NONE) {
        g_rec_pressed = rec;
        g_rec_hover = rec;
        if (rec == REC_CTL_MIC_SLIDER)
            update_rec_slider_from_x(hwnd, x, 0);
        else if (rec == REC_CTL_STEREO_SLIDER)
            update_rec_slider_from_x(hwnd, x, 1);
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_settings(x, y)) {
        g_settings_pressed = true;
        g_settings_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_mixer(x, y)) {
        g_mixer_pressed = true;
        g_mixer_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_profile(x, y)) {
        g_profile_pressed = true;
        g_profile_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_save(x, y)) {
        g_save_pressed = true;
        g_save_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (point_in_ignore(x, y)) {
        g_ignore_pressed = true;
        g_ignore_hover = true;
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }

    if (point_in_preamp_slider(x, y)) {
        g_drag_kind = DRAG_PREAMP;
        SetCapture(hwnd);
        update_from_mouse(hwnd, x, y);
        return;
    }
    if (point_in_bass_gain_slider(x, y)) {
        g_drag_kind = DRAG_BASS_GAIN;
        SetCapture(hwnd);
        update_from_mouse(hwnd, x, y);
        return;
    }
    if (point_in_bass_freq_slider(x, y)) {
        g_drag_kind = DRAG_BASS_FREQ;
        SetCapture(hwnd);
        update_from_mouse(hwnd, x, y);
        return;
    }
    if (point_in(x, y, kBandLeft, kFaderTop - 8, kBandRight, kFaderBottom + 8)) {
        g_drag_band = nearest_band(x);
        if (g_drag_band >= 0) {
            g_drag_kind = DRAG_BAND;
            SetCapture(hwnd);
            update_from_mouse(hwnd, x, y);
        }
        return;
    }
}

// ---------------- custom tray quick panel ----------------

enum {
    QUICK_ROW_OPEN = 1,
    QUICK_ROW_REFRESH,
    QUICK_HIT_EQ = 20,
    QUICK_HIT_PRESET_PREV,
    QUICK_HIT_PRESET_NEXT,
    QUICK_HIT_PREAMP,
    QUICK_HIT_BASS_GAIN,
    QUICK_HIT_BASS_FREQ,
    QUICK_HIT_CLIP,
    QUICK_HIT_RECORD,
    QUICK_HIT_PAUSE,
    QUICK_HIT_DISCARD,
    QUICK_HIT_CONFIRM_YES,
    QUICK_HIT_CONFIRM_NO,
    QUICK_HIT_SCROLLBAR = 90
};
#define QUICK_ROW_MAX 2
#define QUICK_TIMER_SYNC 1
#define QUICK_TIMER_WATCH 2

struct QuickPanelState {
    HWND hwnd = nullptr;
    int width = 0;
    int height = 0;
    int content_h = 0;
    int scroll_y = 0;
    int scroll_max = 0;
    int hover = -1;
    int pressed = -1;
    int dragging = -1;
    int scroll_drag_off = 0;
    int chosen = 0;
    bool done = false;
    bool armed = false;
    bool confirm_discard = false;
    int row_id[QUICK_ROW_MAX] = {};
    const char* row_label[QUICK_ROW_MAX] = {};
    const wchar_t* row_glyph[QUICK_ROW_MAX] = {};
    RECT rc_rows[QUICK_ROW_MAX] = {};
    int row_count = 0;
    RECT rc_card = {};
    RECT rc_eq = {};
    RECT rc_preset = {};
    RECT rc_preset_prev = {};
    RECT rc_preset_next = {};
    RECT rc_tone_label = {};
    RECT rc_preamp = {};
    RECT rc_bass_gain = {};
    RECT rc_bass_freq = {};
    RECT rc_clip = {};
    RECT rc_record = {};
    RECT rc_pause = {};
    RECT rc_discard = {};
    RECT rc_confirm_yes = {};
    RECT rc_confirm_no = {};
};

static bool quick_pt_in_rect(const RECT* r, POINT p)
{
    return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom;
}

static RECT quick_shift_rect(const QuickPanelState* f, RECT r)
{
    r.top -= f->scroll_y;
    r.bottom -= f->scroll_y;
    return r;
}

static void quick_panel_layout(QuickPanelState* f)
{
    const int pad = 14;
    const int cpad = 12;
    f->width = 324;
    const int cx0 = pad + cpad, cx1 = f->width - pad - cpad;
    const int top = pad + 40 + 12;
    int cy = top + cpad;
    f->rc_eq = { cx0, cy, cx1, cy + 36 };
    cy += 36 + 8;
    f->rc_preset = { cx0, cy, cx1, cy + 32 };
    f->rc_preset_next = { cx1 - 28, cy, cx1, cy + 32 };
    f->rc_preset_prev = { cx1 - 28 - 8 - 28, cy, cx1 - 28 - 8, cy + 32 };
    cy += 32 + 8;
    f->rc_tone_label = { cx0, cy, cx1, cy + 14 };
    cy += 14 + 4;
    f->rc_preamp = { cx0, cy, cx1, cy + 34 };
    cy += 34 + 8;
    f->rc_bass_gain = { cx0, cy, cx1, cy + 34 };
    cy += 34 + 8;
    f->rc_bass_freq = { cx0, cy, cx1, cy + 34 };
    cy += 34 + 8;
    f->rc_clip = { cx0, cy, cx1, cy + 32 };
    cy += 32 + 8;
    const int half = (cx1 - cx0 - 8) / 2;
    f->rc_record = { cx0, cy, cx0 + half, cy + 34 };
    f->rc_pause = { cx0 + half + 8, cy, cx1, cy + 34 };
    cy += 34 + 8;
    f->rc_discard = { cx0, cy, cx1, cy + 32 };
    f->rc_confirm_yes = { f->rc_discard.right - 116, f->rc_discard.top + 4,
                          f->rc_discard.right - 62, f->rc_discard.bottom - 4 };
    f->rc_confirm_no = { f->rc_discard.right - 58, f->rc_discard.top + 4,
                         f->rc_discard.right - 4, f->rc_discard.bottom - 4 };
    cy += 32 + cpad;
    f->rc_card = { pad, top, f->width - pad, cy };
    int y = f->rc_card.bottom + 10;
    for (int i = 0; i < f->row_count; i++) {
        f->rc_rows[i] = { pad - 4, y, f->width - pad + 4, y + 38 };
        y += 38;
    }
    f->content_h = y + 10;
    f->height = f->content_h;
    f->scroll_max = 0;
    f->scroll_y = 0;
}

static RECT quick_scroll_thumb(const QuickPanelState* f)
{
    const int top = 4, bottom = f->height - 4;
    int th = (int)((long long)(bottom - top) * f->height / (f->content_h > 0 ? f->content_h : 1));
    if (th < 28)
        th = 28;
    if (th > bottom - top)
        th = bottom - top;
    const int travel = (bottom - top) - th;
    const int ty = top + (f->scroll_max > 0 ? (int)((long long)travel * f->scroll_y / f->scroll_max) : 0);
    return { f->width - 7, ty, f->width - 3, ty + th };
}

static bool quick_can_cycle_preset()
{
    return g_profiles.size() > 1;
}

static int quick_panel_hit(const QuickPanelState* f, POINT pt)
{
    if (f->scroll_max > 0 && pt.x >= f->width - 10)
        return QUICK_HIT_SCROLLBAR;
    POINT cp = { pt.x, pt.y + f->scroll_y };
    if (f->confirm_discard) {
        if (quick_pt_in_rect(&f->rc_confirm_yes, cp))
            return QUICK_HIT_CONFIRM_YES;
        if (quick_pt_in_rect(&f->rc_confirm_no, cp))
            return QUICK_HIT_CONFIRM_NO;
        return -1;
    }
    if (g_unsaved && quick_pt_in_rect(&f->rc_discard, cp))
        return QUICK_HIT_DISCARD;
    if (quick_pt_in_rect(&f->rc_eq, cp))
        return QUICK_HIT_EQ;
    if (quick_pt_in_rect(&f->rc_preamp, cp))
        return QUICK_HIT_PREAMP;
    if (quick_pt_in_rect(&f->rc_bass_gain, cp))
        return QUICK_HIT_BASS_GAIN;
    if (quick_pt_in_rect(&f->rc_bass_freq, cp))
        return QUICK_HIT_BASS_FREQ;
    if (quick_can_cycle_preset()) {
        if (quick_pt_in_rect(&f->rc_preset_prev, cp))
            return QUICK_HIT_PRESET_PREV;
        if (quick_pt_in_rect(&f->rc_preset_next, cp))
            return QUICK_HIT_PRESET_NEXT;
    }
    if (quick_pt_in_rect(&f->rc_clip, cp))
        return QUICK_HIT_CLIP;
    if (quick_pt_in_rect(&f->rc_record, cp))
        return QUICK_HIT_RECORD;
    if (recorder_is_recording() && quick_pt_in_rect(&f->rc_pause, cp))
        return QUICK_HIT_PAUSE;
    for (int i = 0; i < f->row_count; i++) {
        if (f->row_id[i] > 0 && quick_pt_in_rect(&f->rc_rows[i], cp))
            return f->row_id[i];
    }
    return -1;
}

static void quick_draw_glyph(HDC dc, const wchar_t* glyph, int l, int t, int r, int b,
                             COLORREF color)
{
    if (!glyph || !*glyph)
        return;
    draw_text(dc, wide_to_utf8(glyph), l, t, r - l, b - t,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_icon_font, color);
}

static void quick_draw_button(HDC dc, RECT r, const char* label, bool accent,
                              bool hover, bool pressed, bool disabled)
{
    COLORREF fill, border, text_color;
    if (disabled) {
        fill = g_theme.control;
        border = g_theme.control_border;
        text_color = g_theme.text2;
    } else if (accent) {
        fill = pressed && hover ? shade_color(g_theme.accent, 0.82f)
               : hover ? shade_color(g_theme.accent, 1.10f) : g_theme.accent;
        border = shade_color(g_theme.accent, 0.78f);
        text_color = g_theme.on_accent;
    } else {
        fill = pressed && hover ? g_theme.control_pressed
               : hover ? g_theme.control_hover : g_theme.control;
        border = g_theme.control_border;
        text_color = g_theme.text;
    }
    fill_round(dc, (float)r.left, (float)r.top, (float)r.right, (float)r.bottom, 4,
               fill, &border);
    draw_text(dc, label, r.left, r.top, r.right - r.left, r.bottom - r.top,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font, text_color);
}

static void quick_draw_slider(HDC dc, RECT r, const char* label, const char* value,
                              double lo, double hi, int hit, const QuickPanelState* f)
{
    const int track_x = r.left;
    const int track_w = r.right - r.left;
    draw_text(dc, label, r.left, r.top, track_w / 2, 16,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    draw_text(dc, value, r.left + track_w / 2, r.top, track_w - track_w / 2, 16,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
    const float cy = (float)(r.top + 24);
    fill_round(dc, (float)track_x, cy - 2, (float)(track_x + track_w), cy + 2, 2,
               g_theme.track);
    const double current = hit == QUICK_HIT_PREAMP ? g_cfg.preamp_db
                         : hit == QUICK_HIT_BASS_GAIN ? g_cfg.lowshelf_gain_db
                         : g_cfg.lowshelf_fc;
    const double frac = hi > lo ? (current - lo) / (hi - lo) : 0.0;
    const float hx = (float)(track_x + clamp_d(frac, 0.0, 1.0) * track_w);
    fill_round(dc, (float)track_x, cy - 2, hx, cy + 2, 2, g_theme.accent);
    draw_thumb(dc, hx, cy, 8.0f, f->hover == hit, f->dragging == hit);
}

static double quick_slider_value_at(const RECT* r, int x, double lo, double hi, double step)
{
    return tray_slider_value((double)x, (double)r->left, (double)(r->right - r->left),
                             lo, hi, step);
}

static void quick_slider_commit(const char* status)
{
    set_status(status);
    if (!g_main_hwnd)
        return;
    refresh_dirty(g_main_hwnd);
    InvalidateRect(g_main_hwnd, nullptr, FALSE);
    schedule_save(g_main_hwnd);
}

// Applies an already mapped tone value exactly like a panel slider drag:
// sets the live config (and the manual preamp) and commits dirty/save.
static void quick_apply_tone_value(int hit, double value)
{
    char buf[96];
    if (hit == QUICK_HIT_PREAMP) {
        g_cfg.preamp_db = value;
        g_manual_preamp_db = g_cfg.preamp_db;
        snprintf(buf, sizeof(buf), "Preamp: %.2f dB", g_cfg.preamp_db);
    } else if (hit == QUICK_HIT_BASS_GAIN) {
        g_cfg.lowshelf_gain_db = value;
        snprintf(buf, sizeof(buf), "Bass gain: %.2f dB", g_cfg.lowshelf_gain_db);
    } else if (hit == QUICK_HIT_BASS_FREQ) {
        g_cfg.lowshelf_fc = value;
        snprintf(buf, sizeof(buf), "Bass freq: %.0f Hz", g_cfg.lowshelf_fc);
    } else {
        return;
    }
    quick_slider_commit(buf);
}

static void quick_apply_slider(QuickPanelState* f, int hit, int x)
{
    if (hit == QUICK_HIT_PREAMP) {
        quick_apply_tone_value(hit, quick_slider_value_at(&f->rc_preamp, x, kPreampMin,
                                                          kPreampMax, kPreampStep));
    } else if (hit == QUICK_HIT_BASS_GAIN) {
        quick_apply_tone_value(hit, quick_slider_value_at(&f->rc_bass_gain, x, kBassGainMin,
                                                          kBassGainMax, kBassGainStep));
    } else if (hit == QUICK_HIT_BASS_FREQ) {
        quick_apply_tone_value(hit, quick_slider_value_at(&f->rc_bass_freq, x, kBassFreqMin,
                                                          kBassFreqMax, kBassFreqStep));
    }
}

static void quick_panel_paint(QuickPanelState* f, HDC dc, int w, int h)
{
    (void)w;
    (void)h;
    fill_round(dc, 0, 0, (float)f->width, (float)f->height, 12, g_theme.card,
               &g_theme.card_border);
    const int saved = SaveDC(dc);
    IntersectClipRect(dc, px(1), px(1), px((float)f->width - 1),
                      px((float)f->height - 1));

    const int pad = 14;
    const int tile = 32;
    RECT rTile = quick_shift_rect(f, { pad, pad, pad + tile, pad + tile });
    fill_round(dc, (float)rTile.left, (float)rTile.top, (float)rTile.right,
               (float)rTile.bottom, 8, g_theme.accent);
    quick_draw_glyph(dc, L"\uE767", rTile.left, rTile.top, rTile.right, rTile.bottom,
                     g_theme.on_accent);
    const int tx = pad + tile + 10;
    const bool recording = recorder_is_recording();
    const bool paused = recorder_is_paused();
    char status[32];
    COLORREF status_color = g_theme.text2;
    if (recording) {
        if (paused) {
            snprintf(status, sizeof(status), "Paused");
            status_color = g_theme.yellow;
        } else {
            int secs = (int)recorder_elapsed_seconds();
            snprintf(status, sizeof(status), "REC %02d:%02d", secs / 60, secs % 60);
            status_color = g_theme.red;
        }
    } else if (g_cfg.enabled) {
        snprintf(status, sizeof(status), "EQ on");
        status_color = g_theme.accent;
    } else {
        snprintf(status, sizeof(status), "Bypassed");
        status_color = g_theme.text2;
    }
    const int status_w = 96;
    RECT rTitle = quick_shift_rect(f, { tx, pad + 1, f->width - pad - status_w, pad + 19 });
    draw_text(dc, "LightAPO", rTitle.left, rTitle.top, rTitle.right - rTitle.left,
              rTitle.bottom - rTitle.top, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
              g_title_font, g_theme.text);
    RECT rVersion = quick_shift_rect(f, { tx, pad + 19, f->width - pad, pad + 34 });
    draw_text(dc, "v" LIGHTAPO_VERSION_ANSI, rVersion.left, rVersion.top,
              rVersion.right - rVersion.left, rVersion.bottom - rVersion.top,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    RECT rStatus = quick_shift_rect(f, { f->width - pad - status_w, pad + 2,
                                         f->width - pad, pad + 18 });
    draw_text(dc, status, rStatus.left, rStatus.top, rStatus.right - rStatus.left,
              rStatus.bottom - rStatus.top, DT_RIGHT | DT_VCENTER | DT_SINGLELINE,
              g_small_bold_font, status_color);

    const RECT card = quick_shift_rect(f, f->rc_card);
    fill_round(dc, (float)card.left, (float)card.top, (float)card.right,
               (float)card.bottom, 8, g_theme.bg, &g_theme.card_border);

    RECT rEq = quick_shift_rect(f, f->rc_eq);
    quick_draw_button(dc, rEq, g_cfg.enabled ? "EQ On" : "Bypassed", g_cfg.enabled,
                      f->hover == QUICK_HIT_EQ, f->pressed == QUICK_HIT_EQ, false);

    RECT rPreset = quick_shift_rect(f, f->rc_preset);
    draw_text(dc, "Preset", rPreset.left, rPreset.top, 54, rPreset.bottom - rPreset.top,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_small_font, g_theme.text2);
    const int value_l = rPreset.left + 56;
    const int value_r = quick_shift_rect(f, f->rc_preset_prev).left - 8;
    std::string preset_label = g_profile.empty() ? std::string("Default") : g_profile;
    const int preset_w = value_r - value_l;
    if (g_unsaved) {
        const int suffix_w = 14;
        int name_w = preset_w - suffix_w;
        if (name_w < 0)
            name_w = 0;
        draw_text(dc, preset_label, value_l, rPreset.top, name_w,
                  rPreset.bottom - rPreset.top,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
        draw_text(dc, " *", value_l + name_w, rPreset.top, suffix_w,
                  rPreset.bottom - rPreset.top, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                  g_font, g_theme.text);
    } else {
        draw_text(dc, preset_label, value_l, rPreset.top, preset_w,
                  rPreset.bottom - rPreset.top,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
    }
    const bool can_cycle = quick_can_cycle_preset();
    for (int i = 0; i < 2; i++) {
        const int hit = i == 0 ? QUICK_HIT_PRESET_PREV : QUICK_HIT_PRESET_NEXT;
        RECT rb = quick_shift_rect(f, i == 0 ? f->rc_preset_prev : f->rc_preset_next);
        const bool hot = can_cycle && f->hover == hit;
        const bool down = can_cycle && f->pressed == hit && hot;
        COLORREF fill = !can_cycle ? g_theme.control
                        : down ? g_theme.control_pressed
                        : hot ? g_theme.control_hover : g_theme.control;
        fill_round(dc, (float)rb.left, (float)rb.top, (float)rb.right, (float)rb.bottom,
                   4, fill, &g_theme.control_border);
        quick_draw_glyph(dc, i == 0 ? L"\uE76B" : L"\uE76C", rb.left, rb.top, rb.right,
                         rb.bottom, can_cycle ? g_theme.text : g_theme.text2);
    }

    const RECT rTone = quick_shift_rect(f, f->rc_tone_label);
    draw_text(dc, "TONE", rTone.left, rTone.top, rTone.right - rTone.left,
              rTone.bottom - rTone.top, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
              g_small_bold_font, g_theme.text2);
    char value_buf[32];
    snprintf(value_buf, sizeof(value_buf), "%.2f dB", g_cfg.preamp_db);
    quick_draw_slider(dc, quick_shift_rect(f, f->rc_preamp), "Preamp", value_buf,
                      kPreampMin, kPreampMax, QUICK_HIT_PREAMP, f);
    snprintf(value_buf, sizeof(value_buf), "%.2f dB", g_cfg.lowshelf_gain_db);
    quick_draw_slider(dc, quick_shift_rect(f, f->rc_bass_gain), "Bass gain", value_buf,
                      kBassGainMin, kBassGainMax, QUICK_HIT_BASS_GAIN, f);
    snprintf(value_buf, sizeof(value_buf), "%.0f Hz", g_cfg.lowshelf_fc);
    quick_draw_slider(dc, quick_shift_rect(f, f->rc_bass_freq), "Bass freq", value_buf,
                      kBassFreqMin, kBassFreqMax, QUICK_HIT_BASS_FREQ, f);

    RECT rClip = quick_shift_rect(f, f->rc_clip);
    if (f->hover == QUICK_HIT_CLIP)
        fill_round(dc, (float)rClip.left, (float)rClip.top, (float)rClip.right,
                   (float)rClip.bottom, 6,
                   blend_color(g_theme.bg, g_theme.text, g_dark ? 0.08f : 0.04f));
    draw_text(dc, "Auto clip", rClip.left + 8, rClip.top, rClip.right - 56 - (rClip.left + 8),
              rClip.bottom - rClip.top, DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font,
              g_theme.text);
    draw_switch(dc, rClip.right - 48, rClip.top + 6, g_clip_guard, false);

    RECT rRec = quick_shift_rect(f, f->rc_record);
    RECT rPause = quick_shift_rect(f, f->rc_pause);
    quick_draw_button(dc, rRec, recording ? "Stop" : "Record", !recording,
                      f->hover == QUICK_HIT_RECORD, f->pressed == QUICK_HIT_RECORD, false);
    quick_draw_button(dc, rPause, paused ? "Resume" : "Pause", false,
                      recording && f->hover == QUICK_HIT_PAUSE,
                      recording && f->pressed == QUICK_HIT_PAUSE, !recording);

    RECT rDiscard = quick_shift_rect(f, f->rc_discard);
    if (f->confirm_discard && g_unsaved) {
        fill_round(dc, (float)rDiscard.left, (float)rDiscard.top, (float)rDiscard.right,
                   (float)rDiscard.bottom, 4, g_theme.control, &g_theme.control_border);
        RECT yes = quick_shift_rect(f, f->rc_confirm_yes);
        RECT no = quick_shift_rect(f, f->rc_confirm_no);
        draw_text(dc, "Are you sure?", rDiscard.left + 10, rDiscard.top,
                  yes.left - 4 - (rDiscard.left + 10), rDiscard.bottom - rDiscard.top,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
        COLORREF yfill = f->hover == QUICK_HIT_CONFIRM_YES
                             ? shade_color(g_theme.accent, 1.10f) : g_theme.accent;
        fill_round(dc, (float)yes.left, (float)yes.top, (float)yes.right, (float)yes.bottom,
                   4, yfill, &g_theme.accent);
        draw_text(dc, "Yes", yes.left, yes.top, yes.right - yes.left, yes.bottom - yes.top,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font, g_theme.on_accent);
        const bool no_hot = f->hover == QUICK_HIT_CONFIRM_NO;
        fill_round(dc, (float)no.left, (float)no.top, (float)no.right, (float)no.bottom, 4,
                   no_hot ? g_theme.control_hover : g_theme.bg,
                   no_hot ? &g_theme.accent : &g_theme.control_border);
        draw_text(dc, "No", no.left, no.top, no.right - no.left, no.bottom - no.top,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_button_font, g_theme.text);
    } else {
        draw_plain_button(dc, rDiscard.left, rDiscard.top, rDiscard.right, rDiscard.bottom,
                          "Discard changes", g_unsaved && f->hover == QUICK_HIT_DISCARD,
                          g_unsaved && f->pressed == QUICK_HIT_DISCARD, !g_unsaved);
    }

    for (int i = 0; i < f->row_count; i++) {
        const int id = f->row_id[i];
        const RECT r = quick_shift_rect(f, f->rc_rows[i]);
        if (f->hover == id)
            fill_round(dc, (float)r.left, (float)r.top + 1, (float)r.right,
                       (float)r.bottom - 1, 6,
                       blend_color(g_theme.card, g_theme.text, g_dark ? 0.10f : 0.05f));
        quick_draw_glyph(dc, f->row_glyph[i], r.left + 10, r.top, r.left + 34, r.bottom,
                         g_theme.text2);
        draw_text(dc, f->row_label[i], r.left + 40, r.top, r.right - 10 - (r.left + 40),
                  r.bottom - r.top,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, g_font,
                  g_theme.text);
    }

    RestoreDC(dc, saved);
    if (f->scroll_max > 0) {
        fill_round(dc, (float)(f->width - 6), 4.0f, (float)(f->width - 2),
                   (float)(f->height - 4), 2,
                   blend_color(g_theme.card, g_theme.card_border, 0.6f));
        RECT th = quick_scroll_thumb(f);
        fill_round(dc, (float)th.left, (float)th.top, (float)th.right, (float)th.bottom, 2,
                   blend_color(g_theme.text2, g_theme.card, 0.25f));
    }
}

static void quick_panel_scroll_set(QuickPanelState* f, int y)
{
    if (y < 0) y = 0;
    if (y > f->scroll_max) y = f->scroll_max;
    f->scroll_y = y;
}

static void quick_panel_scroll_drag(QuickPanelState* f, int mouse_y)
{
    const int top = 4, bottom = f->height - 4;
    RECT th = quick_scroll_thumb(f);
    const int th_h = th.bottom - th.top;
    const int travel = (bottom - top) - th_h;
    if (travel <= 0 || f->scroll_max <= 0) {
        f->scroll_y = 0;
        return;
    }
    int ny = mouse_y - f->scroll_drag_off - top;
    if (ny < 0) ny = 0;
    if (ny > travel) ny = travel;
    f->scroll_y = (int)((long long)ny * f->scroll_max / travel);
}

static void quick_panel_request_close(QuickPanelState* f, HWND hwnd)
{
    if (f->done)
        return;
    f->done = true;
    PostMessageA(hwnd, WM_CLOSE, 0, 0);
}

static void quick_cycle_profile(int direction)
{
    const int n = (int)g_profiles.size();
    if (n < 2 || !g_main_hwnd)
        return;
    int idx = -1;
    for (int i = 0; i < n; i++) {
        if (_stricmp(g_profiles[i].c_str(), g_profile.c_str()) == 0) {
            idx = i;
            break;
        }
    }
    if (idx < 0)
        idx = direction > 0 ? -1 : 0;
    idx = (idx + direction + n) % n;
    select_profile(g_main_hwnd, g_profiles[idx]);
}

static void quick_refresh()
{
    if (g_main_hwnd) {
        check_external_config_change(g_main_hwnd);
        InvalidateRect(g_main_hwnd, nullptr, FALSE);
    }
    scan_profile_dir();
}

// LightLink bus: publishes the GUI state and runs hub commands with the same
// actions as the tray quick panel and main window controls.
static void lightlink_publish_state()
{
    if (!g_lightlink_ready)
        return;
    LightLinkState state;
    lightlink_state_clear(&state);
    const bool recording = recorder_is_recording();
    double elapsed = recording ? recorder_elapsed_seconds() : 0.0;
    if (elapsed < 0.0)
        elapsed = 0.0;
    lightlink_state_set(&state, "enabled", g_cfg.enabled ? "1" : "0");
    lightlink_state_set(&state, "preset", g_profile.c_str());
    lightlink_state_set(&state, "dirty", g_unsaved ? "1" : "0");
    lightlink_state_set(&state, "limiter", g_cfg.limiter_enabled ? "1" : "0");
    // TIMER_METER may be stopped while hidden (limiter on), which would freeze
    // the cached GR; read the shared meter directly, but publish 0 when it is
    // stale (>=250 ms, e.g. APO silent-decayed and no longer publishing)
    // instead of the frozen fallback, which would read as perpetual GR.
    float gr_db = 0.0f;
    if (g_meter && g_meter->magic == LIGHTEQ_METER_MAGIC && g_meter->active) {
        LONG tick = InterlockedCompareExchange(&g_meter->update_tick, 0, 0);
        LONG age = (LONG)((DWORD)GetTickCount() - (DWORD)tick);
        if (age >= 0 && age < 250)
            gr_db = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->limiter_gr_bits, 0, 0));
    }
    int gr_tenths = static_cast<int>(std::lround(gr_db * 10.0f));
    if (!g_cfg.limiter_enabled || gr_tenths > 0)
        gr_tenths = 0;
    lightlink_state_set_int(&state, "gr_db", gr_tenths);
    int preset_index = -1;
    for (int i = 0; i < (int)g_profiles.size(); i++) {
        if (_stricmp(g_profiles[i].c_str(), g_profile.c_str()) == 0) {
            preset_index = i;
            break;
        }
    }
    lightlink_state_set_int(&state, "preset_index", preset_index);
    lightlink_state_set_int(&state, "preset_count", (long long)g_profiles.size());
    lightlink_state_set_int(&state, "preamp_x100",
                            (long long)std::lround(g_cfg.preamp_db * 100.0));
    lightlink_state_set_int(&state, "bass_gain_x100",
                            (long long)std::lround(g_cfg.lowshelf_gain_db * 100.0));
    lightlink_state_set_int(&state, "bass_freq",
                            (long long)std::lround(g_cfg.lowshelf_fc));
    lightlink_state_set(&state, "auto_clip", g_clip_guard ? "1" : "0");
    lightlink_state_set(&state, "recording", recording ? "1" : "0");
    lightlink_state_set(&state, "recording_paused", (recording && recorder_is_paused()) ? "1" : "0");
    lightlink_state_set_int(&state, "recording_seconds", (long long)elapsed);
    lightlink_state_set(&state, "visible", g_silent ? "0" : "1");
    // Publish only on a serialized-state change (fields never carry the
    // reserved "updated" key), with a 2 s heartbeat (inside the hub's 4 s
    // TTL) so peers can still tell a live idle app from a dead one and a
    // deleted state file heals without flapping.
    static LightLinkState last_state;
    static bool last_valid = false;
    static ULONGLONG last_tick = 0;
    const ULONGLONG now = GetTickCount64();
    if (last_valid && last_state.count == state.count && now - last_tick < 2000) {
        bool same = true;
        for (int i = 0; i < state.count; i++) {
            if (strcmp(last_state.fields[i].key, state.fields[i].key) != 0 ||
                strcmp(last_state.fields[i].value, state.fields[i].value) != 0) {
                same = false;
                break;
            }
        }
        if (same)
            return;
    }
    if (lightlink_publish("apo", &state)) {
        last_state = state;
        last_valid = true;
        last_tick = now;
    }
}

static void lightlink_handle_command(const char* cmd, const char* arg, void* user)
{
    (void)user;
    // Ignore commands until the main window exists or while a modal prompt disables it.
    if (!cmd || !g_main_hwnd || !IsWindow(g_main_hwnd) || !IsWindowEnabled(g_main_hwnd))
        return;
    HWND hwnd = g_main_hwnd;
    if (strcmp(cmd, "preset_set") == 0) {
        const char* text = arg ? arg : "";
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);
        if (end == text || value < 0 || value >= (long)g_profiles.size())
            return;
        std::string name = g_profiles[(size_t)value];
        select_profile(hwnd, name);
    } else if (strcmp(cmd, "preset_next") == 0 || strcmp(cmd, "preset_prev") == 0) {
        if (g_profiles.size() < 2)
            return;
        quick_cycle_profile(strcmp(cmd, "preset_next") == 0 ? 1 : -1);
    } else if (strcmp(cmd, "preamp_set") == 0 || strcmp(cmd, "bass_gain_set") == 0 ||
               strcmp(cmd, "bass_freq_set") == 0) {
        const char* text = arg ? arg : "";
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);
        if (end == text)
            return;
        if (strcmp(cmd, "preamp_set") == 0) {
            quick_apply_tone_value(QUICK_HIT_PREAMP,
                tray_slider_clamp_value((double)value / 100.0, kPreampMin, kPreampMax,
                                        kPreampStep));
        } else if (strcmp(cmd, "bass_gain_set") == 0) {
            quick_apply_tone_value(QUICK_HIT_BASS_GAIN,
                tray_slider_clamp_value((double)value / 100.0, kBassGainMin, kBassGainMax,
                                        kBassGainStep));
        } else {
            quick_apply_tone_value(QUICK_HIT_BASS_FREQ,
                tray_slider_clamp_value((double)value, kBassFreqMin, kBassFreqMax,
                                        kBassFreqStep));
        }
    } else if (strcmp(cmd, "discard_changes") == 0) {
        if (g_unsaved) {
            std::string name = g_profile;
            select_profile(hwnd, name);
        }
    } else if (strcmp(cmd, "refresh") == 0) {
        quick_refresh();
    } else if (strcmp(cmd, "toggle_eq") == 0) {
        toggle_eq(hwnd);
    } else if (strcmp(cmd, "toggle_limiter") == 0) {
        tray_set_limiter_enabled(hwnd, !g_cfg.limiter_enabled);
    } else if (strcmp(cmd, "toggle_auto_clip") == 0) {
        toggle_clip_guard(hwnd);
    } else if (strcmp(cmd, "record_toggle") == 0) {
        if (recorder_is_recording())
            finish_recording_ui(hwnd, true, true, false);
        else
            toggle_recording(hwnd, false);
    } else if (strcmp(cmd, "record_pause_toggle") == 0) {
        toggle_recording_pause(hwnd);
    } else if (strcmp(cmd, "show_window") == 0) {
        tray_show_window(hwnd);
    } else {
        return;
    }
    lightlink_publish_state();
}

// Real quick-panel message handler; the window proc only resolves the state
// pointer, so the windowless flow harness can drive the same code directly.
static LRESULT quick_panel_dispatch(QuickPanelState* f, HWND hwnd, UINT msg, WPARAM wp,
                                    LPARAM lp)
{
    if (!f)
        return DefWindowProcA(hwnd, msg, wp, lp);
    switch (msg) {
    case WM_NCHITTEST:
        return HTCLIENT;
    case WM_SETCURSOR:
        SetCursor(LoadCursorA(nullptr, IDC_ARROW));
        return TRUE;
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATE:
        if (f->armed && LOWORD(wp) == WA_INACTIVE && !f->done)
            quick_panel_request_close(f, hwnd);
        return 0;
    case WM_CAPTURECHANGED:
        if (f->armed && !f->done && (HWND)lp != hwnd)
            quick_panel_request_close(f, hwnd);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        HDC dc = BeginPaint(hwnd, &ps);
        GetClientRect(hwnd, &rc);
        const int w = rc.right - rc.left;
        const int h = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, w > 0 ? w : 1, h > 0 ? h : 1);
        HGDIOBJ old = SelectObject(mem, bmp);
        quick_panel_paint(f, mem, w, h);
        BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        SetCursor(LoadCursorA(nullptr, IDC_ARROW));
        POINT pt = { (LONG)std::lround((short)LOWORD(lp) / g_scale),
                     (LONG)std::lround((short)HIWORD(lp) / g_scale) };
        if (f->dragging == QUICK_HIT_SCROLLBAR) {
            quick_panel_scroll_drag(f, pt.y);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (f->dragging == QUICK_HIT_PREAMP || f->dragging == QUICK_HIT_BASS_GAIN ||
            f->dragging == QUICK_HIT_BASS_FREQ) {
            quick_apply_slider(f, f->dragging, pt.x);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        RECT cr = { 0, 0, f->width, f->height };
        const int hit = quick_pt_in_rect(&cr, pt) ? quick_panel_hit(f, pt) : -1;
        if (hit != f->hover) {
            f->hover = hit;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { (LONG)std::lround((short)LOWORD(lp) / g_scale),
                     (LONG)std::lround((short)HIWORD(lp) / g_scale) };
        RECT cr = { 0, 0, f->width, f->height };
        if (!quick_pt_in_rect(&cr, pt)) {
            quick_panel_request_close(f, hwnd);
            return 0;
        }
        const int hit = quick_panel_hit(f, pt);
        if (hit == QUICK_HIT_SCROLLBAR) {
            RECT th = quick_scroll_thumb(f);
            if (quick_pt_in_rect(&th, pt))
                f->scroll_drag_off = pt.y - th.top;
            else {
                f->scroll_drag_off = (th.bottom - th.top) / 2;
                quick_panel_scroll_drag(f, pt.y);
            }
            f->dragging = QUICK_HIT_SCROLLBAR;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (hit == QUICK_HIT_PREAMP || hit == QUICK_HIT_BASS_GAIN ||
            hit == QUICK_HIT_BASS_FREQ) {
            f->pressed = hit;
            f->dragging = hit;
            f->hover = hit;
            SetCapture(hwnd);
            quick_apply_slider(f, hit, pt.x);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        f->pressed = hit;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN: {
        POINT pt = { (LONG)std::lround((short)LOWORD(lp) / g_scale),
                     (LONG)std::lround((short)HIWORD(lp) / g_scale) };
        RECT cr = { 0, 0, f->width, f->height };
        if (!quick_pt_in_rect(&cr, pt))
            quick_panel_request_close(f, hwnd);
        return 0;
    }
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP: {
        POINT pt = { (LONG)std::lround((short)LOWORD(lp) / g_scale),
                     (LONG)std::lround((short)HIWORD(lp) / g_scale) };
        RECT cr = { 0, 0, f->width, f->height };
        if (!quick_pt_in_rect(&cr, pt))
            quick_panel_request_close(f, hwnd);
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT pt = { (LONG)std::lround((short)LOWORD(lp) / g_scale),
                     (LONG)std::lround((short)HIWORD(lp) / g_scale) };
        RECT cr = { 0, 0, f->width, f->height };
        if (f->dragging == QUICK_HIT_SCROLLBAR) {
            f->dragging = -1;
            return 0;
        }
        if (f->dragging == QUICK_HIT_PREAMP || f->dragging == QUICK_HIT_BASS_GAIN ||
            f->dragging == QUICK_HIT_BASS_FREQ) {
            const int dragging = f->dragging;
            f->dragging = -1;
            f->pressed = -1;
            quick_apply_slider(f, dragging, pt.x);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (!quick_pt_in_rect(&cr, pt)) {
            quick_panel_request_close(f, hwnd);
            return 0;
        }
        const int hit = quick_panel_hit(f, pt);
        f->pressed = -1;
        if (f->confirm_discard) {
            if (hit == QUICK_HIT_CONFIRM_YES && g_main_hwnd)
                select_profile(g_main_hwnd, g_profile);
            f->confirm_discard = false;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (hit == QUICK_HIT_DISCARD && g_unsaved) {
            f->confirm_discard = true;
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_EQ && g_main_hwnd) {
            toggle_eq(g_main_hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_PRESET_PREV) {
            quick_cycle_profile(-1);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_PRESET_NEXT) {
            quick_cycle_profile(1);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_CLIP && g_main_hwnd) {
            toggle_clip_guard(g_main_hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_RECORD && g_main_hwnd) {
            const bool stopping = recorder_is_recording();
            if (stopping) {
                // Close/release the captured quick panel before the async
                // stop starts; the main window reports save completion.
                f->done = true;
                if (hwnd) {
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    PostMessageA(hwnd, WM_CLOSE, 0, 0);
                }
            }
            tray_toggle_record(g_main_hwnd);
            if (!stopping)
                InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_HIT_PAUSE && g_main_hwnd) {
            toggle_recording_pause(g_main_hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_ROW_REFRESH) {
            quick_refresh();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == QUICK_ROW_OPEN) {
            f->chosen = hit;
            f->done = true;
            PostMessageA(hwnd, WM_CLOSE, 0, 0);
        } else {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT sp = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &sp);
        POINT pt = { (LONG)std::lround(sp.x / g_scale), (LONG)std::lround(sp.y / g_scale) };
        g_wheel_accum += GET_WHEEL_DELTA_WPARAM(wp);
        const int steps = g_wheel_accum / WHEEL_DELTA;
        g_wheel_accum -= steps * WHEEL_DELTA;
        if (steps == 0)
            return 0;
        const int hit = quick_panel_hit(f, pt);
        if (hit == QUICK_HIT_PREAMP || hit == QUICK_HIT_BASS_GAIN ||
            hit == QUICK_HIT_BASS_FREQ) {
            if (hit == QUICK_HIT_PREAMP) {
                quick_apply_tone_value(hit, clamp_d(g_cfg.preamp_db + steps * kPreampStep,
                                                    kPreampMin, kPreampMax));
            } else if (hit == QUICK_HIT_BASS_GAIN) {
                quick_apply_tone_value(hit, clamp_d(g_cfg.lowshelf_gain_db + steps * kBassGainStep,
                                                    kBassGainMin, kBassGainMax));
            } else {
                quick_apply_tone_value(hit, clamp_d(g_cfg.lowshelf_fc + steps * kBassFreqStep,
                                                    kBassFreqMin, kBassFreqMax));
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (f->scroll_max <= 0)
            return 0;
        quick_panel_scroll_set(f, f->scroll_y + (steps > 0 ? -48 : 48) * (steps > 0 ? steps : -steps));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_TIMER:
        if (wp == QUICK_TIMER_WATCH) {
            if (f->armed && !f->done && GetForegroundWindow() != hwnd &&
                GetCapture() != hwnd)
                quick_panel_request_close(f, hwnd);
        } else if (wp == QUICK_TIMER_SYNC) {
            if (!f->done) {
                if (f->confirm_discard && !g_unsaved)
                    f->confirm_discard = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            if (f->confirm_discard) {
                f->confirm_discard = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                quick_panel_request_close(f, hwnd);
            }
        } else if (wp == VK_UP || wp == VK_PRIOR) {
            quick_panel_scroll_set(f, f->scroll_y - (wp == VK_PRIOR ? 200 : 48));
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (wp == VK_DOWN || wp == VK_NEXT) {
            quick_panel_scroll_set(f, f->scroll_y + (wp == VK_NEXT ? 200 : 48));
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (wp == VK_HOME) {
            quick_panel_scroll_set(f, 0);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (wp == VK_END) {
            quick_panel_scroll_set(f, f->scroll_max);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_CLOSE:
        f->done = true;
        ReleaseCapture();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, QUICK_TIMER_SYNC);
        KillTimer(hwnd, QUICK_TIMER_WATCH);
        f->done = true;
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK quick_panel_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    QuickPanelState* f = (QuickPanelState*)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    if (msg == WM_NCCREATE) {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        f = (QuickPanelState*)cs->lpCreateParams;
        f->hwnd = hwnd;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)f);
        return TRUE;
    }
    return quick_panel_dispatch(f, hwnd, msg, wp, lp);
}

static int show_tray_quick_panel(POINT anchor)
{
    static bool registered = false;
    static bool open = false;
    if (open)
        return 0;
    const std::string cls = lighteq_dev_class_a("LightAPOTrayFlyout");
    if (!registered) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof(wc));
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = quick_panel_proc;
        wc.hInstance = GetModuleHandleA(nullptr);
        wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        wc.lpszClassName = cls.c_str();
        if (!RegisterClassA(&wc))
            return 0;
        registered = true;
    }

    QuickPanelState f;
    f.hover = -1;
    f.pressed = -1;
    f.dragging = -1;
    // Suite-wide rule: the bottom row of every Light tray quick panel is "Open Light<app>".
    f.row_id[0] = QUICK_ROW_REFRESH;
    f.row_label[0] = "Refresh";
    f.row_glyph[0] = L"\uE72C";
    f.row_id[1] = QUICK_ROW_OPEN;
    f.row_label[1] = "Open LightAPO";
    f.row_glyph[1] = L"\uE8A7";
    f.row_count = 2;
    quick_panel_layout(&f);

    RECT work;
    HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoA(mon, &mi)) {
        work = mi.rcWork;
    } else if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        work.left = 0;
        work.top = 0;
        work.right = GetSystemMetrics(SM_CXSCREEN);
        work.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    const int margin = px(8.0f);
    int max_h = (work.bottom - work.top) - margin * 2;
    if (max_h < px(200.0f))
        max_h = work.bottom - work.top;
    int phys_w = px((float)f.width);
    int phys_h = px((float)f.height);
    if (phys_h > max_h) {
        f.height = (int)std::lround((double)max_h / g_scale);
        if (f.height < 1)
            f.height = 1;
        f.scroll_max = f.content_h - f.height;
        if (f.scroll_max < 0)
            f.scroll_max = 0;
        f.scroll_y = 0;
        phys_h = px((float)f.height);
    }

    HWND hwnd = CreateWindowExA(WS_EX_TOOLWINDOW, cls.c_str(), "LightAPO", WS_POPUP | WS_CLIPCHILDREN,
                                0, 0, phys_w, phys_h, nullptr, nullptr,
                                GetModuleHandleA(nullptr), &f);
    if (!hwnd)
        return 0;
    open = true;
    HRGN rgn = CreateRoundRectRgn(0, 0, phys_w + 1, phys_h + 1, px(24.0f), px(24.0f));
    if (rgn)
        SetWindowRgn(hwnd, rgn, TRUE);

    int x = work.right - phys_w - margin;
    int y = work.bottom - phys_h - margin;
    if (x < work.left)
        x = work.left;
    if (x + phys_w > work.right)
        x = work.right - phys_w;
    if (y < work.top)
        y = work.top;
    if (y + phys_h > work.bottom)
        y = work.bottom - phys_h;

    SetWindowPos(hwnd, HWND_TOPMOST, x, y, phys_w, phys_h, SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    SetCapture(hwnd);
    // Captured windows receive no WM_SETCURSOR: set the arrow explicitly.
    SetCursor(LoadCursorA(nullptr, IDC_ARROW));
    f.armed = true;
    SetTimer(hwnd, QUICK_TIMER_WATCH, 200, nullptr);
    SetTimer(hwnd, QUICK_TIMER_SYNC, 500, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);

    MSG msg;
    bool saw_quit = false;
    UINT quit_code = 0;
    while (!f.done) {
        const BOOL got = GetMessageA(&msg, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0) {
                saw_quit = true;
                quit_code = (UINT)msg.wParam;
            }
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    ReleaseCapture();
    if (IsWindow(hwnd))
        DestroyWindow(hwnd);
    open = false;
    if (saw_quit)
        PostQuitMessage((int)quit_code);
    return f.chosen;
}

static void show_tray_quick_panel_choice(HWND hwnd, POINT anchor)
{
    const int chosen = show_tray_quick_panel(anchor);
    if (chosen == QUICK_ROW_OPEN)
        tray_show_window(hwnd);
}

// Hidden or minimized, nothing is drawn. TIMER_METER then only matters for
// Auto clip, which applies only with the guard on and the limiter off; Auto
// clip ignores clips older than 250 ms, so that slow interval stays at 200 ms
// and the timer is stopped entirely when Auto clip does not apply (the tray,
// quick panel, mixer limiter, preset loads and LightLink commands re-arm it
// through this function whenever clip/limiter state changes). TIMER_RECORDER
// only runs while recording (it still has to notice an unexpected stop).
static void set_ui_timers(HWND hwnd, bool visible)
{
    if (!hwnd)
        return;
    const bool auto_clip_needs_meter = g_clip_guard && !g_cfg.limiter_enabled;
    if (visible || auto_clip_needs_meter)
        SetTimer(hwnd, TIMER_METER, visible ? 33 : 200, nullptr);
    else
        KillTimer(hwnd, TIMER_METER);
    if (recorder_is_recording() || g_rec_stop_pending)
        SetTimer(hwnd, TIMER_RECORDER, visible ? 33 : 200, nullptr);
    else
        KillTimer(hwnd, TIMER_RECORDER);
    // The embedded Mixer owns its own 33 ms level / 1 s session timers.
    mixer_set_embedded_active(visible);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (g_msg_taskbar_created && msg == g_msg_taskbar_created) {
        if (!g_silent)
            add_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
        return 0;
    }

    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE) {
            refresh_settings_cache();
            if (g_view == 1 || g_view == 3)
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_CREATE:
        g_main_hwnd = hwnd;
        open_meter_shared();
        if (!g_silent)
            add_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
        set_ui_timers(hwnd, false);
        SetTimer(hwnd, TIMER_UPDATE_START, 4500, nullptr);
        SetTimer(hwnd, TIMER_UPDATE_POLL, 1800000, nullptr);
        SetTimer(hwnd, TIMER_CONFIG_WATCH, 1000, nullptr);
        // Poll hub commands quickly (150 ms) so LightSuite controls feel
        // immediate; lightlink_publish_state() is change-gated with a 2 s
        // heartbeat, so the extra ticks do not write the state file.
        SetTimer(hwnd, TIMER_LINK, 150, nullptr);
        lightlink_publish_state();
        if (!lighteq_dev_mode() && !RegisterHotKey(hwnd, kRecHotkeyId, kRecHotkeyMods, kRecHotkeyVk))
            log_line("recorder hotkey Ctrl+Alt+R is already in use");
        return 0;

    case WM_HOTKEY:
        if (wp == kRecHotkeyId) {
            tray_toggle_record(hwnd);
            if (recorder_is_recording())
                show_native_notification(hwnd, "Recording started",
                                         std::string(recorder_source_name(g_rec_source) +
                                                     "\nCtrl+Alt+R stops and copies the file.").c_str());
        }
        return 0;

    case WM_UPDATE_RESULT: {
        UpdateResult* res = (UpdateResult*)lp;
        if (res) {
            handle_update_result(hwnd, res);
            delete res;
        }
        return 0;
    }

    case WM_UPDATE_PROGRESS: {
        int stage = (int)wp;
        if (stage >= UPDATE_STAGE_IDLE && stage <= UPDATE_STAGE_INSTALLING &&
            g_update_stage != UPDATE_STAGE_IDLE) {
            g_update_stage = stage;
            g_update_percent = (int)lp;
            if (stage == UPDATE_STAGE_DOWNLOADING || stage == UPDATE_STAGE_VERIFYING ||
                stage == UPDATE_STAGE_INSTALLING)
                g_update_install_error.clear();
            if (g_view == 1)
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_UPDATE_INSTALL_RESULT: {
        UpdateInstallResult* res = (UpdateInstallResult*)lp;
        if (res) {
            handle_update_install_result(hwnd, res);
            delete res;
        }
        return 0;
    }

    case WM_SHOW_EXISTING:
        tray_show_window(hwnd);
        return 0;

    case WM_SHOWWINDOW:
        set_ui_timers(hwnd, wp && !IsIconic(hwnd));
        break;

    case WM_SIZE:
        set_ui_timers(hwnd, wp != SIZE_MINIMIZED && IsWindowVisible(hwnd));
        break;

    case WM_TRAY_CALLBACK:
        switch (LOWORD(lp)) {
        case WM_LBUTTONUP:
            if (GetTickCount() - g_last_tray_dblclick > GetDoubleClickTime()) {
                GetCursorPos(&g_tray_click_pt);
                SetTimer(hwnd, TIMER_TRAY_CLICK, GetDoubleClickTime(), nullptr);
            }
            break;
        case WM_LBUTTONDBLCLK:
            KillTimer(hwnd, TIMER_TRAY_CLICK);
            g_last_tray_dblclick = GetTickCount();
            tray_show_window(hwnd);
            break;
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            KillTimer(hwnd, TIMER_TRAY_CLICK);
            present_tray_menu(hwnd);
            break;
        }
        return 0;

    case WM_COMMAND:
        // Setup asks for a clean exit: it ends a recording and restores apps muted by solo.
        if (LOWORD(wp) == TRAY_ID_QUIT) {
            g_really_quit = true;
            DestroyWindow(hwnd);
        }
        return 0;

    case WM_CLOSE:
        if (!g_really_quit && g_minimize_on_close) {
            ShowWindow(hwnd, SW_HIDE);
            return 0;
        }
        g_really_quit = true;
        DestroyWindow(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        // Per-paint surface on purpose: a long-lived DC breaks the fresh
        // Gdiplus::Graphics objects used by the band curve / meters (they draw
        // nothing while the cached-graphics DC stays alive). Do not cache.
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        IntersectClipRect(mem, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right, ps.rcPaint.bottom);
        ui_text_set_clip(&ps.rcPaint);
        paint_all(mem);
        ui_text_set_clip(nullptr);
        BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left,
               ps.rcPaint.bottom - ps.rcPaint.top, mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        if (embedded_child_hwnd())
            return 0;
        int x = logical_x((short)LOWORD(lp));
        int y = logical_x((short)HIWORD(lp));
        if (g_view != 0) {
            if (point_in_back(x, y)) {
                g_back_pressed = true;
                g_back_hover = true;
                SetCapture(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_view == 1) {
                if (point_in(x, y, kMicNavL, kMicNavT, kMicNavR, kMicNavB)) {
                    g_mic_nav_pressed = true;
                    g_mic_nav_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (point_in(x, y, kConnNavL, kConnNavT, kConnNavR, kConnNavB)) {
                    g_conn_nav_pressed = true;
                    g_conn_nav_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (point_in_repair_button(x, y) && !lighteq_dev_mode()) {
                    g_repair_btn_pressed = true;
                    g_repair_btn_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (point_in_update_button(x, y) && !update_button_disabled()) {
                    g_update_btn_pressed = true;
                    g_update_btn_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (point_in_diag_button(x, y)) {
                    g_diag_btn_pressed = true;
                    g_diag_btn_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (point_in_about_link(x, y) && !lighteq_dev_mode()) {
                    g_about_link_pressed = true;
                    g_about_link_hover = true;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (scope_segment_at(x, y) >= 0) {
                    g_scope_pressed = scope_segment_at(x, y);
                    g_scope_hover = g_scope_pressed;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else {
                    int row = setting_row_at(x, y);
                    if (row >= 0) {
                        g_pressed_setting = row;
                        g_hover_setting = row;
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                }
            } else if (g_view == 2) {
                int ctl = mic_control_at(x, y);
                if (ctl != MIC_CTL_NONE) {
                    g_mic_pressed = ctl;
                    g_mic_hover = ctl;
                    if (ctl == MIC_CTL_VOLUME) {
                        g_mic_dragging_volume = true;
                        update_mic_volume_from_x(hwnd, x);
                    }
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            } else if (g_view == 3) {
                int ctl = connector_control_at(x, y);
                if (ctl != CONN_CTL_NONE) {
                    g_conn_pressed = ctl;
                    g_conn_hover = ctl;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }
        hit_test_and_begin_drag(hwnd, x, y);
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (embedded_child_hwnd())
            return 0;
        int x = logical_x((short)LOWORD(lp));
        int y = logical_x((short)HIWORD(lp));
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        if (g_view != 0) {
            bool changed = false;
            if (g_back_pressed) {
                bool over = point_in_back(x, y);
                if (over != g_back_hover) {
                    g_back_hover = over;
                    changed = true;
                }
            } else if (g_view == 1) {
                bool mh = point_in(x, y, kMicNavL, kMicNavT, kMicNavR, kMicNavB);
                bool ch = point_in(x, y, kConnNavL, kConnNavT, kConnNavR, kConnNavB);
                if (g_mic_nav_pressed) {
                    if (mh != g_mic_nav_hover) {
                        g_mic_nav_hover = mh;
                        changed = true;
                    }
                } else if (g_conn_nav_pressed) {
                    if (ch != g_conn_nav_hover) {
                        g_conn_nav_hover = ch;
                        changed = true;
                    }
                } else if (g_update_btn_pressed) {
                    bool over = point_in_update_button(x, y) && !update_button_disabled();
                    if (over != g_update_btn_hover) {
                        g_update_btn_hover = over;
                        changed = true;
                    }
                } else if (g_repair_btn_pressed) {
                    bool over = point_in_repair_button(x, y) && !lighteq_dev_mode();
                    if (over != g_repair_btn_hover) {
                        g_repair_btn_hover = over;
                        changed = true;
                    }
                } else if (g_diag_btn_pressed) {
                    bool over = point_in_diag_button(x, y);
                    if (over != g_diag_btn_hover) {
                        g_diag_btn_hover = over;
                        changed = true;
                    }
                } else if (g_about_link_pressed) {
                    bool over = point_in_about_link(x, y);
                    if (over != g_about_link_hover) {
                        g_about_link_hover = over;
                        changed = true;
                    }
                } else if (g_scope_pressed >= 0) {
                    int seg = scope_segment_at(x, y);
                    int hover = seg == g_scope_pressed ? seg : -1;
                    if (hover != g_scope_hover) {
                        g_scope_hover = hover;
                        changed = true;
                    }
                } else if (g_pressed_setting >= 0) {
                    int row = setting_row_at(x, y);
                    int hover = (row == g_pressed_setting) ? row : -1;
                    if (hover != g_hover_setting) {
                        g_hover_setting = hover;
                        changed = true;
                    }
                } else {
                    bool bh = point_in_back(x, y);
                    int hr = setting_row_at(x, y);
                    bool uh = point_in_update_button(x, y) && !update_button_disabled();
                    bool rh = point_in_repair_button(x, y) && !lighteq_dev_mode();
                    bool dh = point_in_diag_button(x, y);
                    bool lh = point_in_about_link(x, y) && !lighteq_dev_mode();
                    int sh = scope_segment_at(x, y);
                    if (bh != g_back_hover || hr != g_hover_setting || uh != g_update_btn_hover ||
                        rh != g_repair_btn_hover || dh != g_diag_btn_hover ||
                        lh != g_about_link_hover || sh != g_scope_hover ||
                        mh != g_mic_nav_hover || ch != g_conn_nav_hover) {
                        g_back_hover = bh;
                        g_hover_setting = hr;
                        g_update_btn_hover = uh;
                        g_repair_btn_hover = rh;
                        g_diag_btn_hover = dh;
                        g_about_link_hover = lh;
                        g_scope_hover = sh;
                        g_mic_nav_hover = mh;
                        g_conn_nav_hover = ch;
                        changed = true;
                    }
                }
            } else if (g_view == 2) {
                int h = mic_control_at(x, y);
                if (g_mic_dragging_volume) {
                    update_mic_volume_from_x(hwnd, x);
                    h = MIC_CTL_VOLUME;
                } else if (g_mic_pressed != MIC_CTL_NONE) {
                    if (h != g_mic_pressed)
                        h = MIC_CTL_NONE;
                }
                bool bh = !g_mic_dragging_volume && g_mic_pressed == MIC_CTL_NONE &&
                          point_in_back(x, y);
                if (h != g_mic_hover || bh != g_back_hover) {
                    g_mic_hover = h;
                    g_back_hover = bh;
                    changed = true;
                }
            } else if (g_view == 3) {
                int h = connector_control_at(x, y);
                if (g_conn_pressed != CONN_CTL_NONE && h != g_conn_pressed)
                    h = CONN_CTL_NONE;
                bool bh = g_conn_pressed == CONN_CTL_NONE && point_in_back(x, y);
                if (h != g_conn_hover || bh != g_back_hover) {
                    g_conn_hover = h;
                    g_back_hover = bh;
                    changed = true;
                }
            }
            if (changed)
                InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_profile_pressed) {
            bool over = point_in_profile(x, y);
            if (over != g_profile_hover) {
                g_profile_hover = over;
                invalidate_logical(hwnd, kProfileL - 2, kProfileT - 2, profile_r() + 2, kProfileB + 2);
            }
        } else if (g_mixer_pressed) {
            bool over = point_in_mixer(x, y);
            if (over != g_mixer_hover) {
                g_mixer_hover = over;
                invalidate_logical(hwnd, kMixerL - 2, kMixerT - 2, kMixerR + 2, kMixerB + 2);
            }
        } else if (g_save_pressed) {
            bool over = point_in_save(x, y);
            if (over != g_save_hover) {
                g_save_hover = over;
                invalidate_logical(hwnd, kSaveL - 2, kSaveT - 2, kSaveR + 2, kSaveB + 2);
            }
        } else if (g_ignore_pressed) {
            bool over = point_in_ignore(x, y);
            if (over != g_ignore_hover) {
                g_ignore_hover = over;
                invalidate_logical(hwnd, kIgnoreL - 2, kIgnoreT - 2, kIgnoreR + 2, kIgnoreB + 2);
            }
        } else if (g_settings_pressed) {
            bool over = point_in_settings(x, y);
            if (over != g_settings_hover) {
                g_settings_hover = over;
                invalidate_logical(hwnd, kSettingsL - 2, kSettingsT - 2, kSettingsR + 2, kSettingsB + 2);
            }
        } else if (g_bypass_pressed) {
            bool over = point_in_bypass(x, y);
            if (over != g_bypass_hover) {
                g_bypass_hover = over;
                invalidate_logical(hwnd, kBypassL - 2, kBypassT - 2, kBypassR + 2, kBypassB + 2);
            }
        } else if (g_clip_pressed) {
            bool over = point_in_clip(x, y);
            if (over != g_clip_hover) {
                g_clip_hover = over;
                invalidate_logical(hwnd, 876, 532, 932, 568);
            }
        } else if (g_rec_pressed == REC_CTL_MIC_SLIDER) {
            update_rec_slider_from_x(hwnd, x, 0);
        } else if (g_rec_pressed == REC_CTL_STEREO_SLIDER) {
            update_rec_slider_from_x(hwnd, x, 1);
        } else if (g_rec_pressed != REC_CTL_NONE) {
            int h = recorder_control_at(x, y);
            if (h != g_rec_pressed)
                h = REC_CTL_NONE;
            if (h != g_rec_hover) {
                g_rec_hover = h;
                invalidate_logical(hwnd, kCardX, kRecCardY, kCardX + kCardW, kRecCardY + kRecCardH);
            }
        } else if (g_drag_kind != DRAG_NONE && GetCapture() == hwnd) {
            update_from_mouse(hwnd, x, y);
        } else {
            update_hover(hwnd, x, y);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_hover_kind = DRAG_NONE;
        g_hover_band = -1;
        g_profile_hover = false;
        g_mixer_hover = false;
        g_save_hover = false;
        g_ignore_hover = false;
        g_settings_hover = false;
        g_bypass_hover = false;
        g_clip_hover = false;
        g_back_hover = false;
        g_hover_setting = -1;
        g_update_btn_hover = false;
        g_update_btn_pressed = false;
        g_repair_btn_hover = false;
        g_repair_btn_pressed = false;
        g_diag_btn_hover = false;
        g_diag_btn_pressed = false;
        g_about_link_hover = false;
        g_about_link_pressed = false;
        g_scope_hover = -1;
        g_scope_pressed = -1;
        g_mic_nav_hover = false;
        g_conn_nav_hover = false;
        g_mic_hover = MIC_CTL_NONE;
        g_conn_hover = CONN_CTL_NONE;
        g_rec_hover = REC_CTL_NONE;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_LBUTTONUP: {
        if (embedded_child_hwnd())
            return 0;
        int x = logical_x((short)LOWORD(lp));
        int y = logical_x((short)HIWORD(lp));
        if (g_view != 0) {
            if (g_back_pressed) {
                g_back_pressed = false;
                bool click = point_in_back(x, y);
                if (GetCapture() == hwnd)
                    ReleaseCapture();
                if (click) {
                    if (g_view == 1)
                        g_view = 0;
                    else {
                        g_view = 1;
                        refresh_settings_cache();
                        refresh_readiness();
                    }
                    reset_page_interaction();
                    g_hover_setting = -1;
                    g_pressed_setting = -1;
                    set_status("");
                } else {
                    g_back_hover = false;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_view == 1) {
                if (g_mic_nav_pressed) {
                    g_mic_nav_pressed = false;
                    bool click = point_in(x, y, kMicNavL, kMicNavT, kMicNavR, kMicNavB);
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        g_view = 2;
                        reset_page_interaction();
                        g_hover_setting = -1;
                        g_pressed_setting = -1;
                        refresh_microphone_state();
                        set_status("");
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_conn_nav_pressed) {
                    g_conn_nav_pressed = false;
                    bool click = point_in(x, y, kConnNavL, kConnNavT, kConnNavR, kConnNavB);
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        g_view = 3;
                        reset_page_interaction();
                        g_hover_setting = -1;
                        g_pressed_setting = -1;
                        refresh_connectors_state();
                        set_status("");
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_update_btn_pressed) {
                    g_update_btn_pressed = false;
                    bool click = point_in_update_button(x, y) && !update_button_disabled();
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        if (update_available() && update_has_valid_assets())
                            start_update_install(hwnd);
                        else if (update_available()) {
                            g_update_pending_install = true;
                            start_update_check(hwnd, true);
                        } else {
                            start_update_check(hwnd, true);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_repair_btn_pressed) {
                    g_repair_btn_pressed = false;
                    bool click = point_in_repair_button(x, y) && !lighteq_dev_mode();
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click)
                        repair_installation(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_diag_btn_pressed) {
                    g_diag_btn_pressed = false;
                    bool click = point_in_diag_button(x, y);
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        if (copy_text_to_clipboard(hwnd, build_diagnostics_report(collect_diagnostics_snapshot()))) {
                            log_line("diagnostics copied to clipboard");
                            set_status("Diagnostics copied to clipboard");
                        } else {
                            set_status("Could not copy diagnostics");
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_about_link_pressed) {
                    g_about_link_pressed = false;
                    bool click = point_in_about_link(x, y) && !lighteq_dev_mode();
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click)
                        open_about_link();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_scope_pressed >= 0) {
                    int seg = g_scope_pressed;
                    g_scope_pressed = -1;
                    bool click = scope_segment_at(x, y) == seg;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click && g_preset_scope != seg) {
                        g_preset_scope = seg;
                        reg_set_dword(L"PresetScope", (DWORD)g_preset_scope);
                        static const char* kScopeStatus[3] = {
                            "Presets save EQ only",
                            "Presets save EQ and mixer",
                            "Presets save EQ, mixer and limiter"
                        };
                        set_status(kScopeStatus[g_preset_scope]);
                        refresh_dirty(hwnd);
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_pressed_setting >= 0) {
                    int row = g_pressed_setting;
                    g_pressed_setting = -1;
                    bool click = setting_row_at(x, y) == row;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click)
                        toggle_setting(hwnd, kSettingIds[row]);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                return 0;
            }
            if (g_view == 2) {
                if (g_mic_dragging_volume) {
                    update_mic_volume_from_x(hwnd, x);
                    g_mic_dragging_volume = false;
                    g_mic_pressed = MIC_CTL_NONE;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (g_mic_pressed != MIC_CTL_NONE) {
                    int ctl = g_mic_pressed;
                    g_mic_pressed = MIC_CTL_NONE;
                    bool click = mic_control_at(x, y) == ctl;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        if (ctl == MIC_CTL_MUTE) {
                            bool target = !g_mic_muted;
                            if (rtk_mic_set_muted(target)) {
                                refresh_microphone_state();
                                set_status(target ? "Microphone muted" : "Microphone unmuted");
                            } else {
                                set_status("Could not update mute");
                            }
                        } else if (ctl == MIC_CTL_BOOST_UP) {
                            adjust_mic_boost(hwnd, g_mic_boost_step);
                        } else if (ctl == MIC_CTL_BOOST_DOWN) {
                            adjust_mic_boost(hwnd, -g_mic_boost_step);
                        } else if (ctl == MIC_CTL_NS) {
                            toggle_mic_ns(hwnd);
                        } else if (ctl == MIC_CTL_AEC) {
                            toggle_mic_aec(hwnd);
                        } else if (ctl == MIC_CTL_FORMAT) {
                            show_mic_format_menu(hwnd);
                        } else if (ctl == MIC_CTL_RESET) {
                            reset_mic_format(hwnd);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                return 0;
            }
            if (g_view == 3) {
                if (g_conn_pressed != CONN_CTL_NONE) {
                    int ctl = g_conn_pressed;
                    g_conn_pressed = CONN_CTL_NONE;
                    bool click = connector_control_at(x, y) == ctl;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    if (click) {
                        if (ctl == CONN_CTL_POPUP)
                            toggle_connector_popup(hwnd);
                        else if (ctl == CONN_CTL_REC_TIE)
                            set_recording_separate(hwnd, false);
                        else if (ctl == CONN_CTL_REC_SEP)
                            set_recording_separate(hwnd, true);
                        else if (ctl >= CONN_CTL_JACK_BASE)
                            show_jack_role_menu(hwnd, ctl - CONN_CTL_JACK_BASE);
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                return 0;
            }
            return 0;
        }
        if (g_bypass_pressed) {
            g_bypass_pressed = false;
            bool click = point_in_bypass(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (click)
                toggle_eq(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_clip_pressed) {
            g_clip_pressed = false;
            bool click = point_in_clip(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (click)
                toggle_clip_guard(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_rec_pressed != REC_CTL_NONE) {
            int ctl = g_rec_pressed;
            if (ctl == REC_CTL_MIC_SLIDER || ctl == REC_CTL_STEREO_SLIDER) {
                g_rec_pressed = REC_CTL_NONE;
                update_rec_slider_from_x(hwnd, x, ctl == REC_CTL_MIC_SLIDER ? 0 : 1);
                if (GetCapture() == hwnd)
                    ReleaseCapture();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            g_rec_pressed = REC_CTL_NONE;
            bool click = recorder_control_at(x, y) == ctl;
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (click) {
                if (ctl == REC_CTL_RECORD)
                    toggle_recording(hwnd);
                else if (ctl == REC_CTL_PAUSE)
                    toggle_recording_pause(hwnd);
                else if (ctl == REC_CTL_SETTINGS)
                    open_recorder_setup(hwnd);
                else if (ctl == REC_CTL_LIST)
                    open_recordings_window(hwnd, recordings_host());
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_settings_pressed) {
            g_settings_pressed = false;
            bool click = point_in_settings(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            if (click) {
                g_view = 1;
                g_hover_setting = -1;
                g_pressed_setting = -1;
                g_mic_nav_hover = g_mic_nav_pressed = false;
                g_conn_nav_hover = g_conn_nav_pressed = false;
                g_back_hover = false;
                g_back_pressed = false;
                g_hover_kind = DRAG_NONE;
                g_hover_band = -1;
                g_profile_hover = g_mixer_hover = g_save_hover = g_ignore_hover =
                    g_settings_hover = false;
                g_update_btn_hover = false;
                g_update_btn_pressed = false;
                g_repair_btn_hover = false;
                g_repair_btn_pressed = false;
                g_diag_btn_hover = false;
                g_diag_btn_pressed = false;
                g_about_link_hover = false;
                g_about_link_pressed = false;
                refresh_settings_cache();
                refresh_readiness();
                maybe_auto_update_check(hwnd);
                set_status("");
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (g_mixer_pressed) {
            g_mixer_pressed = false;
            bool click = point_in_mixer(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            if (click) {
                g_mixer_hover = false;
                open_mixer(hwnd);
            }
            return 0;
        }
        if (g_profile_pressed) {
            g_profile_pressed = false;
            bool click = point_in_profile(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            if (click)
                open_presets_window(hwnd);
            return 0;
        }
        if (g_save_pressed) {
            g_save_pressed = false;
            bool click = point_in_save(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (click) {
                g_save_hover = false;
                action_save_prompt(hwnd);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_ignore_pressed) {
            g_ignore_pressed = false;
            bool click = point_in_ignore(x, y);
            if (GetCapture() == hwnd)
                ReleaseCapture();
            if (click) {
                g_ignore_hover = false;
                select_profile(hwnd, g_profile);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_drag_kind != DRAG_NONE) {
            update_from_mouse(hwnd, x, y);
            g_drag_kind = DRAG_NONE;
            g_drag_band = -1;
        }
        if (GetCapture() == hwnd)
            ReleaseCapture();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_CAPTURECHANGED:
        g_profile_pressed = false;
        g_profile_hover = false;
        g_mixer_pressed = false;
        g_mixer_hover = false;
        g_save_pressed = false;
        g_save_hover = false;
        g_ignore_pressed = false;
        g_ignore_hover = false;
        g_settings_pressed = false;
        g_settings_hover = false;
        g_bypass_pressed = false;
        g_bypass_hover = false;
        g_clip_pressed = false;
        g_clip_hover = false;
        g_rec_pressed = REC_CTL_NONE;
        g_rec_hover = REC_CTL_NONE;
        g_mic_nav_pressed = false;
        g_mic_nav_hover = false;
        g_conn_nav_pressed = false;
        g_conn_nav_hover = false;
        g_back_pressed = false;
        g_back_hover = false;
        g_pressed_setting = -1;
        g_scope_hover = -1;
        g_scope_pressed = -1;
        g_mic_pressed = MIC_CTL_NONE;
        g_mic_hover = MIC_CTL_NONE;
        g_conn_pressed = CONN_CTL_NONE;
        g_conn_hover = CONN_CTL_NONE;
        g_mic_dragging_volume = false;
        g_drag_kind = DRAG_NONE;
        g_drag_band = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_SETTINGCHANGE:
    case WM_DWMCOLORIZATIONCOLORCHANGED:
        if (msg == WM_SETTINGCHANGE && lp && lstrcmpiA(reinterpret_cast<LPCSTR>(lp), "WorkArea") == 0) {
            MONITORINFO mi = { sizeof(mi) };
            const HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            if (mon && GetMonitorInfoA(mon, &mi)) {
                const UINT dpi = window_dpi(hwnd);
                if (std::fabs(fit_scale(dpi, mi.rcWork) - g_scale) > 0.0001f) {
                    RECT wr = {};
                    GetWindowRect(hwnd, &wr);
                    apply_ui_scale(hwnd, dpi, mi.rcWork, wr.left, wr.top);
                }
            }
        }
        load_theme();
        apply_title_bar(hwnd);
        mixer_set_theme(g_theme);
        recorder_setup_refresh();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_DISPLAYCHANGE: {
        MONITORINFO mi = { sizeof(mi) };
        const HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (mon && GetMonitorInfoA(mon, &mi)) {
            RECT wr = {};
            GetWindowRect(hwnd, &wr);
            apply_ui_scale(hwnd, window_dpi(hwnd), mi.rcWork, wr.left, wr.top);
        }
        return 0;
    }

    case WM_DPICHANGED: {
        const RECT* suggested = reinterpret_cast<const RECT*>(lp);
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfoA(MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST), &mi);
        apply_ui_scale(hwnd, HIWORD(wp), mi.rcWork, suggested->left, suggested->top);
        return 0;
    }

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && g_view != 0) {
            if (g_view == 2 || g_view == 3) {
                g_view = 1;
                refresh_readiness();
            } else {
                g_view = 0;
            }
            reset_page_interaction();
            g_hover_setting = -1;
            g_pressed_setting = -1;
            set_status("");
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        return 0;

    case WM_MOUSEWHEEL: {
        if (g_view != 0 || embedded_child_hwnd())
            return 0;
        POINT pt;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        ScreenToClient(hwnd, &pt);
        pt.x = logical_x(pt.x);
        pt.y = logical_x(pt.y);
        // Precision touchpads send small deltas; add them up.
        g_wheel_accum += GET_WHEEL_DELTA_WPARAM(wp);
        int delta = g_wheel_accum / WHEEL_DELTA;
        g_wheel_accum -= delta * WHEEL_DELTA;
        if (delta == 0)
            return 0;

        bool changed = false;
        if (point_in_preamp_slider(pt.x, pt.y)) {
            g_cfg.preamp_db = clamp_d(g_cfg.preamp_db + delta * kPreampStep, kPreampMin, kPreampMax);
            g_manual_preamp_db = g_cfg.preamp_db;
            changed = true;
        } else if (point_in_bass_gain_slider(pt.x, pt.y)) {
            g_cfg.lowshelf_gain_db = clamp_d(g_cfg.lowshelf_gain_db + delta * kBassGainStep, kBassGainMin, kBassGainMax);
            changed = true;
        } else if (point_in_bass_freq_slider(pt.x, pt.y)) {
            g_cfg.lowshelf_fc = clamp_d(g_cfg.lowshelf_fc + delta * kBassFreqStep, kBassFreqMin, kBassFreqMax);
            changed = true;
        } else if (point_in(pt.x, pt.y, kBandLeft, kFaderTop - 8, kBandRight, kFaderBottom + 8)) {
            int idx = nearest_band(pt.x);
            if (idx >= 0) {
                g_cfg.bands[idx].gain = clamp_d(g_cfg.bands[idx].gain + delta * kBandStep, kBandMin, kBandMax);
                char buf[128];
                snprintf(buf, sizeof(buf), "%.0f Hz: %.1f dB", g_cfg.bands[idx].freq, g_cfg.bands[idx].gain);
                set_status(buf);
                changed = true;
            }
        }
        if (changed) {
            refresh_dirty(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            schedule_save(hwnd);
        }
        return 0;
    }

    case WM_TIMER:
        if (wp == TIMER_TRAY_CLICK) {
            KillTimer(hwnd, TIMER_TRAY_CLICK);
            if (quick_panel_enabled())
                show_tray_quick_panel_choice(hwnd, g_tray_click_pt);
            return 0;
        }
        if (wp == TIMER_SAVE) {
            KillTimer(hwnd, TIMER_SAVE);
            g_save_pending = false;
            if (!write_engine_config())
                set_status("Could not write config.txt");
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (wp == TIMER_METER) {
            float pl = 0.0f, pr = 0.0f;
            float gr_db = 0.0f;
            bool active = false;
            bool auto_clipped = false;
            if (g_meter && g_meter->magic == LIGHTEQ_METER_MAGIC) {
                LONG tick = InterlockedCompareExchange(&g_meter->update_tick, 0, 0);
                LONG age = (LONG)((DWORD)GetTickCount() - (DWORD)tick);
                if (g_meter->active && age >= 0 && age < 250) {
                    pl = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->peak_l_bits, 0, 0));
                    pr = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->peak_r_bits, 0, 0));
                    gr_db = leqm_bits_to_float(InterlockedCompareExchange(&g_meter->limiter_gr_bits, 0, 0));
                    active = true;
                }
                // The limiter already controls peaks, so Auto clip does not lower the preamp.
                if (g_clip_guard && !g_cfg.limiter_enabled) {
                    LONG ct = InterlockedCompareExchange(&g_meter->clip_tick, 0, 0);
                    LONG clip_age = (LONG)((DWORD)GetTickCount() - (DWORD)ct);
                    ULONGLONG now64 = GetTickCount64();
                    if (ct != 0 && clip_age >= 0 && clip_age < 250 &&
                        ct != g_clip_last_tick && now64 - g_clip_last_reduce >= 300) {
                        g_clip_last_tick = ct;
                        g_clip_last_reduce = now64;
                        double next_preamp = clamp_d(g_cfg.preamp_db - 1.0, kPreampMin, kPreampMax);
                        if (next_preamp < g_cfg.preamp_db - 0.001) {
                            g_cfg.preamp_db = next_preamp;
                            refresh_dirty(hwnd);
                            if (write_engine_config()) {
                                auto_clipped = true;
                                char msg[96];
                                snprintf(msg, sizeof(msg), "Auto clip: preamp %.2f dB",
                                         g_cfg.preamp_db);
                                set_status(msg);
                            } else {
                                set_status("Could not write config.txt");
                            }
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    }
                }
            }
            (void)auto_clipped;
            g_limiter_gr_db = active ? gr_db : 0.0f;
            if (active) {
                g_disp_l += (pl - g_disp_l) * 0.5f;
                g_disp_r += (pr - g_disp_r) * 0.5f;
            } else {
                g_disp_l *= 0.965f;
                g_disp_r *= 0.965f;
            }
            if (g_disp_l < 0.0005f) g_disp_l = 0.0f;
            if (g_disp_r < 0.0005f) g_disp_r = 0.0f;
            if (++g_meter_text_div >= 4) {
                g_meter_text_div = 0;
                g_num_l = g_disp_l;
                g_num_r = g_disp_r;
            }
            if (g_status[0] && GetTickCount64() >= g_status_until) {
                g_status[0] = '\0';
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            {
                // Repaint only when an embedded window appears/disappears
                // entirely; swaps between embedded windows (Mixer<->Presets)
                // must not flash the main background.
                static bool was_embedded = false;
                bool now_embedded = embedded_child_hwnd() != nullptr;
                if (now_embedded != was_embedded) {
                    was_embedded = now_embedded;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            if (!embedded_child_hwnd()) {
                // Gate: repaint the meter only when the quantized display
                // actually changes (0.1 dB steps, matching the numeric
                // readout). With silence the smoothed peaks decay to zero
                // and stay there, so the 30 fps tick stops generating full
                // paint_all work for an unchanged meter.
                static int last_ql = INT_MIN;
                static int last_qr = INT_MIN;
                static int last_qgr = INT_MIN;
                auto quant_db = [](float v) {
                    return v <= 0.0005f
                               ? -1200
                               : static_cast<int>(std::lround(200.0 * std::log10(static_cast<double>(v))));
                };
                const int ql = quant_db(g_disp_l);
                const int qr = quant_db(g_disp_r);
                const int qgr = static_cast<int>(std::lround(g_limiter_gr_db * 10.0f));
                if (ql != last_ql || qr != last_qr || qgr != last_qgr) {
                    last_ql = ql;
                    last_qr = qr;
                    last_qgr = qgr;
                    invalidate_meter(hwnd);
                }
            }
            return 0;
        }
        if (wp == TIMER_UPDATE_START || wp == TIMER_UPDATE_POLL) {
            if (wp == TIMER_UPDATE_START)
                KillTimer(hwnd, TIMER_UPDATE_START);
            maybe_auto_update_check(hwnd);
            return 0;
        }
        if (wp == TIMER_CONFIG_WATCH) {
            check_external_config_change(hwnd);
            static int mixer_ticks = 0;
            if (++mixer_ticks % 2 == 0)
                mixer_service();
            return 0;
        }
        if (wp == TIMER_LINK) {
            if (g_lightlink_ready) {
                lightlink_poll_commands("apo", lightlink_handle_command, nullptr);
                lightlink_publish_state();
            }
            return 0;
        }
        if (wp == TIMER_RECORDER) {
            if (g_rec_stop_pending) {
                if (recorder_stop_poll()) {
                    complete_recording_ui(hwnd, g_rec_stop_copy, g_rec_stop_notify,
                                          g_rec_stop_prompts);
                }
                return 0;
            }
            RecorderVisualizer rv;
            recorder_get_visualizer(&rv);
            bool recording = recorder_is_recording();
            if (g_rec_ui_active && !recording) {
                g_rec_ui_active = false;
                std::string err = recorder_last_error();
                if (!err.empty()) {
                    log_line("recording stopped: %s", err.c_str());
                    std::string msg = err;
                    std::string last = recorder_last_file();
                    if (!last.empty())
                        msg += "\n\nThe recorded audio was saved.";
                    prompt_alert(hwnd, "Recorder", msg.c_str());
                    set_status("Recording stopped: audio device disconnected");
                }
                recorder_stop();
                g_rec_meter_l = g_rec_meter_r = g_rec_num_l = g_rec_num_r = 0.0f;
                update_tray_icon(hwnd, g_cfg.enabled, recorder_is_recording());
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!recording)
                set_ui_timers(hwnd, IsWindowVisible(hwnd) && !IsIconic(hwnd));
            bool active = recording && !recorder_is_paused();
            if (active) {
                g_rec_meter_l += (rv.peak_l - g_rec_meter_l) * 0.45f;
                g_rec_meter_r += (rv.peak_r - g_rec_meter_r) * 0.45f;
            } else {
                g_rec_meter_l *= 0.85f;
                g_rec_meter_r *= 0.85f;
            }
            if (g_rec_meter_l < 0.0005f) g_rec_meter_l = 0.0f;
            if (g_rec_meter_r < 0.0005f) g_rec_meter_r = 0.0f;
            if (++g_rec_text_div >= 4) {
                g_rec_text_div = 0;
                g_rec_num_l = g_rec_meter_l;
                g_rec_num_r = g_rec_meter_r;
            }
            if (g_view == 0 && !embedded_child_hwnd() &&
                (recording || g_rec_meter_l > 0.0f || g_rec_meter_r > 0.0f)) {
                // Gate like TIMER_METER: repaint only when the quantized
                // recorder display (0.1 dB steps, numeric text every 4th
                // tick, recording second) actually changes.
                static int last_ql = INT_MIN;
                static int last_qr = INT_MIN;
                static int last_qrec_sec = INT_MIN;
                auto quant_db = [](float v) {
                    return v <= 0.0005f
                               ? -1200
                               : static_cast<int>(std::lround(200.0 * std::log10(static_cast<double>(v))));
                };
                const int ql = quant_db(g_rec_meter_l);
                const int qr = quant_db(g_rec_meter_r);
                const int qsec = recording ? static_cast<int>(recorder_elapsed_seconds()) : -1;
                const bool text_updated = g_rec_text_div == 0;
                if (ql != last_ql || qr != last_qr || qsec != last_qrec_sec ||
                    (recording && text_updated)) {
                    last_ql = ql;
                    last_qr = qr;
                    last_qrec_sec = qsec;
                    invalidate_logical(hwnd, kCardX, kRecCardY, kCardX + kCardW,
                                       kRecCardY + kRecCardH + 2);
                }
            }
            return 0;
        }
        return 0;

    case WM_ENDSESSION:
        // Windows ends the process after this message, without WM_DESTROY.
        if (wp) {
            if (g_save_pending) {
                KillTimer(hwnd, TIMER_SAVE);
                write_engine_config();
                g_save_pending = false;
            }
            recorder_stop();
            g_rec_stop_pending = false;
            g_rec_ui_active = false;
        }
        return 0;

    case WM_DESTROY:
        UnregisterHotKey(hwnd, kRecHotkeyId);
        if (g_remember_pos)
            save_window_position(hwnd);
        remove_tray_icon();
        // Do not lose a change made just before closing.
        if (g_save_pending) {
            KillTimer(hwnd, TIMER_SAVE);
            write_engine_config();
            g_save_pending = false;
        }
        recorder_stop();
        g_rec_stop_pending = false;
        g_rec_ui_active = false;
        mixer_shutdown();
        KillTimer(hwnd, TIMER_METER);
        KillTimer(hwnd, TIMER_RECORDER);
        KillTimer(hwnd, TIMER_UPDATE_START);
        KillTimer(hwnd, TIMER_UPDATE_POLL);
        KillTimer(hwnd, TIMER_CONFIG_WATCH);
        KillTimer(hwnd, TIMER_LINK);
        close_meter_shared();
        destroy_gdi_objects();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

// Native error dialog (Common Controls v6), falling back to MessageBoxW if unavailable.
static void show_error_dialog(HWND owner, const wchar_t* text, const wchar_t* title)
{
    TASKDIALOGCONFIG cfg = {};
    cfg.cbSize = sizeof(cfg);
    cfg.hwndParent = owner;
    cfg.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    cfg.pszWindowTitle = title;
    cfg.pszMainIcon = TD_ERROR_ICON;
    cfg.pszContent = text;
    cfg.dwCommonButtons = TDCBF_OK_BUTTON;
    if (FAILED(TaskDialogIndirect(&cfg, nullptr, nullptr, nullptr)))
        MessageBoxW(owner, text, title, MB_ICONERROR | MB_OK);
}

// Returns false when another instance is already running in this session.
// The mutex is held until the process exits.
static bool claim_single_instance(bool show_existing)
{
    const wchar_t* mutex_name = lighteq_mutex_name();
    HANDLE mutex = CreateMutexW(nullptr, TRUE, mutex_name);
    if (lighteq_dev_mode() && !mutex) {
        show_error_dialog(nullptr,
                          L"LightAPO DEV could not create its single-instance mutex. "
                          L"Aborting instead of risking the installed app's instance.",
                          L"LightAPO DEV");
        return false;
    }
    if (!mutex || GetLastError() != ERROR_ALREADY_EXISTS)
        return true;
    // The other instance may still be starting or closing, so retry for a moment.
    const std::string class_name = lighteq_dev_class_a("LightAPOWindow");
    for (int i = 0; i < 30; i++) {
        HWND existing = FindWindowA(class_name.c_str(), nullptr);
        if (existing) {
            if (show_existing) {
                DWORD pid = 0;
                GetWindowThreadProcessId(existing, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageA(existing, WM_SHOW_EXISTING, 0, 0);
            }
            break;
        }
        DWORD wait = WaitForSingleObject(mutex, 100);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
            return true;
    }
    CloseHandle(mutex);
    return false;
}

static void bind_presets_host()
{
    PresetsHost host;
    host.theme = &g_theme;
    host.font = &g_font;
    host.small_font = &g_small_font;
    host.small_bold_font = &g_small_bold_font;
    host.title_font = &g_title_font;
    host.header_font = &g_header_font;
    host.icon_font = &g_icon_font;
    host.button_font = &g_button_font;
    host.icon_big = &g_icon_big;
    host.icon_small = &g_icon_small;
    host.profiles = &g_profiles;
    host.profile = &g_profile;
    host.cfg = &g_cfg;
    host.unsaved = &g_unsaved;
    host.save_pending = &g_save_pending;
    host.history_files = &g_history_files;
    host.main_hwnd = &g_main_hwnd;
    host.embedded_windows = &g_embedded_windows;
    host.save_timer = TIMER_SAVE;
    host.px = px;
    host.logical_x = logical_x;
    host.text = draw_text;
    host.fill_round = fill_round;
    host.plain_button = draw_plain_button;
    host.title_bar = apply_title_bar;
    host.invalidate = [](HWND hwnd) { InvalidateRect(hwnd, nullptr, FALSE); };
    host.set_status = set_status;
    host.last_status = g_status;
    host.log = log_line;
    host.write_engine_config = write_engine_config;
    host.apply_auto_clip = apply_auto_clip;
    host.config_loaded = []() {
        g_manual_preamp_db = g_cfg.preamp_db;
        // Preset loads replace the limiter/clip state wholesale.
        if (g_main_hwnd)
            set_ui_timers(g_main_hwnd, IsWindowVisible(g_main_hwnd) && !IsIconic(g_main_hwnd));
    };
    host.reset_dirty_baseline = [](const PresetMixerState* loaded_mixer) {
        capture_dirty_baseline(loaded_mixer);
    };
    host.refresh_dirty = []() { refresh_dirty(g_main_hwnd); };
    host.save_prompt = action_save_prompt;
    host.rename_preset = action_rename_preset;
    host.delete_preset = action_delete_preset;
    host.delete_named = action_delete_named;
    host.wide_to_utf8 = wide_to_utf8;
    host.utf8_to_wide = utf8_to_wide;
    presets_set_host(host);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    (void)prev;
    // DEV detection must happen before any data path, identity or window-class
    // lookup so a DEV instance stays fully isolated from the installed app.
    bool dev_mode = false;
    char exe_path[MAX_PATH * 2] = {};
    if (GetModuleFileNameA(nullptr, exe_path, (DWORD)std::size(exe_path)) > 0) {
        std::string name(exe_path);
        for (char& c : name)
            if (c >= 'a' && c <= 'z')
                c = (char)(c - 'a' + 'A');
        if (name.find("-DEV.") != std::string::npos)
            dev_mode = true;
    }
    if (cmdline && strstr(cmdline, "--dev") != nullptr)
        dev_mode = true;
    lighteq_set_dev_mode(dev_mode);

    if (dev_mode && !lighteq_dev_isolation_ok()) {
        // Fail-closed: a DEV instance whose isolated data dir/registry key
        // cannot be resolved must abort here, never touch prod data.
        show_error_dialog(nullptr,
                          L"LightAPO DEV could not resolve its isolated data paths. "
                          L"Aborting instead of touching the installed app's data.",
                          L"LightAPO DEV");
        return 1;
    }

    // Elevated MPO task action: fixed, validated arguments only; never opens UI.
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        bool mpo_request = argc >= 2 && argv && _wcsicmp(argv[1], L"--mpo-apply") == 0;
        if (mpo_request) {
            bool valid = false;
            bool disable = false;
            if (argc == 3) {
                if (_wcsicmp(argv[2], L"disable") == 0) {
                    valid = true;
                    disable = true;
                } else if (_wcsicmp(argv[2], L"restore") == 0) {
                    valid = true;
                }
            }
            if (argv)
                LocalFree(argv);
            if (dev_mode || !valid)
                return 1;
            return apply_mpo_registry_direct(disable) ? 0 : 1;
        }
        if (argv)
            LocalFree(argv);
    }

    SetCurrentProcessExplicitAppUserModelID(lighteq_aumid());

    bool start_hidden = (cmdline && strstr(cmdline, "--minimized") != nullptr);
    g_silent = (cmdline && strstr(cmdline, "--silent") != nullptr);
    if (g_silent)
        start_hidden = true;
    if (!claim_single_instance(!start_hidden))
        return 0;
    load_settings();
    rtk_audio_init();
    if (!dev_mode)
        g_lightlink_ready = lightlink_init("apo") != 0;
    else
        g_lightlink_ready = false;
    load_audio_driver_info();
    refresh_settings_cache();
    if (g_start_minimized)
        start_hidden = true;

    bind_presets_host();
    init_profiles();
    LightEqConfig saved_cfg = {};
    bool have_cfg = load_lighteq_config(lighteq_config_path(), &saved_cfg) && !saved_cfg.bands.empty();
    LightEqConfig working_cfg = {};
    bool have_working = load_lighteq_config(lighteq_working_path(), &working_cfg) &&
                        !working_cfg.bands.empty();
    LightEqConfig prof_cfg = {};
    bool have_profile = load_profile_file(g_profile, &prof_cfg) && !prof_cfg.bands.empty();
    bool enabled = have_cfg ? saved_cfg.enabled : true;
    if (have_working) {
        // Restore the unsaved working state from the last session.
        g_cfg = working_cfg;
        if (working_cfg.clip_present)
            apply_auto_clip(working_cfg.auto_clip);
    } else if (have_cfg) {
        g_cfg = saved_cfg;
        g_cfg.enabled = enabled;
    } else if (have_profile) {
        g_cfg = prof_cfg;
        g_cfg.enabled = enabled;
        if (prof_cfg.clip_present)
            apply_auto_clip(prof_cfg.auto_clip);
    } else {
        g_cfg = default_lighteq_config();
        g_cfg.enabled = enabled;
    }
    if (g_cfg.bands.empty()) {
        g_cfg = default_lighteq_config();
        g_cfg.enabled = enabled;
    }
    // DEV safe output: force a silent/flat in-memory default. The isolated
    // DEV config file may persist this - that is fine, prod never reads it.
    if (dev_mode) {
        g_cfg.enabled = false;
        g_cfg.preamp_db = 0.0;
        g_cfg.lowshelf_gain_db = 0.0;
        for (auto& b : g_cfg.bands)
            b.gain = 0.0;
    }
    g_manual_preamp_db = g_cfg.preamp_db;
    mixer_init();
    if (!dev_mode) {
        if (have_working && working_cfg.mixer.present)
            mixer_apply_preset(working_cfg.mixer);
        else if (have_profile && prof_cfg.mixer.present)
            mixer_apply_preset(prof_cfg.mixer);
    }
    write_engine_config();
    log_line("started LightAPO v" LIGHTAPO_VERSION_ANSI " profile=%s enabled=%d",
             g_profile.c_str(), g_cfg.enabled ? 1 : 0);
    if (have_profile) {
        capture_profile_baseline(prof_cfg);
        refresh_dirty(nullptr);
    } else {
        capture_dirty_baseline(nullptr);
    }

    enable_dpi_awareness();
    Gdiplus::GdiplusStartupInput gdiplus_input;
    if (Gdiplus::GdiplusStartup(&g_gdiplus_token, &gdiplus_input, nullptr) != Gdiplus::Ok)
        return 1;
    load_theme();

    g_msg_taskbar_created = RegisterWindowMessageA("TaskbarCreated");
    g_icon_big = (HICON)LoadImageA(inst, MAKEINTRESOURCEA(1), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
                                   LR_DEFAULTCOLOR);
    g_icon_small = (HICON)LoadImageA(inst, MAKEINTRESOURCEA(1), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                     LR_DEFAULTCOLOR);
    init_tray_state_icons(g_icon_small);

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hIcon = g_icon_big ? g_icon_big : LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = nullptr;
    const std::string main_class = lighteq_dev_class_a("LightAPOWindow");
    wc.lpszClassName = main_class.c_str();
    if (!RegisterClassA(&wc))
        return 1;

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

    RECT work;
    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        work.left = 0; work.top = 0;
        work.right = GetSystemMetrics(SM_CXSCREEN);
        work.bottom = GetSystemMetrics(SM_CYSCREEN);
    }

    const std::string win_title = lighteq_window_title_a();
    HWND hwnd = CreateWindowExA(0, main_class.c_str(), win_title.c_str(), style,
                                work.left, work.top, 100, 100, nullptr, nullptr, inst, nullptr);
    if (!hwnd)
        return 1;

    if (g_icon_big)
        SendMessageA(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_icon_big);
    if (g_icon_small)
        SendMessageA(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_icon_small);

    UINT dpi = window_dpi(hwnd);
    g_scale = fit_scale(dpi, work);
    create_gdi_objects();
    SIZE size = window_size_for_client(style, dpi, kClientH);
    int x = work.left + (work.right - work.left - size.cx) / 2;
    int y = work.top + (work.bottom - work.top - size.cy) / 2;
    SetWindowPos(hwnd, nullptr, x, y, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    bool start_maximized = false;
    if (g_remember_pos) {
        DWORD wx = reg_get_dword(L"WindowX", 0xFFFFFFFF);
        DWORD wy = reg_get_dword(L"WindowY", 0xFFFFFFFF);
        if (wx != 0xFFFFFFFF && wy != 0xFFFFFFFF) {
            int rx = (int)(LONG)wx;
            int ry = (int)(LONG)wy;
            if (rx + size.cx > work.right)
                rx = work.right - size.cx;
            if (rx < work.left)
                rx = work.left;
            if (ry + size.cy > work.bottom)
                ry = work.bottom - size.cy;
            if (ry < work.top)
                ry = work.top;
            SetWindowPos(hwnd, nullptr, rx, ry, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        start_maximized = reg_get_dword(L"WindowMaximized", 0) != 0;
    }
    if (g_always_on_top)
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    apply_title_bar(hwnd);

    ShowWindow(hwnd, start_hidden ? SW_HIDE : (start_maximized ? SW_MAXIMIZE : show));
    if (!start_hidden)
        UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    destroy_tray_state_icons();
    if (g_icon_big)
        DestroyIcon(g_icon_big);
    if (g_icon_small)
        DestroyIcon(g_icon_small);
    Gdiplus::GdiplusShutdown(g_gdiplus_token);
    return 0;
}
