// Windowless flow harness (tests-only, unity-included by render_windows.cpp
// inside its anonymous namespace). Drives the real hit-tests, window-proc
// handlers, prompt state machine and pure logic with fake state. No window is
// created or shown, no OS input, no registry/audio/COM/endpoints/files.
//
// Included after init_fake_state() so it shares the render harness GDI+,
// fonts, theme, hosts and probe helpers.

#include "render_ux.h"

struct FlowSummary {
    int flows = 0;
    int steps = 0;
    int pngs = 0;
    int failures = 0;
};

static void flow_done(ux::Report& rep, FlowSummary& sum)
{
    rep.finish();
    sum.flows++;
    sum.steps += rep.step_no;
    sum.pngs += rep.pngs;
    sum.failures += rep.failures;
}

static HWND flow_hwnd()
{
    return reinterpret_cast<HWND>(static_cast<uintptr_t>(0x4C41));
}

static LPARAM flow_xy(int x, int y)
{
    return MAKELPARAM((WORD)(short)x, (WORD)(short)y);
}

static WPARAM flow_wheel(int delta)
{
    return MAKEWPARAM(0, (WORD)(short)delta);
}

// ---------------- prompt driver (windowless run_prompt seam) ----------------
enum class PromptKind { Enter, Esc, ClickOk, ClickCancel, Outside };
struct FlowPromptAction {
    PromptKind kind;
    std::string text;
};
static std::vector<FlowPromptAction> g_flow_prompts;
static int g_flow_prompt_count = 0;
static PromptState g_flow_prompt_seen = {};
static std::string g_seen_label, g_seen_initial, g_seen_ok, g_seen_cancel, g_seen_result;

static void flow_queue_prompt(PromptKind kind, const char* text = "")
{
    g_flow_prompts.push_back({ kind, text ? text : "" });
}

static void flow_prompt_driver(PromptState* st)
{
    if (!st)
        return;
    ++g_flow_prompt_count;
    g_seen_label = st->label ? st->label : "";
    g_seen_initial = st->initial ? st->initial : "";
    g_seen_ok = st->ok_text ? st->ok_text : "";
    g_seen_cancel = st->cancel_text ? st->cancel_text : "";
    g_flow_prompt_seen = *st;
    g_flow_prompt_seen.label = g_seen_label.c_str();
    g_flow_prompt_seen.initial = g_seen_initial.c_str();
    g_flow_prompt_seen.ok_text = g_seen_ok.c_str();
    g_flow_prompt_seen.cancel_text = g_seen_cancel.c_str();
    g_flow_prompt_seen.edit = nullptr;
    FlowPromptAction a{ PromptKind::Esc, "" };
    if (!g_flow_prompts.empty()) {
        a = g_flow_prompts.front();
        g_flow_prompts.erase(g_flow_prompts.begin());
    }
    const int ok_x = st->alert ? (kPromptAlertOkL + kPromptAlertOkR) / 2
                               : (kPromptOkL + kPromptOkR) / 2;
    const int cancel_x = (kPromptCancelL + kPromptCancelR) / 2;
    switch (a.kind) {
    case PromptKind::Enter: {
        const int cmd = prompt_key_command(st, VK_RETURN);
        finish_prompt_state(st, cmd == IDOK, a.text);
        break;
    }
    case PromptKind::Esc: {
        const int cmd = prompt_key_command(st, VK_ESCAPE);
        finish_prompt_state(st, cmd == IDOK, a.text);
        break;
    }
    case PromptKind::ClickOk: {
        const bool hit = prompt_button_at(st, ok_x, 113) == 1;
        finish_prompt_state(st, hit, a.text);
        break;
    }
    case PromptKind::ClickCancel: {
        const bool hit = prompt_button_at(st, cancel_x, 113) == 2;
        finish_prompt_state(st, false, "");
        (void)hit;
        break;
    }
    default:
        finish_prompt_state(st, false, "");
        break;
    }
}

static void flow_paint_prompt(HDC dc)
{
    paint_prompt(dc, &g_flow_prompt_seen);
    if (g_flow_prompt_seen.input && g_flow_prompt_seen.initial) {
        // Mirror the real EDIT control: text clips to the edit rect.
        int saved = SaveDC(dc);
        IntersectClipRect(dc, px(26.0f), px(46.0f), px(394.0f), px(80.0f));
        draw_text(dc, g_flow_prompt_seen.initial, 26, 52, 368, 22,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE, g_font, g_theme.text);
        RestoreDC(dc, saved);
    }
}

static std::vector<RenderLabelProbe> flow_prompt_probes()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    if (g_flow_prompt_seen.input) {
        add(L"label", 26, 22, 240, 40);
        add(L"edit text", 28, 54, 140, 76);
        add(L"ok", 126, 102, 200, 124);
        add(L"cancel", 220, 102, 294, 124);
    } else if (g_flow_prompt_seen.alert) {
        add(L"label", 40, 24, 380, 92);
        add(L"ok", 173, 102, 247, 124);
    } else {
        add(L"label", 40, 24, 380, 92);
        add(L"ok", 126, 102, 200, 124);
        add(L"cancel", 220, 102, 294, 124);
    }
    return v;
}

// ---------------- shared fake reset + probes ----------------
static void flow_reset_all(bool dev = true)
{
    g_test_flow_mode = true;
    g_test_prompt_driver = flow_prompt_driver;
    lighteq_set_dev_mode(dev);
    g_test_opened_window.clear();
    g_flow_prompts.clear();
    g_flow_prompt_count = 0;
    g_seen_label.clear();
    g_seen_initial.clear();
    g_seen_ok.clear();
    g_seen_cancel.clear();
    g_seen_result.clear();
    g_flow_prompt_seen = PromptState{};
    g_main_hwnd = flow_hwnd();
    g_view = 0;
    g_cfg = default_lighteq_config();
    g_manual_preamp_db = 0.0;
    g_status[0] = 0;
    g_status_until = 0;
    g_unsaved = false;
    g_embedded_windows = false;
    g_save_pending = false;
    g_drag_kind = DRAG_NONE;
    g_drag_band = -1;
    g_hover_kind = DRAG_NONE;
    g_hover_band = -1;
    g_wheel_accum = 0;
    g_profile_hover = g_profile_pressed = false;
    g_mixer_hover = g_mixer_pressed = false;
    g_save_hover = g_save_pressed = false;
    g_ignore_hover = g_ignore_pressed = false;
    g_settings_hover = g_settings_pressed = false;
    g_bypass_hover = g_bypass_pressed = false;
    g_clip_hover = g_clip_pressed = false;
    g_update_btn_hover = g_update_btn_pressed = false;
    g_diag_btn_hover = g_diag_btn_pressed = false;
    g_about_link_hover = g_about_link_pressed = false;
    g_test_about_link_opens = 0;
    g_scope_hover = g_scope_pressed = -1;
    g_hover_setting = g_pressed_setting = -1;
    g_back_hover = g_back_pressed = false;
    g_fake_shortcut_desktop = false;
    g_fake_shortcut_start_menu = false;
    g_mic_nav_hover = g_mic_nav_pressed = false;
    g_conn_nav_hover = g_conn_nav_pressed = false;
    g_update_auto = false;
    g_update_checking = g_update_checked = g_update_error = false;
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
    g_test_repair_launches = 0;
    g_test_update_check_count = 0;
    g_test_update_install_count = 0;
    g_preset_scope = kPresetScopeMixer;
    g_config_stamp_valid = false;
    g_config_mtime = 0;
    g_config_size = 0;
    g_clip_guard = true;
    g_clip_last_tick = 0;
    g_clip_last_reduce = 0;
    g_rec_source = RECORDER_SOURCE_STEREO;
    g_rec_auto_level = false;
    g_rec_stereo_eq = false;
    g_rec_output_mp4 = false;
    g_rec_mic_db = 0.0f;
    g_rec_stereo_db = 0.0f;
    g_rec_ui_active = false;
    g_rec_meter_l = g_rec_meter_r = g_rec_num_l = g_rec_num_r = 0.0f;
    g_rec_text_div = 0;
    g_minimize_on_close = true;
    g_always_on_top = false;
    g_start_minimized = false;
    g_remember_pos = false;
    g_realtek_detected = false;
    g_realtek_popup_disabled = false;
    g_driver_name.clear();
    g_driver_version.clear();
    g_mic_available = false;
    g_mic_volume = 1.0f;
    g_mic_muted = false;
    g_mic_boost_ok = false;
    g_mic_boost_db = 0.0f;
    g_mic_boost_min = 0.0f;
    g_mic_boost_max = 30.0f;
    g_mic_boost_step = 10.0f;
    g_mic_ns = g_mic_ns_ok = g_mic_aec = g_mic_aec_ok = false;
    g_mic_format_ok = false;
    g_mic_format = {};
    g_mic_formats.clear();
    g_conn_popup_disabled = false;
    g_conn_rec_separate = false;
    g_conn_pins.clear();
    g_mic_hover = g_mic_pressed = MIC_CTL_NONE;
    g_conn_hover = g_conn_pressed = CONN_CTL_NONE;
    g_rec_hover = g_rec_pressed = REC_CTL_NONE;
    g_mic_dragging_volume = false;
    g_disp_l = g_disp_r = g_num_l = g_num_r = 0.0f;
    g_limiter_gr_db = 0.0f;
    g_meter_text_div = 0;
    g_meter = nullptr;
    g_lightlink_ready = false;
    g_silent = false;
    g_really_quit = false;
    g_presets = PresetsWindowState{};
    g_recwin = RecordingsWindowState{};
    g_rec_playing = false;
    g_rec_playing_path.clear();
    g_setup = SetupWindowState{};
    g_setup.embedded = false;
    g_fake_panel = QuickPanelState{};
    g_fake_rec_source = RECORDER_SOURCE_STEREO;
    g_fake_auto_level = false;
    g_fake_stereo_eq = false;
    g_fake_output_mp4 = false;
    g_fake_setup_status.clear();
    recorder_test_set_fake_state(false, false, 0.0);
    recorder_set_app_target("", "");
    test_profile_store_reset();
    test_history_store_clear();
    scan_profile_dir();
    g_profile = "Gaming";
    if (!load_profile_file(g_profile, &g_cfg))
        g_cfg = default_lighteq_config();
    g_cfg.enabled = true;
    g_manual_preamp_db = g_cfg.preamp_db;
    capture_dirty_baseline(nullptr);
    g_unsaved = false;
    g_base_clip = g_clip_guard;
}

static std::vector<RenderLabelProbe> probes_main()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"eq response", 32, 12, 150, 28);
    add(L"profile", kProfileL + 10, kProfileT + 3, kProfileL + 200, kProfileB - 3);
    add(L"preamp", 36, 82, 130, 102);
    add(L"bass gain", 36, 116, 130, 136);
    add(L"bass freq", 36, 150, 130, 170);
    add(L"recordings button", kRecListBtnL + 6, kRecListBtnT + 6, kRecListBtnR - 6,
        kRecListBtnB - 6);
    return v;
}

static std::vector<RenderLabelProbe> probes_settings()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 32, 8, 200, 42);
    add(L"system readiness", 44, 86, 200, 102);
    add(L"readiness status", 44, 106, 400, 124);
    add(L"readiness detail", 44, 132, 400, 146);
    add(L"desktop shortcut", 44, 259, 280, 276);
    add(L"start menu shortcut", 44, 293, 280, 310);
    add(L"updates card", 44, 668, 250, 684);
    add(L"update status", 44, 686, 400, 708);
    add(L"copy report", 770, 690, 902, 720);
    add(L"about credits", 44, 758, 250, 774);
    add(L"created by", 44, 794, 400, 810);
    add(L"github link", 750, 768, 910, 792);
    return v;
}

static std::vector<RenderLabelProbe> probes_microphone()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 32, 8, 260, 42);
    if (!g_mic_available)
        add(L"no mic", 44, 108, 400, 132);
    else {
        add(L"main volume", 44, 88, 200, 108);
        add(L"mic effects", 44, 228, 300, 250);
    }
    return v;
}

static std::vector<RenderLabelProbe> probes_connectors()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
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

static std::vector<RenderLabelProbe> probes_presets()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 32, 8, 240, 42);
    add(L"nav button", (float)(preset_header_nav_l() + 4), 26,
        (float)(preset_header_nav_r() - 4), 50);
    const int fy = g_presets.embedded ? 796 : 538;
    add(L"footer", 28, (float)fy, 400, (float)(fy + 18));
    if (g_presets.show_history) {
        add(L"snap header", 28, 90, 300, 108);
        if (g_presets.history_rows.size() > 1)
            add(L"first row", 68, 130, 260, 150);
    } else {
        add(L"column title", 28, 90, 300, 108);
        if (!g_presets.user_rows.empty() || !g_presets.default_rows.empty())
            add(L"first row", 68, 128, 260, 152);
        else
            add(L"empty list", 32, 130, 260, 150);
    }
    return v;
}

static std::vector<RenderLabelProbe> probes_recordings()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 32, 8, 320, 42);
    const int fy = g_recwin.embedded ? 796 : 538;
    add(L"footer", 28, (float)fy, 400, (float)(fy + 18));
    if (g_recwin.items.empty())
        add(L"empty", 28, 104, 240, 124);
    else
        add(L"row name", 70, 98, 250, 120);
    return v;
}

static std::vector<RenderLabelProbe> probes_setup()
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 32, 8, 220, 42);
    add(L"source label", 44, 90, 120, 106);
    add(L"source desc", 44, 106, 300, 128);
    add(L"app label", 44, 201, 220, 221);
    add(L"app value", 294, 206, 480, 232);
    add(L"output format", 44, 351, 200, 371);
    return v;
}

static std::vector<RenderLabelProbe> probes_tray(const QuickPanelState& f, bool confirm)
{
    std::vector<RenderLabelProbe> v;
    auto add = [&](const wchar_t* label, float l, float t, float r, float b) {
        v.push_back({ label, l, t, r, b });
    };
    add(L"title", 55, 14, 215, 34);
    if (f.scroll_max == 0) {
        add(L"preset", 84, 124, 224, 152);
        if (f.row_count > 0) {
            const RECT r0 = quick_shift_rect(&f, f.rc_rows[0]);
            add(L"row label", (float)(r0.left + 40), (float)r0.top,
                (float)(r0.right - 20), (float)r0.bottom);
        }
        if (confirm && g_unsaved) {
            const RECT rd = quick_shift_rect(&f, f.rc_discard);
            const RECT yes = quick_shift_rect(&f, f.rc_confirm_yes);
            add(L"confirm", (float)(rd.left + 10), (float)rd.top, (float)(yes.left - 4),
                (float)rd.bottom);
        }
    }
    return v;
}

static void flow_main_click(int x, int y, bool down_and_up = true)
{
    HWND h = flow_hwnd();
    wnd_proc(h, WM_LBUTTONDOWN, 0, flow_xy(x, y));
    if (down_and_up)
        wnd_proc(h, WM_LBUTTONUP, 0, flow_xy(x, y));
}

static void flow_presets_click(int x, int y)
{
    presets_proc(nullptr, WM_LBUTTONDOWN, 0, flow_xy(x, y));
    presets_proc(nullptr, WM_LBUTTONUP, 0, flow_xy(x, y));
}

static void flow_recordings_click(int x, int y)
{
    recordings_proc(nullptr, WM_LBUTTONDOWN, 0, flow_xy(x, y));
    recordings_proc(nullptr, WM_LBUTTONUP, 0, flow_xy(x, y));
}

static void flow_recordings_dblclick(int x, int y)
{
    recordings_proc(nullptr, WM_LBUTTONDBLCLK, 0, flow_xy(x, y));
}

static void flow_recordings_key(UINT vk)
{
    recordings_proc(nullptr, WM_KEYDOWN, vk, 0);
}

static void flow_recordings_char(wchar_t c)
{
    recordings_proc(nullptr, WM_CHAR, (WPARAM)c, 0);
}

static void flow_recordings_type_rename(const wchar_t* text)
{
    while (!g_recwin.rename_input.empty())
        flow_recordings_char(8);
    for (const wchar_t* p = text; p && *p; ++p)
        flow_recordings_char(*p);
    flow_recordings_char(L'\r');
}

static void flow_setup_click(int x, int y)
{
    setup_proc(nullptr, WM_LBUTTONDOWN, 0, flow_xy(x, y));
    setup_proc(nullptr, WM_LBUTTONUP, 0, flow_xy(x, y));
}

static void flow_tray_click(QuickPanelState& f, int x, int y)
{
    quick_panel_dispatch(&f, nullptr, WM_LBUTTONDOWN, 0, flow_xy(x, y));
    quick_panel_dispatch(&f, nullptr, WM_LBUTTONUP, 0, flow_xy(x, y));
}

static int flow_cx(const RECT& r) { return (r.left + r.right) / 2; }
static int flow_cy(const RECT& r) { return (r.top + r.bottom) / 2; }

static void flow_tray_layout(QuickPanelState& f)
{
    f = QuickPanelState{};
    f.hover = f.pressed = f.dragging = -1;
    f.row_id[0] = QUICK_ROW_REFRESH;
    f.row_label[0] = "Refresh";
    f.row_glyph[0] = L"\uE72C";
    f.row_id[1] = QUICK_ROW_OPEN;
    f.row_label[1] = "Open LightAPO";
    f.row_glyph[1] = L"\uE8A7";
    f.row_count = 2;
    quick_panel_layout(&f);
}

static LightEqMeterShared g_flow_meter = {};

static int flow_find_label(const std::vector<PresetListRow>& rows, const char* label)
{
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].label == label)
            return (int)i;
    return -1;
}

static int flow_preset_row_y(int slot)
{
    return kPresetListY + slot * kPresetRowPitch + kPresetRowH / 2;
}

// ---------------- flows ----------------

static void flow_prompts(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"prompts", L"light-96", out);
    static std::string pout;
    const int pw = px(420.0f), ph = px(150.0f);
    auto pstep = [&](const wchar_t* desc, auto body) {
        rep.step_dynamic(desc, body, flow_paint_prompt, pw, ph, g_theme.bg,
                         [] { return flow_prompt_probes(); });
    };

    flow_queue_prompt(PromptKind::ClickOk, "Renamed");
    pstep(L"text prompt: click OK returns typed text", [&] {
        pout.clear();
        bool ok = prompt_text(nullptr, "Rename preset", "New preset name:", "Gaming", &pout);
        UX_EXPECT(rep, ok && pout == "Renamed", "OK click should return typed name");
        UX_EXPECT(rep, g_flow_prompt_seen.input && !g_flow_prompt_seen.alert &&
                           g_seen_ok == "OK" && g_seen_cancel == "Cancel",
                  "text prompt fields");
        UX_EXPECT(rep, prompt_button_at(&g_flow_prompt_seen, 163, 113) == 1 &&
                           prompt_button_at(&g_flow_prompt_seen, 257, 113) == 2 &&
                           prompt_button_at(&g_flow_prompt_seen, 5, 140) == 0,
                  "text prompt button hit-test");
    });

    flow_queue_prompt(PromptKind::Enter, "Rock 2");
    pstep(L"text prompt: Enter confirms with typed text", [&] {
        pout.clear();
        bool ok = prompt_text(nullptr, "Save preset", "Preset name:", "Gaming", &pout);
        UX_EXPECT(rep, ok && pout == "Rock 2", "Enter should confirm");
        UX_EXPECT(rep, prompt_key_command(&g_flow_prompt_seen, VK_ESCAPE) == IDCANCEL,
                  "Escape maps to cancel");
    });

    flow_queue_prompt(PromptKind::Esc);
    pstep(L"text prompt: Escape cancels", [&] {
        pout = "stale";
        bool ok = prompt_text(nullptr, "Save preset", "Preset name:", "Gaming", &pout);
        UX_EXPECT(rep, !ok, "Escape must cancel");
        UX_EXPECT(rep, prompt_key_command(&g_flow_prompt_seen, VK_RETURN) == IDOK,
                  "Enter maps to OK");
    });

    flow_queue_prompt(PromptKind::ClickCancel);
    pstep(L"text prompt: click Cancel returns false", [&] {
        pout.clear();
        bool ok = prompt_text(nullptr, "Save preset", "Preset name:", "Gaming", &pout);
        UX_EXPECT(rep, !ok, "Cancel click must return false");
    });

    flow_queue_prompt(PromptKind::Enter);
    pstep(L"confirm prompt: Enter accepts", [&] {
        bool ok = prompt_confirm(nullptr, "Overwrite preset",
                                 "Preset \"Rock\" already exists. Overwrite?", "Overwrite");
        UX_EXPECT(rep, ok, "Enter should accept confirm");
        UX_EXPECT(rep, g_seen_ok == "Overwrite" &&
                           g_seen_label.find("Overwrite?") != std::string::npos,
                  "confirm prompt fields");
    });

    flow_queue_prompt(PromptKind::Esc);
    pstep(L"confirm prompt: Escape cancels", [&] {
        bool ok = prompt_confirm(nullptr, "Delete preset", "Delete preset \"Movies\"?",
                                 "Delete");
        UX_EXPECT(rep, !ok, "Escape must cancel confirm");
    });

    flow_queue_prompt(PromptKind::Enter);
    pstep(L"alert prompt: Enter acknowledges", [&] {
        bool ok = prompt_alert(nullptr, "Recorder", "Could not start recording.");
        UX_EXPECT(rep, ok, "Enter should acknowledge alert");
        UX_EXPECT(rep, g_flow_prompt_seen.alert && g_seen_cancel.empty(),
                  "alert has a single OK button");
        UX_EXPECT(rep, prompt_button_at(&g_flow_prompt_seen, 210, 113) == 1 &&
                           prompt_button_at(&g_flow_prompt_seen, 257, 113) == 0 &&
                           prompt_button_at(&g_flow_prompt_seen, 163, 113) == 0,
                  "alert OK is the centered single button only");
    });

    flow_queue_prompt(PromptKind::Esc);
    pstep(L"alert prompt: Escape acknowledges (single OK)", [&] {
        bool ok = prompt_alert(nullptr, "Recorder", "Could not start recording.");
        UX_EXPECT(rep, ok, "Escape on alert maps to the only button");
    });

    rep.step_dynamic(L"prompt: outside click resolves no button",
             [&] {
                 PromptState st = {};
                 st.alert = false;
                 UX_EXPECT(rep, prompt_button_at(&st, 5, 140) == 0,
                           "outside prompt buttons is none");
                 UX_EXPECT(rep, g_flow_prompts.empty(), "all scripted prompts consumed");
             },
             flow_paint_prompt, pw, ph, g_theme.bg, [] { return flow_prompt_probes(); });
    flow_done(rep, sum);
}

static void flow_main_bypass_clip(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_bypass_clip", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };

    rep.step(L"bypass button toggles EQ off",
             [&] {
                 UX_EXPECT(rep, g_cfg.enabled, "starts enabled");
                 flow_main_click((kBypassL + kBypassR) / 2, (kBypassT + kBypassB) / 2);
                 UX_EXPECT(rep, !g_cfg.enabled, "bypass click disables EQ");
                 UX_EXPECT(rep, std::string(g_status) == "EQ bypassed", "status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"bypass button toggles EQ on again",
             [&] {
                 flow_main_click((kBypassL + kBypassR) / 2, (kBypassT + kBypassB) / 2);
                 UX_EXPECT(rep, g_cfg.enabled, "second click enables EQ");
                 UX_EXPECT(rep, std::string(g_status) == "EQ enabled", "status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"CLIP button toggles auto clip off",
             [&] {
                 UX_EXPECT(rep, g_clip_guard, "auto clip starts on");
                 flow_main_click(904, 550);
                 UX_EXPECT(rep, !g_clip_guard, "CLIP click disables auto clip");
                 UX_EXPECT(rep, std::string(g_status) == "Auto clip disabled", "status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"auto clip lowers preamp on fresh clip tick and CLIP shows red",
             [&] {
                 flow_main_click(904, 550); // auto clip back on
                 UX_EXPECT(rep, g_clip_guard, "auto clip on");
                 g_flow_meter = LightEqMeterShared{};
                 g_flow_meter.magic = LIGHTEQ_METER_MAGIC;
                 g_flow_meter.active = 1;
                 g_flow_meter.update_tick = (LONG)GetTickCount();
                 g_flow_meter.clip_tick = (LONG)GetTickCount();
                 if (g_flow_meter.clip_tick == 0)
                     g_flow_meter.clip_tick = 1;
                 g_flow_meter.max_l_bits = leqm_float_to_bits(1.2f);
                 g_flow_meter.max_r_bits = leqm_float_to_bits(0.9f);
                 g_flow_meter.peak_l_bits = leqm_float_to_bits(1.2f);
                 g_flow_meter.peak_r_bits = leqm_float_to_bits(0.9f);
                 g_meter = &g_flow_meter;
                 g_disp_l = 1.0f;
                 g_disp_r = 0.8f;
                 g_num_l = 1.0f;
                 g_num_r = 0.8f;
                 g_cfg.preamp_db = 0.0;
                 g_manual_preamp_db = 0.0;
                 g_clip_last_tick = 0;
                 g_clip_last_reduce = 0;
                 g_cfg.limiter_enabled = false;
                 wnd_proc(flow_hwnd(), WM_TIMER, TIMER_METER, 0);
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db + 1.0) < 0.001,
                           "fresh clip lowers preamp by exactly 1 dB");
                 UX_EXPECT(rep, std::fabs(g_manual_preamp_db) < 0.001,
                           "manual preamp baseline stays untouched");
                 UX_EXPECT(rep, std::string(g_status).find("Auto clip: preamp -1.00 dB") == 0,
                           "auto clip status feedback");
                 UX_EXPECT(rep, g_disp_l >= 1.0f && g_num_l >= 1.0f, "meter shows clip peak");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"auto clip stops at kPreampMin",
             [&] {
                 g_cfg.preamp_db = kPreampMin + 0.4;
                 for (int i = 0; i < 3; ++i) {
                     ++g_flow_meter.clip_tick;
                     if (g_flow_meter.clip_tick == 0)
                         g_flow_meter.clip_tick = 1;
                     g_clip_last_tick = 0;
                     g_clip_last_reduce = 0;
                     g_flow_meter.update_tick = (LONG)GetTickCount();
                     wnd_proc(flow_hwnd(), WM_TIMER, TIMER_METER, 0);
                 }
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMin) < 0.001,
                           "auto clip clamps at kPreampMin");
                 g_meter = nullptr;
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_main_nav(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_nav", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };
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
    g_realtek_detected = false;
    g_conn_pins.clear();

    rep.step(L"Settings button opens Settings page",
             [&] {
                 flow_main_click((kSettingsL + kSettingsR) / 2, (kSettingsT + kSettingsB) / 2);
                 UX_EXPECT(rep, g_view == 1, "Settings click sets view 1");
             },
             paint, w, h, g_theme.bg, probes_settings());

    rep.step(L"Microphone shortcut opens Microphone page (fake state, no COM)",
             [&] {
                 flow_main_click((kMicNavL + kMicNavR) / 2, (kMicNavT + kMicNavB) / 2);
                 UX_EXPECT(rep, g_view == 2, "Microphone click sets view 2");
                 UX_EXPECT(rep, g_mic_available && g_mic_volume == 0.65f,
                           "fake microphone state preserved");
             },
             paint, w, h, g_theme.bg, probes_microphone());

    rep.step(L"Back from Microphone returns to Settings",
             [&] {
                 flow_main_click((kBackL + kBackR) / 2, (kBackT + kBackB) / 2);
                 UX_EXPECT(rep, g_view == 1, "Back from mic returns to settings");
             },
             paint, w, h, g_theme.bg, probes_settings());

    rep.step(L"Connectors shortcut opens Connectors page (fake state, no COM)",
             [&] {
                 flow_main_click((kConnNavL + kConnNavR) / 2, (kConnNavT + kConnNavB) / 2);
                 UX_EXPECT(rep, g_view == 3, "Connectors click sets view 3");
             },
             paint, w, h, g_theme.bg, probes_connectors());

    rep.step(L"Back from Connectors returns to Settings",
             [&] {
                 flow_main_click((kBackL + kBackR) / 2, (kBackT + kBackB) / 2);
                 UX_EXPECT(rep, g_view == 1, "Back from connectors returns to settings");
             },
             paint, w, h, g_theme.bg, probes_settings());

    rep.step(L"Escape from Settings returns to main page",
             [&] {
                 wnd_proc(flow_hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
                 UX_EXPECT(rep, g_view == 0, "Escape from settings returns to main");
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_settings_readiness(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"settings_readiness", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };
    HWND fh = flow_hwnd();

    rep.step(L"Settings shows readiness and DEV walls block repair/update",
             [&] {
                 flow_main_click((kSettingsL + kSettingsR) / 2, (kSettingsT + kSettingsB) / 2);
                 UX_EXPECT(rep, g_view == 1, "Settings opens");
                 UX_EXPECT(rep, readiness_all_ok(readiness_snapshot()),
                           "fake readiness reports all checks passed");
                 const int row_x = 400;
                 const int desktop_y = kSetRowY + 2 * kSetRowH + kSetRowH / 2;
                 flow_main_click(row_x, desktop_y);
                 UX_EXPECT(rep, g_fake_shortcut_desktop, "Desktop shortcut toggle creates user shortcut");
                 const int startmenu_y = kSetRowY + 3 * kSetRowH + kSetRowH / 2;
                 flow_main_click(row_x, startmenu_y);
                 UX_EXPECT(rep, g_fake_shortcut_start_menu, "Start Menu shortcut toggle creates user shortcut");
                 flow_main_click(row_x, desktop_y);
                 UX_EXPECT(rep, !g_fake_shortcut_desktop, "Desktop shortcut toggle removes user shortcut");
                 flow_main_click((kRepairBtnL + kRepairBtnR) / 2,
                                 (kRepairBtnT + kRepairBtnB) / 2);
                 UX_EXPECT(rep, g_test_repair_launches == 0, "DEV blocks repair launch");
                 flow_main_click((kUpdateBtnL + kUpdateBtnR) / 2,
                                 (kUpdateBtnT + kUpdateBtnB) / 2);
                 UX_EXPECT(rep, g_test_update_check_count == 0,
                           "DEV blocks update network check");
                 flow_main_click((kAboutLinkL + kAboutLinkR) / 2,
                                 (kAboutLinkT + kAboutLinkB) / 2);
                 UX_EXPECT(rep, g_test_about_link_opens == 0,
                           "DEV blocks About GitHub link");
             },
             paint, w, h, g_theme.bg, probes_settings());

    rep.step(L"Repair button launches fake repair when readiness needs attention",
             [&] {
                 lighteq_set_dev_mode(false);
                 g_fake_readiness.apo_registered = false;
                 g_fake_readiness.active_render_devices_with_apo = 0;
                 flow_main_click((kRepairBtnL + kRepairBtnR) / 2,
                                 (kRepairBtnT + kRepairBtnB) / 2);
                 UX_EXPECT(rep, g_test_repair_launches == 1, "Repair launched");
                 flow_main_click((kAboutLinkL + kAboutLinkR) / 2,
                                 (kAboutLinkT + kAboutLinkB) / 2);
                 UX_EXPECT(rep, g_test_about_link_opens == 1,
                           "About GitHub link opens via ShellExecute fake");
                 UX_EXPECT(rep, readiness_summary_line(readiness_snapshot()).rfind(
                                     "Needs repair:", 0) == 0,
                           "readiness reports the missing APO");
             },
             paint, w, h, g_theme.bg, probes_settings());

    rep.step(L"Update button checks, downloads and reports progress without network",
             [&] {
                 g_fake_readiness = ReadinessState{};
                 g_fake_readiness.installed = true;
                 g_fake_readiness.installed_version = LIGHTAPO_VERSION_ANSI;
                 g_fake_readiness.apo_registered = true;
                 g_fake_readiness.apo_dll_exists = true;
                 g_fake_readiness.audio_service_exists = true;
                 g_fake_readiness.audio_service_running = true;
                 g_fake_readiness.active_render_devices = 1;
                 g_fake_readiness.active_render_devices_with_apo = 1;
                 g_update_latest.clear();
                 g_update_url.clear();
                 g_update_setup_url.clear();
                 g_update_sha_url.clear();
                 g_update_checked = false;
                 flow_main_click((kUpdateBtnL + kUpdateBtnR) / 2,
                                 (kUpdateBtnT + kUpdateBtnB) / 2);
                 UX_EXPECT(rep, g_test_update_check_count == 1 &&
                                    g_update_checked, "Check now runs fake check");
                 g_update_latest = "9.9.9";
                 g_update_setup_url =
                     "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe";
                 g_update_sha_url =
                     "https://github.com/LightSuite/LightAPO/releases/download/v9.9.9/LightAPO-Setup.exe.sha256";
                 flow_main_click((kUpdateBtnL + kUpdateBtnR) / 2,
                                 (kUpdateBtnT + kUpdateBtnB) / 2);
                 UX_EXPECT(rep, g_test_update_install_count == 1 &&
                                    g_update_stage == UPDATE_STAGE_INSTALLING,
                           "Download & Install starts fake install");
                 wnd_proc(fh, WM_UPDATE_PROGRESS, UPDATE_STAGE_DOWNLOADING, 42);
                 UX_EXPECT(rep, g_update_stage == UPDATE_STAGE_DOWNLOADING &&
                                    g_update_percent == 42,
                           "download progress updates state");
                 auto* bad = new UpdateInstallResult();
                 bad->ok = false;
                 bad->canceled = false;
                 bad->message = "Update download failed verification (SHA-256 mismatch).";
                 wnd_proc(fh, WM_UPDATE_INSTALL_RESULT, 0, (LPARAM)bad);
                 UX_EXPECT(rep, g_update_stage == UPDATE_STAGE_IDLE &&
                                    g_update_install_error.find("SHA-256 mismatch") !=
                                        std::string::npos,
                           "verification failure is shown as an error");
             },
             paint, w, h, g_theme.bg, probes_settings());
    flow_done(rep, sum);
}

static void flow_main_sliders(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_sliders", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };
    HWND fh = flow_hwnd();

    rep.step(L"top sliders drag and clamp at max/min",
             [&] {
                 const int preamp_x = kTrackX + kTrackW / 2;
                 flow_main_click(preamp_x, kPreampY, false);
                 update_from_mouse(fh, kTrackX + kTrackW + 80, kPreampY);
                 wnd_proc(fh, WM_LBUTTONUP, 0, flow_xy(kTrackX + kTrackW + 80, kPreampY));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMax) < 1e-6 &&
                                    std::fabs(g_manual_preamp_db - kPreampMax) < 1e-6,
                           "preamp drag clamps at max");
                 flow_main_click(kTrackX + kTrackW / 2, kBassGainY, false);
                 update_from_mouse(fh, kTrackX - 80, kBassGainY);
                 wnd_proc(fh, WM_LBUTTONUP, 0, flow_xy(kTrackX - 80, kBassGainY));
                 UX_EXPECT(rep, std::fabs(g_cfg.lowshelf_gain_db - kBassGainMin) < 1e-6,
                           "bass gain drag clamps at min");
                 flow_main_click(kTrackX + kTrackW / 2, kBassFreqY, false);
                 update_from_mouse(fh, kTrackX + kTrackW + 80, kBassFreqY);
                 wnd_proc(fh, WM_LBUTTONUP, 0, flow_xy(kTrackX + kTrackW + 80, kBassFreqY));
                 UX_EXPECT(rep, std::fabs(g_cfg.lowshelf_fc - kBassFreqMax) < 1e-6,
                           "bass freq drag clamps at max");
                 UX_EXPECT(rep, g_unsaved, "edits mark preset unsaved");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"preamp wheel increments and clamps at max",
             [&] {
                 flow_reset_all();
                 g_wheel_accum = 0;
                 const int x = kTrackX + 120, y = kPreampY;
                 const double before = g_cfg.preamp_db;
                 wnd_proc(fh, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA), flow_xy(x, y));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - (before + kPreampStep)) < 1e-6,
                           "wheel up raises preamp one step");
                 for (int i = 0; i < 400; ++i)
                     wnd_proc(fh, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA), flow_xy(x, y));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMax) < 1e-6,
                           "wheel clamps at kPreampMax");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"bass freq wheel down clamps at min",
             [&] {
                 g_wheel_accum = 0;
                 const int x = kTrackX + 120, y = kBassFreqY;
                 for (int i = 0; i < 400; ++i)
                     wnd_proc(fh, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA), flow_xy(x, y));
                 UX_EXPECT(rep, std::fabs(g_cfg.lowshelf_fc - kBassFreqMin) < 1e-6,
                           "wheel clamps bass freq at kBassFreqMin");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"band fader drag/wheel and clamping",
             [&] {
                 flow_reset_all();
                 const int idx = 8;
                 const int bx = (int)band_center_x(idx);
                 flow_main_click(bx, kFaderTop + 40, false);
                 UX_EXPECT(rep, g_drag_kind == DRAG_BAND && g_drag_band == idx,
                           "press starts band drag on nearest band");
                 update_from_mouse(fh, bx, kFaderTop - 100);
                 UX_EXPECT(rep, std::fabs(g_cfg.bands[idx].gain - kBandMax) < 1e-6,
                           "band drag up clamps at kBandMax");
                 update_from_mouse(fh, bx, kFaderBottom + 100);
                 UX_EXPECT(rep, std::fabs(g_cfg.bands[idx].gain - kBandMin) < 1e-6,
                           "band drag down clamps at kBandMin");
                 wnd_proc(fh, WM_LBUTTONUP, 0, flow_xy(bx, kFaderBottom + 100));
                 UX_EXPECT(rep, g_drag_kind == DRAG_NONE, "release ends band drag");
                 g_wheel_accum = 0;
                 wnd_proc(fh, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA), flow_xy(bx, kFaderTop + 20));
                 UX_EXPECT(rep, std::fabs(g_cfg.bands[idx].gain - (kBandMin + kBandStep)) < 1e-6,
                           "wheel on band raises one step from min");
                 for (int i = 0; i < 200; ++i)
                     wnd_proc(fh, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA),
                              flow_xy(bx, kFaderTop + 20));
                 UX_EXPECT(rep, std::fabs(g_cfg.bands[idx].gain - kBandMin) < 1e-6,
                           "band wheel clamps at min");
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_main_profile_save(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_profile_save", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };

    rep.step(L"profile button opens Presets window hook",
             [&] {
                 flow_main_click(kProfileL + 40, (kProfileT + kProfileB) / 2);
                 UX_EXPECT(rep, g_test_opened_window == "presets",
                           "profile button requests Presets window");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"edit marks preset unsaved and shows Save/Ignore",
             [&] {
                 g_cfg.lowshelf_gain_db += 1.0;
                 refresh_dirty(flow_hwnd());
                 UX_EXPECT(rep, g_unsaved, "edit sets unsaved");
                 UX_EXPECT(rep, point_in_save(692, 35) && point_in_ignore(756, 35),
                           "Save/Ignore hit areas active when unsaved");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Save click keeps same preset after name prompt",
             [&] {
                 const int before = g_flow_prompt_count;
                 flow_queue_prompt(PromptKind::Enter, "Gaming");
                 flow_main_click(692, 35);
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1, "Save opened name prompt");
                 UX_EXPECT(rep, g_seen_label == "Preset name:" && g_seen_initial == "Gaming" &&
                                    g_seen_ok == "OK",
                           "save prompt fields");
                 UX_EXPECT(rep, !g_unsaved && g_profile == "Gaming" &&
                                    std::string(g_status) == "Preset saved",
                           "same-name save succeeds");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Save as new preset updates profile and store",
             [&] {
                 g_cfg.lowshelf_gain_db += 0.5;
                 refresh_dirty(flow_hwnd());
                 const int before = g_flow_prompt_count;
                 flow_queue_prompt(PromptKind::Enter, "Fresh Mix");
                 flow_main_click(692, 35);
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1, "Save opened name prompt");
                 UX_EXPECT(rep, g_profile == "Fresh Mix" && !g_unsaved,
                           "new profile selected after save");
                 UX_EXPECT(rep, test_profile_store_has("Fresh Mix"), "fake store has new preset");
                 UX_EXPECT(rep, std::string(g_status) == "Preset saved: Fresh Mix",
                           "status names saved preset");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Save over existing preset confirms overwrite",
             [&] {
                 g_cfg.lowshelf_gain_db += 0.5;
                 refresh_dirty(flow_hwnd());
                 const int before = g_flow_prompt_count;
                 flow_queue_prompt(PromptKind::Enter, "Rock");
                 flow_queue_prompt(PromptKind::Enter);
                 flow_main_click(692, 35);
                 UX_EXPECT(rep, g_flow_prompt_count == before + 2, "name + overwrite prompts");
                 UX_EXPECT(rep, g_seen_ok == "Overwrite" &&
                                    g_seen_label ==
                                        "Preset \"Rock\" already exists. Overwrite?",
                           "overwrite confirm text");
                 UX_EXPECT(rep, g_profile == "Rock" && !g_unsaved,
                           "confirmed overwrite switches profile");
                 UX_EXPECT(rep, std::string(g_status) == "Preset saved: Rock",
                           "overwrite saved");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"overwrite confirm cancel keeps existing preset unsaved",
             [&] {
                 g_cfg.lowshelf_gain_db += 0.5;
                 refresh_dirty(flow_hwnd());
                 const int before = g_flow_prompt_count;
                 flow_queue_prompt(PromptKind::Enter, "Movies");
                 flow_queue_prompt(PromptKind::Esc);
                 flow_main_click(692, 35);
                 UX_EXPECT(rep, g_flow_prompt_count == before + 2, "name + confirm prompts");
                 UX_EXPECT(rep, g_profile == "Rock" && g_unsaved,
                           "cancel keeps profile and unsaved edits");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Ignore/Discard click reloads saved preset",
             [&] {
                 UX_EXPECT(rep, g_unsaved, "still unsaved before discard");
                 flow_main_click(756, 35);
                 UX_EXPECT(rep, !g_unsaved, "discard clears unsaved");
                 UX_EXPECT(rep, g_profile == "Rock", "profile unchanged");
                 UX_EXPECT(rep, std::string(g_status) == "Profile: Rock",
                           "reload status feedback");
                 UX_EXPECT(rep, std::fabs(g_cfg.lowshelf_gain_db - 4.0) < 1e-6,
                           "fake Rock config restored");
                 UX_EXPECT(rep, g_flow_prompts.empty(), "no leftover scripted prompts");
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_main_mixer_open(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_mixer_open", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };
    rep.step(L"Mixer button requests Mixer window; DEV mixer lists no live sessions",
             [&] {
                 UX_EXPECT(rep, point_in_mixer((kMixerL + kMixerR) / 2, (kMixerT + kMixerB) / 2),
                           "Mixer button hit area");
                 flow_main_click((kMixerL + kMixerR) / 2, (kMixerT + kMixerB) / 2);
                 UX_EXPECT(rep, g_test_opened_window == "mixer",
                           "Mixer click requests Mixer window");
                 MixerSessions dev_sessions;
                 dev_sessions.refresh();
                 UX_EXPECT(rep, dev_sessions.tracks().empty(),
                           "DEV mixer refresh lists no live app sessions (wall)");
                 dev_sessions.set_master_volume(0.25f);
                 UX_EXPECT(rep, !dev_sessions.master_volume(nullptr),
                           "DEV mixer has no live endpoint volume");
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_main_recorder(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"main_recorder", L"light-96", out);
    const int w = px((float)kClientW), h = px((float)kClientH);
    auto paint = [&](HDC dc) { paint_all(dc); };

    rep.step(L"Record is blocked in DEV (no recorder start, alert shown)",
             [&] {
                 flow_queue_prompt(PromptKind::Enter);
                 const int before = g_flow_prompt_count;
                 flow_main_click((kRecButtonL + kRecButtonR) / 2,
                                 (kRecButtonT + kRecButtonB) / 2);
                 UX_EXPECT(rep, !recorder_is_recording(), "recorder never starts in DEV");
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1, "failure alert shown");
                 UX_EXPECT(rep, g_seen_label == "Could not start recording.",
                           "alert explains blocked start");
                 UX_EXPECT(rep, std::string(g_status) == "Could not start recording",
                           "status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Pause control appears only while recording (fake state)",
             [&] {
                 UX_EXPECT(rep, recorder_control_at((kRecPauseL + kRecPauseR) / 2,
                                                    (kRecPauseT + kRecPauseB) / 2) ==
                                    REC_CTL_NONE,
                           "Pause not hit while idle");
                 toggle_recording_pause(flow_hwnd());
                 UX_EXPECT(rep, std::string(g_status) == "Could not start recording",
                           "Pause no-op while idle");
                 recorder_test_set_fake_state(true, false, 12.5);
                 g_rec_ui_active = true;
                 UX_EXPECT(rep, recorder_control_at((kRecPauseL + kRecPauseR) / 2,
                                                    (kRecPauseT + kRecPauseB) / 2) ==
                                    REC_CTL_PAUSE,
                           "Pause hit while recording");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Pause click pauses fake recording",
             [&] {
                 UX_EXPECT(rep, recorder_is_recording() && !recorder_is_paused(),
                           "fake recording active before pause");
                 flow_main_click((kRecPauseL + kRecPauseR) / 2,
                                 (kRecPauseT + kRecPauseB) / 2);
                 UX_EXPECT(rep, recorder_is_paused(), "Pause sets paused");
                 UX_EXPECT(rep, std::string(g_status) == "Recording paused",
                           "pause status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Pause click resumes fake recording",
             [&] {
                 flow_main_click((kRecPauseL + kRecPauseR) / 2,
                                 (kRecPauseT + kRecPauseB) / 2);
                 UX_EXPECT(rep, !recorder_is_paused() && recorder_is_recording(),
                           "Resume clears paused");
                 UX_EXPECT(rep, std::string(g_status) == "Recording resumed",
                           "resume status feedback");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Stop click ends fake recording (no file/audio)",
             [&] {
                 flow_main_click((kRecButtonL + kRecButtonR) / 2,
                                 (kRecButtonT + kRecButtonB) / 2);
                 UX_EXPECT(rep, !recorder_is_recording(), "stop clears fake recording");
                 UX_EXPECT(rep, std::string(g_status) == "Recording saved to Music\\LightAPO Recordings",
                           "stop status");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"Setup and Recordings buttons request their windows",
             [&] {
                 flow_main_click((kRecSettingsL + kRecSettingsR) / 2,
                                 (kRecSettingsT + kRecSettingsB) / 2);
                 UX_EXPECT(rep, g_test_opened_window == "setup", "Setup click requests setup");
                 flow_main_click((kRecListBtnL + kRecListBtnR) / 2,
                                 (kRecListBtnT + kRecListBtnB) / 2);
                 UX_EXPECT(rep, g_test_opened_window == "recordings",
                           "Recordings click requests recordings");
             },
             paint, w, h, g_theme.bg, probes_main());

    rep.step(L"mic/stereo sliders drag, clamp and disable auto-level",
             [&] {
                 g_rec_auto_level = true;
                 flow_main_click(kRecMicR, (kRecSliderHitT + kRecSliderHitB) / 2);
                 UX_EXPECT(rep, std::fabs(g_rec_mic_db - 24.0f) < 0.01f,
                           "mic slider clamps at +24 dB");
                 UX_EXPECT(rep, !g_rec_auto_level, "manual slider disables auto-level");
                 UX_EXPECT(rep, std::string(g_status) == "Manual volume mode",
                           "manual volume status");
                 flow_main_click(kRecStereoL, (kRecSliderHitT + kRecSliderHitB) / 2);
                 UX_EXPECT(rep, std::fabs(g_rec_stereo_db + 24.0f) < 0.01f,
                           "stereo slider clamps at -24 dB");
                 flow_main_click(kRecStereoR - 1, (kRecSliderHitT + kRecSliderHitB) / 2);
                 UX_EXPECT(rep, std::fabs(g_rec_stereo_db - 24.0f) < 0.01f,
                           "stereo slider clamps at +24 dB");
             },
             paint, w, h, g_theme.bg, probes_main());
    flow_done(rep, sum);
}

static void flow_presets(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"presets", L"light-96", out);
    g_presets = PresetsWindowState{};
    scan_profile_dir();
    presetwin_reload();
    const int w = px((float)kPresetWinW), h = px((float)kPresetWinH);
    auto paint = [&](HDC dc) { paint_presets_window(dc); };
    auto row_y = [](int slot) { return flow_preset_row_y(slot); };
    auto user_slot = [&](const char* label) {
        return flow_find_label(g_presets.user_rows, label);
    };
    auto default_slot = [&](const char* label) {
        return flow_find_label(g_presets.default_rows, label);
    };
    auto reload = [&] {
        scan_profile_dir();
        presetwin_reload();
    };

    rep.step(L"presets window shows user and default columns",
             [&] {
                 UX_EXPECT(rep, user_slot("Gaming") >= 0 && default_slot("Default") >= 0,
                           "user and default rows loaded from fake store");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"click user row applies preset",
             [&] {
                 const int slot = user_slot("Movies");
                 UX_EXPECT(rep, slot >= 0, "Movies row exists");
                 flow_presets_click(kPresetLeftX + 80, row_y(slot));
                 UX_EXPECT(rep, g_profile == "Movies", "profile switches to Movies");
                 UX_EXPECT(rep, !g_unsaved && std::string(g_status) == "Profile: Movies",
                           "load clears dirty and reports profile");
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db + 3.0) < 1e-6 &&
                                    std::fabs(g_cfg.lowshelf_gain_db - 6.0) < 1e-6 &&
                                    std::fabs(g_cfg.lowshelf_fc - 60.0) < 1e-6,
                           "Movies fake config applied");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"click default row applies preset",
             [&] {
                 const int slot = default_slot("Rock");
                 UX_EXPECT(rep, slot >= 0, "Rock row exists");
                 flow_presets_click(presets_right_list_x() + 80, row_y(slot));
                 UX_EXPECT(rep, g_profile == "Rock", "profile switches to Rock");
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db + 2.0) < 1e-6 &&
                                    std::fabs(g_cfg.lowshelf_gain_db - 4.0) < 1e-6,
                           "Rock fake config applied");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step_dynamic(L"Snapshots button switches to inline snapshots view",
             [&] {
                 LightEqConfig hcfg = default_lighteq_config();
                 hcfg.preamp_db = -4.0;
                 hcfg.clip_present = true;
                 hcfg.auto_clip = true;
                 test_history_store_add("Gaming - 2026-12-20 21:14", "C:\\fake\\h1.txt", hcfg);
                 LightEqConfig hcfg2 = hcfg;
                 hcfg2.preamp_db = -5.0;
                 test_history_store_add("Gaming - 2026-12-19 09:02", "C:\\fake\\h2.txt", hcfg2);
                 g_profile = "Gaming";
                 flow_presets_click((preset_header_nav_l() + preset_header_nav_r()) / 2, 38);
                 UX_EXPECT(rep, g_presets.show_history, "Snapshots opens history view");
                 UX_EXPECT(rep, g_presets.history_rows.size() == 3,
                           "header + two fake snapshots");
             },
             paint, w, h, g_theme.bg, [] { return probes_presets(); });

    rep.step(L"select snapshot row applies history config as unsaved",
             [&] {
                 const int slot = 1; // first non-header row
                 flow_presets_click(presets_hist_list_x() + 80,
                                    presets_snap_list_y() + slot * kPresetRowPitch +
                                        kPresetRowH / 2);
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db + 4.0) < 1e-6,
                           "snapshot config applied");
                 UX_EXPECT(rep, g_unsaved, "snapshot load leaves unsaved state");
                 UX_EXPECT(rep, std::string(g_status) == "Snapshot loaded - Save to keep",
                           "snapshot load status");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step_dynamic(L"Back returns from snapshots to presets",
             [&] {
                 flow_presets_click((preset_header_nav_l() + preset_header_nav_r()) / 2, 38);
                 UX_EXPECT(rep, !g_presets.show_history, "Back closes history view");
             },
             paint, w, h, g_theme.bg, [] { return probes_presets(); });

    rep.step(L"Delete row: confirm cancel keeps preset",
             [&] {
                 presetwin_clamp_scroll();
                 const int slot = user_slot("Work Calls");
                 UX_EXPECT(rep, slot >= 0, "Work Calls row exists");
                 g_flow_prompts.clear();
                 flow_queue_prompt(PromptKind::Esc);
                 const int before = g_flow_prompt_count;
                 const int ry = kPresetListY + slot * kPresetRowPitch;
                 flow_presets_click(kPresetLeftX + presets_list_w() - 32, ry + 20);
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1, "delete opened confirm");
                 UX_EXPECT(rep, g_seen_label == "Delete preset \"Work Calls\"?" &&
                                    g_seen_ok == "Delete",
                           "delete confirm text");
                 UX_EXPECT(rep, test_profile_store_has("Work Calls"),
                           "cancel keeps Work Calls");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"Delete row: confirm removes preset and shows feedback",
             [&] {
                 g_flow_prompts.clear();
                 flow_queue_prompt(PromptKind::Enter);
                 const int slot = user_slot("Work Calls");
                 UX_EXPECT(rep, slot >= 0, "Work Calls row still present");
                 const int ry = kPresetListY + slot * kPresetRowPitch;
                 flow_presets_click(kPresetLeftX + presets_list_w() - 32, ry + 20);
                 UX_EXPECT(rep, !test_profile_store_has("Work Calls"),
                           "confirmed delete removes preset");
                 UX_EXPECT(rep, g_presets.status == "Preset deleted", "feedback status");
                 UX_EXPECT(rep, user_slot("Work Calls") < 0, "row removed from list");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"Default preset Delete is disabled (protected)",
             [&] {
                 const int slot = default_slot("Default");
                 UX_EXPECT(rep, slot >= 0, "Default row exists");
                 UX_EXPECT(rep, preset_row_action_disabled("Default", PA_DELETE),
                           "Default delete disabled rule");
                 const int before = g_flow_prompt_count;
                 const int ry = kPresetListY + slot * kPresetRowPitch;
                 flow_presets_click(presets_right_list_x() + presets_list_w() - 32, ry + 20);
                 UX_EXPECT(rep, g_flow_prompt_count == before &&
                                    g_presets.pressed_action_btn == 0,
                           "disabled delete does nothing");
                 PresetActionResult r = action_delete_named(nullptr, "Default");
                 UX_EXPECT(rep, r == PresetActionResult::Failed &&
                                    std::string(g_status) == "Default preset cannot be deleted" &&
                                    g_flow_prompt_count == before,
                           "action-level Default delete guard");
                 UX_EXPECT(rep, test_profile_store_has("Default"), "Default still exists");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"rename flow: prompt renames active user preset",
             [&] {
                 select_profile(flow_hwnd(), "Movies");
                 UX_EXPECT(rep, g_profile == "Movies", "Movies selected");
                 g_flow_prompts.clear();
                 flow_queue_prompt(PromptKind::Enter, "Movies Renamed");
                 const int before = g_flow_prompt_count;
                 PresetActionResult r = action_rename_named(nullptr, "Movies");
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1 &&
                                    g_seen_label == "New preset name:" &&
                                    g_seen_initial == "Movies",
                           "rename prompt fields");
                 UX_EXPECT(rep, r == PresetActionResult::Done &&
                                    std::string(g_status) == "Preset renamed: Movies Renamed",
                           "rename succeeds");
                 UX_EXPECT(rep, g_profile == "Movies Renamed" &&
                                    test_profile_store_has("Movies Renamed") &&
                                    !test_profile_store_has("Movies"),
                           "active profile and store renamed");
                 reload();
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"Default preset rename is protected",
             [&] {
                 const int before = g_flow_prompt_count;
                 PresetActionResult r = action_rename_named(nullptr, "Default");
                 UX_EXPECT(rep, r == PresetActionResult::Failed &&
                                    std::string(g_status) == "Default preset cannot be renamed" &&
                                    g_flow_prompt_count == before,
                           "Default cannot be renamed");
                 UX_EXPECT(rep, test_profile_store_has("Default"), "Default still exists");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"scroll: wheel down clamps, rows scroll",
             [&] {
                 for (int i = 1; i <= 12; ++i) {
                     char name[32];
                     snprintf(name, sizeof(name), "User %02d", i);
                     test_profile_store_set(name, default_lighteq_config());
                 }
                 reload();
                 presetwin_clamp_scroll();
                 g_presets.user_scroll = 0;
                 const int count = (int)g_presets.user_rows.size();
                 const int max_scroll = preset_clamp_scroll(count, count, presets_visible_rows());
                 UX_EXPECT(rep, max_scroll > 0, "user list overflows");
                 for (int i = 0; i < 40; ++i)
                     presets_proc(nullptr, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA),
                                  flow_xy(kPresetLeftX + 80, 200));
                 UX_EXPECT(rep, g_presets.user_scroll == max_scroll,
                           "wheel down clamps at bottom");
                 for (int i = 0; i < 40; ++i)
                     presets_proc(nullptr, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA),
                                  flow_xy(kPresetLeftX + 80, 200));
                 UX_EXPECT(rep, g_presets.user_scroll == 0, "wheel up returns to top");
                 for (int i = 0; i < 3; ++i)
                     presets_proc(nullptr, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA),
                                  flow_xy(kPresetLeftX + 80, 200));
                 UX_EXPECT(rep, g_presets.user_scroll == 3, "wheel scrolls three rows");
             },
             paint, w, h, g_theme.bg, probes_presets());

    rep.step(L"scroll: scrollbar thumb drag clamps to bottom",
             [&] {
                 const int count = (int)g_presets.user_rows.size();
                 const int max_scroll = preset_clamp_scroll(count, count, presets_visible_rows());
                 const int sx = presets_scroll_x(0);
                 const int top = kPresetScrollTop;
                 const int bottom = kPresetScrollTop + presets_visible_rows() * kPresetRowPitch;
                 presets_proc(nullptr, WM_LBUTTONDOWN, 0, flow_xy(sx + 2, top + 4));
                 UX_EXPECT(rep, g_presets.user_scroll_dragging, "scrollbar press starts drag");
                 presets_proc(nullptr, WM_MOUSEMOVE, 0, flow_xy(sx + 2, bottom));
                 presets_proc(nullptr, WM_LBUTTONUP, 0, flow_xy(sx + 2, bottom));
                 UX_EXPECT(rep, !g_presets.user_scroll_dragging, "release ends drag");
                 UX_EXPECT(rep, g_presets.user_scroll == max_scroll,
                           "scrollbar drag clamps at bottom");
             },
             paint, w, h, g_theme.bg, probes_presets());
    flow_done(rep, sum);
}

static void flow_recordings(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"recordings", L"light-96", out);
    const int w = px((float)kRecWinW), h = px((float)kRecWinH);
    auto paint = [&](HDC dc) { paint_recordings_window(dc); };
    if (!g_rec_file_icon)
        g_rec_file_icon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    g_recwin = RecordingsWindowState{};
    g_rec_playing = false;
    g_rec_playing_path.clear();
    for (int i = 0; i < 12; ++i) {
        wchar_t name[64];
        swprintf_s(name, L"rec-%02d.mp3", i + 1);
        RecordingEntry e;
        e.path = std::wstring(L"C:\\fake\\") + name;
        e.name = wide_to_utf8(name);
        e.meta = "2026-01-03 21:14  -  8.2 MB";
        e.mtime = 100000 - i;
        g_recwin.items.push_back(e);
    }

    rep.step(L"row Copy button copies (fake clipboard) and shows feedback",
             [&] {
                 const int row = 1;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_click(368 + 28, ry + 23);
                 UX_EXPECT(rep, g_recwin.status.find("Copied: rec-02.mp3") == 0,
                           "copy status");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"row Play button starts fake playback (no audio)",
             [&] {
                 const int row = 1;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_click(432 + 38, ry + 23);
                 UX_EXPECT(rep, g_rec_playing && g_rec_playing_path == g_recwin.items[row].path,
                           "playback state set");
                 UX_EXPECT(rep, g_recwin.status == "Playing: rec-02.mp3", "play status");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"row Stop button stops fake playback",
             [&] {
                 const int row = 1;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_click(432 + 38, ry + 23);
                 UX_EXPECT(rep, !g_rec_playing, "playback stopped");
                 UX_EXPECT(rep, g_recwin.status == "Playback stopped: rec-02.mp3",
                           "stop status");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"scrollbar drag scrolls to bottom",
             [&] {
                 g_recwin.status.clear();
                 const int sx = recwin_scroll_x() + kRecWinScrollW / 2;
                 recordings_proc(nullptr, WM_LBUTTONDOWN, 0,
                                 flow_xy(sx, kRecWinScrollTop + 4));
                 UX_EXPECT(rep, g_recwin.scroll_dragging, "press starts scrollbar drag");
                 recordings_proc(nullptr, WM_MOUSEMOVE, 0,
                                 flow_xy(sx, kRecWinScrollTop + kRecWinScrollH));
                 recordings_proc(nullptr, WM_LBUTTONUP, 0,
                                 flow_xy(sx, kRecWinScrollTop + kRecWinScrollH));
                 UX_EXPECT(rep, !g_recwin.scroll_dragging, "release ends drag");
                 UX_EXPECT(rep, g_recwin.scroll == 4, "scroll clamps at last page (12-8)");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"wheel scroll up returns to top",
             [&] {
                 g_recwin.status.clear();
                 for (int i = 0; i < 10; ++i)
                     recordings_proc(nullptr, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA),
                                     flow_xy(0, 0));
                 UX_EXPECT(rep, g_recwin.scroll == 0, "wheel up clamps at top");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"double-click plays the row and Play/Stop reflects playback",
             [&] {
                 const int row = 2;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_dblclick(150, ry + 23);
                 UX_EXPECT(rep, g_rec_playing &&
                                   g_rec_playing_path == g_recwin.items[row].path,
                           "double-click starts playback");
                 UX_EXPECT(rep, g_recwin.status == "Playing: rec-03.mp3",
                           "double-click play status");
                 UX_EXPECT(rep, g_recwin.selected == row, "double-click selects the row");
                 flow_recordings_click(432 + 38, ry + 23);
                 UX_EXPECT(rep, !g_rec_playing && g_recwin.status == "Playback stopped: rec-03.mp3",
                           "Play/Stop button stops the double-click playback");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"F2 renames inline and asks before replacing an existing name",
             [&] {
                 const int row = 2;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_dblclick(150, ry + 23);
                 flow_recordings_key(VK_F2);
                 UX_EXPECT(rep, g_recwin.renaming && g_recwin.rename_row == row,
                           "F2 starts inline rename");
                 UX_EXPECT(rep, g_recwin.rename_input == L"rec-03",
                           "rename preloads the base name without extension");
                 flow_recordings_type_rename(L"take");
                 UX_EXPECT(rep, !g_recwin.renaming && !g_rec_playing,
                           "Enter commits rename and stops playback of the old path");
                 UX_EXPECT(rep, g_recwin.items[row].name == "take.mp3" &&
                                   g_recwin.items[row].path == L"C:\\fake\\take.mp3",
                           "rename keeps the original extension");
                 const int row2 = 3;
                 const int ry2 = kRecWinListY + row2 * kRecWinRowPitch;
                 flow_recordings_click(150, ry2 + 23);
                 flow_recordings_key(VK_F2);
                 flow_recordings_type_rename(L"take");
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_RENAME_EXISTS &&
                                   g_recwin.inline_row == row2,
                           "existing name opens inline replace confirmation");
                 UX_EXPECT(rep, g_recwin.items[row2].name == "rec-04.mp3",
                           "row is unchanged until Replace is confirmed");
                 flow_recordings_click(368 + 28, ry2 + 23);
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_NONE &&
                                   g_recwin.items[row2].name == "rec-04.mp3",
                           "Cancel keeps the original name");
                 flow_recordings_key(VK_F2);
                 flow_recordings_type_rename(L"take");
                 flow_recordings_click(432 + 38, ry2 + 23);
                 int take_count = 0;
                 for (const auto& e : g_recwin.items)
                     if (e.name == "take.mp3")
                         ++take_count;
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_NONE &&
                                   take_count == 1 && g_recwin.items.size() == 11 &&
                                   g_recwin.items[row].path == L"C:\\fake\\take.mp3",
                           "Replace overwrites the conflicting recording without closing");
             },
             paint, w, h, g_theme.bg, probes_recordings());

    rep.step(L"Delete asks inline confirmation and refreshes the list in place",
             [&] {
                 const int row = 1;
                 const int ry = kRecWinListY + row * kRecWinRowPitch;
                 flow_recordings_click(150, ry + 23);
                 flow_recordings_key(VK_DELETE);
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_DELETE &&
                                   g_recwin.inline_row == row,
                           "Delete key opens inline confirmation");
                 flow_recordings_click(368 + 28, ry + 23);
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_NONE &&
                                   g_recwin.items.size() == 11,
                           "Cancel keeps the recording");
                 flow_recordings_key(VK_DELETE);
                 flow_recordings_click(432 + 38, ry + 23);
                 UX_EXPECT(rep, g_recwin.inline_action == REC_INLINE_NONE &&
                                   g_recwin.items.size() == 10,
                           "confirm removes the recording from the list");
                 UX_EXPECT(rep, g_recwin.status == "Deleted: rec-02.mp3",
                           "delete status stays in place");
                 UX_EXPECT(rep, g_recwin.selected == -1,
                           "list selection resets after delete");
             },
             paint, w, h, g_theme.bg, probes_recordings());
    flow_done(rep, sum);
}

static void flow_recorder_setup(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"recorder_setup", L"light-96", out);
    const int w = px(560.0f), h = px(436.0f);
    auto paint = [&](HDC dc) { paint_setup_window(dc); };
    // Wire fake host callbacks that mutate local fake state (no files/COM).
    g_render_setup_host.set_source = [](int s) { g_fake_rec_source = s; };
    g_render_setup_host.toggle_auto_level = []() { g_fake_auto_level = !g_fake_auto_level; };
    g_render_setup_host.toggle_stereo_eq = []() { g_fake_stereo_eq = !g_fake_stereo_eq; };
    g_render_setup_host.toggle_output_mp4 = []() { g_fake_output_mp4 = !g_fake_output_mp4; };
    g_render_setup_host.set_app = [](const std::string& exe, const std::string& name) {
        recorder_set_app_target(exe, name);
    };
    g_fake_rec_source = RECORDER_SOURCE_STEREO;
    g_fake_auto_level = false;
    g_fake_stereo_eq = false;
    g_fake_output_mp4 = false;
    g_fake_setup_status.clear();
    g_setup = SetupWindowState{};
    g_setup.embedded = false;
    recorder_set_app_target("", "");

    int seg_l = 0, seg_t = 0, seg_r = 0, seg_b = 0;
    source_seg_rect(&seg_l, &seg_t, &seg_r, &seg_b);
    const int inner_l = seg_l + 2, inner_r = seg_r - 2, total_w = inner_r - inner_l;
    auto seg_center_x = [&](int i) {
        int before = 0;
        for (int j = 0; j < i; ++j)
            before += kSourceWeights[j];
        int after = before + kSourceWeights[i];
        return inner_l + total_w * (before + after) / 200;
    };
    const int seg_y = (seg_t + seg_b) / 2;

    rep.step(L"source segmented switch selects Microphone",
             [&] {
                 UX_EXPECT(rep, item_at(seg_center_x(1), seg_y) == kSource1,
                           "hit-test segment 1");
                 flow_setup_click(seg_center_x(1), seg_y);
                 UX_EXPECT(rep, g_fake_rec_source == RECORDER_SOURCE_MIC,
                           "source becomes Microphone");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"source segmented switch selects Stereo mix + Microphone",
             [&] {
                 UX_EXPECT(rep, item_at(seg_center_x(2), seg_y) == kSource2,
                           "hit-test segment 2");
                 flow_setup_click(seg_center_x(2), seg_y);
                 UX_EXPECT(rep, g_fake_rec_source == RECORDER_SOURCE_BOTH,
                           "source becomes both");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"Auto-level and Apply EQ switches toggle",
             [&] {
                 flow_setup_click(300, row_y(1) + 25);
                 UX_EXPECT(rep, g_fake_auto_level, "auto-level on");
                 flow_setup_click(300, row_y(2) + 25);
                 UX_EXPECT(rep, g_fake_stereo_eq, "apply EQ on");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"Output format MP4 segment selected",
             [&] {
                 const int out_l_x = out_l() + 2;
                 const int out_r_x = win_w() - 40 - 2;
                 const int mid = (out_l_x + out_r_x) / 2;
                 const int y = row_y(3) + 25;
                 UX_EXPECT(rep, item_at(mid + 20, y) == kMp4, "hit-test MP4 segment");
                 flow_setup_click(mid + 20, y);
                 UX_EXPECT(rep, g_fake_output_mp4, "output becomes MP4");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"disabled while recording (fake state, no audio)",
             [&] {
                 recorder_test_set_fake_state(true, false, 12.5);
                 setup_proc(nullptr, WM_TIMER, 1, 0);
                 UX_EXPECT(rep, g_setup.recording, "setup mirrors recording state");
                 UX_EXPECT(rep, item_at(seg_center_x(0), seg_y) == kNone &&
                                    item_at(300, row_y(1) + 25) == kNone &&
                                    item_at(win_w() - 100, row_y(3) + 25) == kNone,
                           "all setting rows disabled while recording");
                 flow_setup_click(seg_center_x(0), seg_y);
                 UX_EXPECT(rep, g_fake_rec_source == RECORDER_SOURCE_BOTH,
                           "disabled source click ignored");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"app selector model and app target (DEV list empty, no popup)",
             [&] {
                 recorder_test_set_fake_state(false, false, 0.0);
                 setup_proc(nullptr, WM_TIMER, 1, 0);
                 UX_EXPECT(rep, !g_setup.recording, "recording flag cleared");
                 UX_EXPECT(rep, item_at(60, row_y(0) + 25) == kApp, "app row hit-test");
                 std::vector<RecorderAppInfo> apps;
                 UX_EXPECT(rep, !recorder_list_apps(&apps) && apps.empty(),
                           "DEV app-audio listing blocked");
                 select_recorder_app(nullptr, "C:\\fake\\Spotify.exe", "Spotify");
                 UX_EXPECT(rep, recorder_app_name() == "Spotify", "fake app target applied");
                 g_fake_setup_status = g_status;
                 UX_EXPECT(rep, std::string(g_status) == "Recording source: Application: Spotify",
                           "app selection status");
             },
             paint, w, h, g_theme.bg, probes_setup());

    rep.step(L"app target cleared",
             [&] {
                 select_recorder_app(nullptr, "", "");
                 UX_EXPECT(rep, recorder_app_name().empty() && recorder_app_exe().empty(),
                           "app target cleared");
                 g_fake_setup_status = g_status;
             },
             paint, w, h, g_theme.bg, probes_setup());
    flow_done(rep, sum);
}

static void flow_tray_controls(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"tray_controls", L"light-96", out);
    QuickPanelState f;
    flow_tray_layout(f);
    const int pw = px((float)f.width), ph = px((float)f.height);
    auto paint = [&](HDC dc) { quick_panel_paint(&f, dc, pw, ph); };

    rep.step(L"EQ on/off button toggles bypass",
             [&] {
                 UX_EXPECT(rep, quick_panel_hit(&f, POINT{ flow_cx(f.rc_eq), flow_cy(f.rc_eq) }) ==
                                    QUICK_HIT_EQ,
                           "EQ hit rect");
                 flow_tray_click(f, flow_cx(f.rc_eq), flow_cy(f.rc_eq));
                 UX_EXPECT(rep, !g_cfg.enabled, "tray EQ toggle bypasses");
                 UX_EXPECT(rep, std::string(g_status) == "EQ bypassed", "status feedback");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"preset next cycles to the next profile",
             [&] {
                 UX_EXPECT(rep, g_profile == "Gaming", "starts at Gaming");
                 UX_EXPECT(rep, quick_panel_hit(&f,
                                                POINT{ flow_cx(f.rc_preset_next),
                                                       flow_cy(f.rc_preset_next) }) ==
                                    QUICK_HIT_PRESET_NEXT,
                           "preset next hit rect");
                 flow_tray_click(f, flow_cx(f.rc_preset_next), flow_cy(f.rc_preset_next));
                 UX_EXPECT(rep, g_profile == "Movies", "next profile Movies");
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db + 3.0) < 1e-6,
                           "Movies config applied");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"preset prev cycles back",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_preset_prev), flow_cy(f.rc_preset_prev));
                 UX_EXPECT(rep, g_profile == "Gaming", "prev returns to Gaming");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"tone slider drag clamps and commits",
             [&] {
                 const int y = flow_cy(f.rc_preamp);
                 const int x_mid = f.rc_preamp.left + (f.rc_preamp.right - f.rc_preamp.left) * 3 / 4;
                 quick_panel_dispatch(&f, nullptr, WM_LBUTTONDOWN, 0, flow_xy(x_mid, y));
                 UX_EXPECT(rep, f.dragging == QUICK_HIT_PREAMP, "slider drag starts");
                 const double expected =
                     tray_slider_value((double)x_mid, f.rc_preamp.left,
                                       f.rc_preamp.right - f.rc_preamp.left, kPreampMin,
                                       kPreampMax, kPreampStep);
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - expected) < 1e-6,
                           "press applies snapped preamp");
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEMOVE, 0,
                                      flow_xy(f.rc_preamp.left - 40, y));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMin) < 1e-6,
                           "drag clamps to kPreampMin");
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEMOVE, 0,
                                      flow_xy(f.rc_preamp.right + 40, y));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMax) < 1e-6,
                           "drag clamps to kPreampMax");
                 quick_panel_dispatch(&f, nullptr, WM_LBUTTONUP, 0,
                                      flow_xy(f.rc_preamp.right + 40, y));
                 UX_EXPECT(rep, f.dragging == -1, "slider drag ends");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"tone sliders wheel steps and clamps",
             [&] {
                 g_cfg.preamp_db = 0.0;
                 g_cfg.lowshelf_gain_db = 0.0;
                 g_cfg.lowshelf_fc = 70.0;
                 g_manual_preamp_db = 0.0;
                 g_wheel_accum = 0;
                 const int x = flow_cx(f.rc_preamp);
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA),
                                      flow_xy(x, flow_cy(f.rc_preamp)));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampStep) < 1e-6,
                           "wheel up raises preamp");
                 for (int i = 0; i < 400; ++i)
                     quick_panel_dispatch(&f, nullptr, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA),
                                          flow_xy(x, flow_cy(f.rc_preamp)));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMax) < 1e-6,
                           "wheel clamps preamp at max");
                 for (int i = 0; i < 400; ++i)
                     quick_panel_dispatch(&f, nullptr, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA),
                                          flow_xy(x, flow_cy(f.rc_preamp)));
                 UX_EXPECT(rep, std::fabs(g_cfg.preamp_db - kPreampMin) < 1e-6,
                           "wheel clamps preamp at min");
                 g_wheel_accum = 0;
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEWHEEL, flow_wheel(WHEEL_DELTA),
                                      flow_xy(flow_cx(f.rc_bass_gain), flow_cy(f.rc_bass_gain)));
                 UX_EXPECT(rep, std::fabs(g_cfg.lowshelf_gain_db - kBassGainStep) < 1e-6,
                           "wheel changes bass gain");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"auto clip switch toggles",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_clip), flow_cy(f.rc_clip));
                 UX_EXPECT(rep, !g_clip_guard, "auto clip off");
                 UX_EXPECT(rep, std::string(g_status) == "Auto clip disabled", "status");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"refresh rescans profiles",
             [&] {
                 LightEqConfig extra = default_lighteq_config();
                 test_profile_store_set("Extra", extra);
                 const size_t before = g_profiles.size();
                 flow_tray_click(f, flow_cx(f.rc_rows[0]), flow_cy(f.rc_rows[0]));
                 UX_EXPECT(rep, g_profiles.size() == before + 1, "refresh adds new profile");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"Open LightAPO row closes panel with open choice",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_rows[1]), flow_cy(f.rc_rows[1]));
                 UX_EXPECT(rep, f.chosen == QUICK_ROW_OPEN && f.done,
                           "open row sets chosen and done");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));
    flow_done(rep, sum);
}

static void flow_tray_record(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"tray_record", L"light-96", out);
    QuickPanelState f;
    flow_tray_layout(f);
    const int pw = px((float)f.width), ph = px((float)f.height);
    auto paint = [&](HDC dc) { quick_panel_paint(&f, dc, pw, ph); };

    rep.step(L"Record is blocked in DEV from tray (alert, no start)",
             [&] {
                 UX_EXPECT(rep, quick_panel_hit(&f, POINT{ flow_cx(f.rc_pause),
                                                           flow_cy(f.rc_pause) }) !=
                                    QUICK_HIT_PAUSE,
                           "Pause not hit while idle");
                 flow_queue_prompt(PromptKind::Enter);
                 const int before = g_flow_prompt_count;
                 flow_tray_click(f, flow_cx(f.rc_record), flow_cy(f.rc_record));
                 UX_EXPECT(rep, !recorder_is_recording(), "recorder blocked in DEV");
                 UX_EXPECT(rep, g_flow_prompt_count == before + 1 &&
                                    g_seen_label == "Could not start recording.",
                           "alert shown");
                 UX_EXPECT(rep, std::string(g_status) == "Could not start recording", "status");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"recording fake state shows REC and enables Pause",
             [&] {
                 recorder_test_set_fake_state(true, false, 12.5);
                 UX_EXPECT(rep, quick_panel_hit(&f, POINT{ flow_cx(f.rc_pause),
                                                           flow_cy(f.rc_pause) }) ==
                                    QUICK_HIT_PAUSE,
                           "Pause hit while recording");
                 UX_EXPECT(rep, recorder_is_recording() && !recorder_is_paused(),
                           "fake recording active");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"Pause click pauses recording",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_pause), flow_cy(f.rc_pause));
                 UX_EXPECT(rep, recorder_is_paused(), "paused");
                 UX_EXPECT(rep, std::string(g_status) == "Recording paused", "status");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"Pause click resumes recording",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_pause), flow_cy(f.rc_pause));
                 UX_EXPECT(rep, !recorder_is_paused() && recorder_is_recording(), "resumed");
                 UX_EXPECT(rep, std::string(g_status) == "Recording resumed", "status");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"Record/Stop ends fake recording (no file/audio)",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_record), flow_cy(f.rc_record));
                 UX_EXPECT(rep, !recorder_is_recording(), "fake recording stopped");
                 UX_EXPECT(rep, std::string(g_status) == "Recording saved to Music\\LightAPO Recordings",
                           "stop status");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));
    flow_done(rep, sum);
}

static void flow_tray_discard(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"tray_discard", L"light-96", out);
    QuickPanelState f;
    flow_tray_layout(f);
    const int pw = px((float)f.width), ph = px((float)f.height);
    auto paint = [&](HDC dc) { quick_panel_paint(&f, dc, pw, ph); };
    g_unsaved = true;

    rep.step(L"Discard click shows inline Are you sure? confirm",
             [&] {
                 UX_EXPECT(rep, quick_panel_hit(&f, POINT{ flow_cx(f.rc_discard),
                                                           flow_cy(f.rc_discard) }) ==
                                    QUICK_HIT_DISCARD,
                           "Discard hit when unsaved");
                 flow_tray_click(f, flow_cx(f.rc_discard), flow_cy(f.rc_discard));
                 UX_EXPECT(rep, f.confirm_discard && g_unsaved,
                           "confirm shown, edits kept");
                 UX_EXPECT(rep, quick_panel_hit(&f, POINT{ flow_cx(f.rc_confirm_yes),
                                                           flow_cy(f.rc_confirm_yes) }) ==
                                    QUICK_HIT_CONFIRM_YES,
                           "Yes hit inside confirm");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, true));

    rep.step(L"confirm No cancels discard",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_confirm_no), flow_cy(f.rc_confirm_no));
                 UX_EXPECT(rep, !f.confirm_discard && g_unsaved,
                           "No closes confirm and keeps edits");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"confirm Esc cancels discard without closing panel",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_discard), flow_cy(f.rc_discard));
                 UX_EXPECT(rep, f.confirm_discard, "confirm reopened");
                 quick_panel_dispatch(&f, nullptr, WM_KEYDOWN, VK_ESCAPE, 0);
                 UX_EXPECT(rep, !f.confirm_discard && !f.done && g_unsaved,
                           "Esc cancels confirm only");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"confirm Yes discards changes and reloads profile",
             [&] {
                 flow_tray_click(f, flow_cx(f.rc_discard), flow_cy(f.rc_discard));
                 UX_EXPECT(rep, f.confirm_discard, "confirm reopened");
                 flow_tray_click(f, flow_cx(f.rc_confirm_yes), flow_cy(f.rc_confirm_yes));
                 UX_EXPECT(rep, !g_unsaved && !f.confirm_discard,
                           "Yes discards edits and closes confirm");
                 UX_EXPECT(rep, std::string(g_status) == "Profile: Gaming",
                           "profile reloaded");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));
    flow_done(rep, sum);
}

static void flow_tray_scroll(const std::wstring& out, FlowSummary& sum)
{
    flow_reset_all();
    ux::Report rep(L"tray_scroll", L"light-96", out);
    QuickPanelState f;
    flow_tray_layout(f);
    f.height = 300;
    f.scroll_max = f.content_h - f.height;
    f.scroll_y = 0;
    const int pw = px((float)f.width), ph = px((float)f.height);
    auto paint = [&](HDC dc) { quick_panel_paint(&f, dc, pw, ph); };

    rep.step(L"wheel scrolls panel content down",
             [&] {
                 UX_EXPECT(rep, f.scroll_max > 0, "panel content overflows");
                 g_wheel_accum = 0;
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEWHEEL, flow_wheel(-WHEEL_DELTA),
                                      flow_xy(100, 100));
                 UX_EXPECT(rep, f.scroll_y == 48, "wheel down scrolls 48 px");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"End key scrolls to bottom",
             [&] {
                 quick_panel_dispatch(&f, nullptr, WM_KEYDOWN, VK_END, 0);
                 UX_EXPECT(rep, f.scroll_y == f.scroll_max, "End jumps to scroll_max");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"Home/PageDown keys scroll and clamp",
             [&] {
                 quick_panel_dispatch(&f, nullptr, WM_KEYDOWN, VK_HOME, 0);
                 UX_EXPECT(rep, f.scroll_y == 0, "Home returns to top");
                 quick_panel_dispatch(&f, nullptr, WM_KEYDOWN, VK_NEXT, 0);
                 const int want = f.scroll_max < 200 ? f.scroll_max : 200;
                 UX_EXPECT(rep, f.scroll_y == want, "PageDown advances 200 px clamped");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));

    rep.step(L"scrollbar drag scrolls to bottom",
             [&] {
                 f.scroll_y = 0;
                 const RECT th = quick_scroll_thumb(&f);
                 quick_panel_dispatch(&f, nullptr, WM_LBUTTONDOWN, 0,
                                      flow_xy(f.width - 4, th.top + 4));
                 UX_EXPECT(rep, f.dragging == QUICK_HIT_SCROLLBAR, "scrollbar drag starts");
                 quick_panel_dispatch(&f, nullptr, WM_MOUSEMOVE, 0,
                                      flow_xy(f.width - 4, f.height - 2));
                 quick_panel_dispatch(&f, nullptr, WM_LBUTTONUP, 0,
                                      flow_xy(f.width - 4, f.height - 2));
                 UX_EXPECT(rep, f.dragging == -1 && f.scroll_y == f.scroll_max,
                           "drag clamps to scroll_max");
             },
             paint, pw, ph, g_theme.bg, probes_tray(f, false));
    flow_done(rep, sum);
}

static int run_all_flows(const std::wstring& out_dir, const wchar_t* only_flow)
{
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);
    if (!init_fake_state(0, 96)) {
        std::printf("FLOW_FAIL init fake state\n");
        return 1;
    }
    FlowSummary sum;
    auto want = [&](const wchar_t* name) {
        return !only_flow || wcscmp(only_flow, name) == 0;
    };
    if (want(L"prompts")) flow_prompts(out_dir, sum);
    if (want(L"main_bypass_clip")) flow_main_bypass_clip(out_dir, sum);
    if (want(L"main_nav")) flow_main_nav(out_dir, sum);
    if (want(L"settings_readiness")) flow_settings_readiness(out_dir, sum);
    if (want(L"main_sliders")) flow_main_sliders(out_dir, sum);
    if (want(L"main_profile_save")) flow_main_profile_save(out_dir, sum);
    if (want(L"main_mixer_open")) flow_main_mixer_open(out_dir, sum);
    if (want(L"main_recorder")) flow_main_recorder(out_dir, sum);
    if (want(L"presets")) flow_presets(out_dir, sum);
    if (want(L"recordings")) flow_recordings(out_dir, sum);
    if (want(L"recorder_setup")) flow_recorder_setup(out_dir, sum);
    if (want(L"tray_controls")) flow_tray_controls(out_dir, sum);
    if (want(L"tray_record")) flow_tray_record(out_dir, sum);
    if (want(L"tray_discard")) flow_tray_discard(out_dir, sum);
    if (want(L"tray_scroll")) flow_tray_scroll(out_dir, sum);
    if (want(L"mixer")) {
        // Mixer flows live in render_mixer.cpp (own TU), fake tracks only.
        lighteq_set_dev_mode(false);
        int mflows = 0, msteps = 0, mpngs = 0;
        sum.failures += run_mixer_flows(out_dir, g_theme, only_flow, &mflows, &msteps, &mpngs);
        lighteq_set_dev_mode(true);
        sum.flows += mflows;
        sum.steps += msteps;
        sum.pngs += mpngs;
    }
    g_meter = nullptr;
    g_main_hwnd = nullptr;
    g_test_flow_mode = false;
    g_test_prompt_driver = nullptr;
    lighteq_set_dev_mode(false);
    std::printf("FLOW_DONE flows=%d steps=%d pngs=%d failures=%d\n", sum.flows, sum.steps,
                sum.pngs, sum.failures);
    return sum.failures == 0 ? 0 : 1;
}
