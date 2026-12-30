# LightAPO - QA Coverage Inventory

Code-derived inventory (Task 4, 2026-12-27) of every screen / panel /
dialog / tray surface / menu / control with its harness coverage.
Sources: `src\gui\eq_gui.cpp`, `presets_window.cpp`, `recordings_window.cpp`,
`recorder_setup_window.cpp`, `mixer_window.cpp`, `tray.cpp`, `setup.cpp`,
`src\tests\render_windows.cpp`, `render_mixer.cpp`, `render_setup.cpp`,
`render_flows.inc`, `render_ux.h`.

Harness legend (windowless, tests only, fake state, gitignored output):

- `render:<screen>/<case>` - `build\test_render.exe --render build\qa\renders`
  (50 cases x 4 variants light/dark x 96/144 = 200 PNG, 0 failures;
  per-PNG text guard in `render_text_guard.h`).
- `flow:<flow>#NN` - `build\test_render.exe --flows build\qa\flows`
  (18 flows / 107 steps / 107 PNG at light-96, 0 failures; real
  hit-tests, window-proc handlers, prompt state machine).
- `engine` / `com` - `test_engine.exe` / `test_com.exe` exit 0
  (DSP/config/identity/dev walls; COM exports + offline pipeline).
- `installer*` - `render:installer/*` pixels only; real install/UAC
  forbidden in this phase (`src\tests\test_installer.ps1` is the separate
  sandboxed gate, not run here).

Status: **tested** | **fails** (known defect) | **NC** (not coverable
windowless, reason) | **pending** (harness item feasible, not written).

## 1. Main window (`eq_gui.cpp`: paint_all / hit_test_and_begin_drag)

| Control | Code | Status |
|---|---|---|
| Header profile selector button + popup menu (presets list, Save as, Rename, Delete, history) | `draw_profile_button`, `handle_profile_cmd`, native menu 9001+ | tested `flow:main_profile_save#01` (opens Presets hook); popup menu items = **NC** (native `TrackPopupMenu`); Save-as/Rename/Delete via `engine` logic + `flow:presets` delete/rename steps |
| Save icon (unsaved state) + name/overwrite prompt | `draw_save_button`, `action_save_prompt`, `action_save_named` | tested `flow:main_profile_save#02..07` (unsaved state, same-name save, save-as, overwrite confirm + cancel, Ignore reload) |
| Ignore/Discard icon | `draw_ignore_button`, `action_reload` | tested `flow:main_profile_save#07` |
| Settings button | `draw_settings_button` | tested `flow:main_nav#01`, render `main/*` |
| Bypass power button (EQ on/off) | `draw_bypass_button`, `g_cfg.enabled` | tested `flow:main_bypass_clip#01..02`, render `main/bypassed` |
| CLIP indicator / auto-clip toggle + red clip tick + clamp at preamp min | `g_clip_guard`, `draw_top_slider` | tested `flow:main_bypass_clip#03..05` |
| Preamp / Bass gain / Bass frequency top sliders (drag, wheel, clamp) | `hit_test_and_begin_drag`, `draw_top_slider` | tested `flow:main_sliders#01..03`, render `main/extreme` |
| 31-band EQ faders (drag/wheel/clamp) + band cards/meter | `draw_band_card`, `draw_meter` | tested `flow:main_sliders#04`; long-profile/extreme labels `render:main/long-profile`, `main/extreme` |
| Mixer button | `draw_mixer_button` | tested `flow:main_mixer_open#01` (request hook; DEV lists no sessions) |
| Record · timer · Pause · Stop + REC/PAUSED label | `paint_recorder_module` | tested `flow:main_recorder#01..05` (Record blocked in DEV alert, fake Pause/Resume/Stop) |
| Recordings button | header action | tested `flow:main_recorder#06` |
| Setup (recorder setup) button | header action | tested `flow:main_recorder#06` |
| Mic / stereo level sliders (drag, clamp, disable auto-level) | `paint_recorder_module` | tested `flow:main_recorder#07` |
| Right-click on main background = no-op | `hit_test` | flows static (no menu); covered indirectly `flow:edge#02` |
| Escape from sub-pages → main | `WM_KEYDOWN VK_ESCAPE` | tested `flow:main_nav#06` |
| Unsaved-state prompt on close/switch | `action_*`, `prompt_confirm` | tested `flow:main_profile_save#05..06`; real close confirmation = **NC** (modal HWND) |

## 2. Settings page (`paint_settings`)

| Control | Code | Status |
|---|---|---|
| Back button / Esc | `paint_page_header`, VK_ESCAPE | tested `flow:main_nav#06` |
| Switches: Desktop shortcut (`SETTINGS_ID_DESKTOP_SHORTCUT`), Start Menu shortcut (`SETTINGS_ID_STARTMENU_SHORTCUT`), Start with Windows (`SETTINGS_ID_STARTUP`), Close to tray, Topmost, Start minimized, Remember position, Realtek popup, MPO, Update auto, Embedded windows | `WM_COMMAND 6001..6011` | pixels `render:settings/normal|needs-repair|checking|downloading|error|long-text`; fake Desktop/Start Menu shortcut toggle create/remove `flow:settings_readiness#01`; other click/toggle handlers = **pending** (startup/MPO are DEV-walled, NC for real effect; MPO uses setup-created elevated tasks with UAC fallback) |
| System readiness card: install/APO/audio service/render output summary + `Repair` | `collect_readiness_state`, `readiness_summary_line`, `readiness_detail_line`, `repair_installation` | pure state formatting `engine`; pixels `render:settings/normal|needs-repair`; fake click/DEV wall `flow:settings_readiness#01..02`; real repair/UAC = **NC** |
| Updates & diagnostics card: `Check now` / `Download & Install`, progress, `Copy report` | `paint_settings`, `start_update_check`, `start_update_install`, `update_install_thread`, `handle_update_install_result` | state pixels `render:settings/checking|downloading|error|long-text`; fake click/progress/error `flow:settings_readiness#03`; release/asset URL + SHA-256 sidecar parsers `engine`; real network/download/install = **NC** in harness |
| About & credits card: product + version, "Created by Daniel Khadour", MIT license, `LightAPO on GitHub` button (`open_about_link`, ShellExecute; DEV blocked) | `paint_settings`, `kAboutCardY`, `open_about_link` | pixels + text probes `render:settings/*` (`about credits`, `created by`, `github link`); DEV block + fake open `flow:settings_readiness#01..02`; real browser launch = **NC** |

## 3. Microphone page (`paint_microphone`)

| Control | Code | Status |
|---|---|---|
| Back button / Esc | `paint_page_header` | tested `flow:main_nav#02..03` |
| Device list, mute toggle, boost/volume controls, state hints | `paint_microphone`, COM via `rtk_audio` | pixels `render:microphone/empty|normal|muted|unavailable`; device/COM interaction = **NC** (Realtek/Core Audio COM endpoints; DEV walls block writes); fake-state clicks = **pending** |

## 4. Connectors page (`paint_connectors`)

| Control | Code | Status |
|---|---|---|
| Back button / Esc | `paint_page_header` | tested `flow:main_nav#04..05` |
| Jack role buttons (`JACK_ROLE_ID_BASE`), retasking, format list (`FORMAT_ID_BASE`), extreme text | `paint_connectors` | pixels `render:connectors/empty|normal|extreme` (text guard); real COM retask = **NC**; fake-state hit = **pending** |

## 5. Presets / Snapshots window (`presets_window.cpp`)

| Control | Code | Status |
|---|---|---|
| Header nav button (`Snapshots` / `Back`) | `preset_header_action_hit` | tested `flow:presets#04`, `#06` |
| Embedded `Close` button | `preset_header_close_hit` | pixels `render:presets/embedded`; click = **pending** (embedded host close) |
| User preset rows (click applies) | row hit-test, `apply_preset` | tested `flow:presets#02` |
| Default preset rows (click applies) | same | tested `flow:presets#03` |
| Row `Delete` (confirm cancel / remove / Default disabled) | `action_delete_named` | tested `flow:presets#07..09`; deleting the active preset reload fallback = **pending** (code at `eq_gui.cpp:1583-1605`) |
| Rename flow (prompt; Default protected; long name fits) | `action_rename_named` | tested `flow:presets` 'rename flow: prompt renames active user preset' + 'Default preset rename is protected'; pixels `render:prompt/rename-long`; rename to existing/Default conflict + unchanged-name cancel = **pending** |
| Star / current accent bar / long names / empty user column | paint | pixels `render:presets/normal|empty-user|long-names|snapshots|status` |
| Snapshots inline view rows (apply history config as unsaved), Back, Esc | `presets_window.cpp` | tested `flow:presets#04..06`; pixels `render:presets/snapshots` |
| List scroll: wheel clamp, scrollbar thumb drag | `preset_scrollbar_hit` | tested `flow:presets#12..13` |
| Status feedback line | `set_status` | tested `flow:presets#08`, `#10`; pixels `render:presets/status` |
| Prompt text empty/invalid name rejected + status | `valid_preset_name`, `action_save_named` | **pending** (static: rejects empty/invalid at `eq_gui.cpp:1403`, `1456`, `1505`; no flow step) |

## 6. Recordings window (`recordings_window.cpp`, `recordings_window_logic.h`)

| Control | Code | Status |
|---|---|---|
| Header `Close` (top-level) + embedded Close | `recwin_close_hit` | pixels `render:recordings/embedded`; close click = **pending** (DestroyWindow path) |
| Per-row `Copy` button (fake clipboard + status) | `recwin_copy_hit`, `copy_file_to_clipboard` | tested `flow:recordings#01` (fake clipboard); real CF_HDROP = **NC** |
| Per-row `Play` / `Stop` toggle | `recwin_play_hit`, `start/stop_recording_playback` | tested `flow:recordings#02..03` (fake playback); real Media Foundation = **NC** |
| Row double-click plays and `Play/Stop` reflects state | `WM_LBUTTONDBLCLK`, `recwin_toggle_playback` | tested `flow:recordings#06` (fake playback); real Media Foundation = **NC** |
| Row click = Copy | row hit | **pending** |
| Scrollbar drag + wheel | `recwin_scrollbar_hit` | tested `flow:recordings#04..05` |
| Empty state (`No recordings yet.`), overflow list, long names | paint | pixels `render:recordings/empty|normal|overflow|embedded`; play missing file error = **pending** |
| F2 inline rename + existing-name replace confirmation | `recwin_start_rename`, `recwin_commit_rename`, `recwin_apply_rename`, `recwin_confirm_hit` | tested `flow:recordings#07` (fake FS seam); pure helpers in `engine` |
| Delete key inline confirmation + in-place list refresh (no close) | `recwin_apply_delete`, `WM_KEYDOWN VK_DELETE` | tested `flow:recordings#08` (fake FS seam); Esc/cancel covered by flow |

## 7. Recorder setup window (`recorder_setup_window.cpp`)

| Control | Code | Status |
|---|---|---|
| Source triple segmented switch (Microphone / Stereo mix / Stereo mix + Microphone) | `REC_SOURCE_ID_BASE`, segmented paint | tested `flow:recorder_setup#01..02` |
| Auto-level switch, Apply EQ switch | switches | tested `flow:recorder_setup#03` |
| Output format MP3 / MP4 segmented | paint + hit | tested `flow:recorder_setup#04` |
| Disabled controls while recording | paint + hit | tested `flow:recorder_setup#05` |
| Application-audio selector (combined list) + native popup menu | anchored HMENU `kAppsBase`, `kAppNone` | tested model/target `flow:recorder_setup#06..07` (empty app list in DEV); native menu = **NC**; long app name pixels `render:setup/app-long` |
| Esc / close | VK_ESCAPE | **pending** flow step; header close/embedded close static |

## 8. Mixer window (`mixer_window.cpp`, `mixer_logic.h`)

| Control | Code | Status |
|---|---|---|
| App rows (render, fader hit-test) | `hit_test`, `draw_app_row` | tested `flow:mixer_rows#01`; empty state pixels `render:mixer/empty` ("No app is using the default output…" at `mixer_window.cpp:814`) |
| Per-app volume fader drag/wheel/double-click reset | `hit_test` fader | tested `flow:mixer_rows#02..03` |
| Per-app pan drag/wheel/double-click reset | pan hit | tested `flow:mixer_rows#04` |
| Mute toggle | mute hit | tested `flow:mixer_rows#05` |
| Solo toggle (+ Ctrl+click multi-solo, saved/restored muted list) | solo hit, `mixer_sessions` | tested `flow:mixer_rows#06..07`; real session/volume/mute/solo = **NC** (DEV walls block; pure `mixer_logic` in `engine`); restore on crash not live-verified |
| List scroll wheel/scrollbar drag | `scroll_to` | tested `flow:mixer_scroll_controls#01` |
| Header profile / Save / Ignore / Close | header controls | tested `flow:mixer_scroll_controls#02` (callbacks); Close **pending**; pixels `render:mixer/normal|scrolled|long-names` |
| Limiter switch on/off (hit areas disabled when off) | `hit_test` limiter | tested `flow:mixer_limiter#06` |
| Limiter ceiling drag/wheel/clamp | `hit_test` ceiling | tested `flow:mixer_limiter#01` |
| Limiter lookahead buttons (0/5/10 ms) | buttons | tested `flow:mixer_limiter#02` |
| Limiter Auto release toggle ↔ manual | button | tested `flow:mixer_limiter#03..04` |
| Limiter manual release drag clamp 10..1000 ms | slider | tested `flow:mixer_limiter#05` |
| Master volume slider → Windows volume (fake endpoint) | slider | tested `flow:mixer_limiter#07`; real endpoint = **NC** |

## 9. Tray icon, native tray menu, quick panel (`tray.cpp`, `eq_gui.cpp` quick panel)

| Surface | Code | Status |
|---|---|---|
| Tray icon states (green/grayscale/red-dot recording) + tooltip | `tray.cpp` | **NC** (Shell_NotifyIcon / taskbar) |
| Native tray right-click menu: Show quick panel, Open LightAPO, EQ Enabled, Auto clip, Output limiter (toggle/Ceiling/Release), Presets submenu, Record/Stop, Mixer, Quit | `tray.cpp:150-224` (`TRAY_ID_*`) | **NC** (native `TrackPopupMenu`; labels from `tray_logic.h` pure tests) |
| Quick panel header (icon/name/version/status) | quick panel paint | pixels `render:tray/normal|long-preset|scrolled` |
| EQ On/Bypassed button | `QUICK_HIT_EQ` | tested `flow:tray_controls#01` |
| Preset prev / next | `QUICK_HIT_PRESET_PREV/NEXT` | tested `flow:tray_controls#02..03` |
| Tone sliders Preamp / Bass gain / Bass freq (drag/wheel clamp, unsaved mark) | `QUICK_HIT_PREAMP/BASS_*` | tested `flow:tray_controls#04..05` |
| Auto clip switch | `QUICK_HIT_CLIP` | tested `flow:tray_controls#06` |
| Refresh | hit | tested `flow:tray_controls#07` |
| Open LightAPO row (closes panel with open choice) | hit | tested `flow:tray_controls#08` |
| Record / Stop (blocked in DEV alert; fake REC state; Pause/Resume) | `QUICK_HIT_RECORD/PAUSE` | tested `flow:tray_record#01..05`; real WASAPI/MP3/MP4 = **NC** |
| Discard changes → inline `Are you sure?` Yes/No, Esc cancels confirm only, Yes discards/reloads | `QUICK_HIT_DISCARD/CONFIRM_*` | tested `flow:tray_discard#01..04` |
| Scrolling: wheel, Home/PgDn/End keys, scrollbar drag, short-height clamp | `QUICK_HIT_SCROLLBAR` | tested `flow:tray_scroll#01..04` |
| Placement / animation / real popup capture / double-open guard / outside-click close | `tray.cpp`, quick panel loop | **NC** (real popup HWND, foreground, monitor work area); panel show/hide via hidden HWND covered in `flow:tray_scroll`? no - `--flows` opens quick panel states; real placement NC |

## 10. Prompts (`run_prompt`, `paint_prompt`)

| Control | Code | Status |
|---|---|---|
| Text prompt: OK click, Enter, Escape cancel, Cancel button | `paint_prompt`, `PromptState` | tested `flow:prompts#01..04` |
| Confirm prompt: Enter accepts, Escape cancels | same | tested `flow:prompts#05..06` |
| Alert prompt: Enter / Escape acknowledge (single OK) | same | tested `flow:prompts#07..08` |
| Outside click resolves no button | same | tested `flow:prompts#09` |
| Layout/skin cases (save-as, rename-long, confirm-overwrite, alert-long) at 4 variants | pixels | `render:prompt/*` (text guard + layout) |
| Top-level modal window placement/focus/disabled owners | `CreateWindowEx` modal loop | **NC** (real modal HWND) |

## 11. Diagnostics (`diagnostics.cpp`, `diagnostics_logic.cpp`)

| Item | Code | Status |
|---|---|---|
| System report builder (`%USERPROFILE%` redacted), Copy report clipboard, log rotation | `diagnostics_logic`, `diagnostics` | pure logic in `engine`/unit? `diagnostics_logic.cpp` compiled into render/engine; clipboard + real files = **NC**; Copy report via Settings button = **pending** |

## 12. Installer / uninstaller (`src\setup\setup.cpp`)

| Surface | Code | Status |
|---|---|---|
| Setup pages: Install options (Desktop/Start Menu/Launch/Start with Windows checkboxes, off/preserve), Target folder, SYSTEM CHECK, progress, Done, Error, Uninstall confirm, Uninstall done | `render_setup.cpp` | pixels only `render:installer/options|target|done|uninstall|uninstall-done|error` (6 cases x 4 = 24 PNG); `test_installer.ps1` covers `-Startup`/`-NoStartup` flags and HKCU Run command; buttons/wizard clicks = **pending** (no flow harness for setup.exe) |
| Real elevated install/uninstall, shortcuts, task creation, payload extraction | `setup.cpp`, scripts | **NC** in harness (UAC/install forbidden); `src\tests\test_installer.ps1`/`test_uninstaller.ps1` cover script helpers/parse; `test_setup.ps1` covers real install/uninstall incl. all-users shortcut, InstallLocation and MPO task checks |
| APO DLL + COM registration / endpoint setup | `src\apo`, `scripts\install.ps1` | `com` exit 0 offline pipeline; real COM/endpoints = **NC** |

## 13. App-level surfaces

| Surface | Code | Status |
|---|---|---|
| Config/profile persistence, active profile, history | `config_format`, `preset_utils`, `presets_logic` | `engine` pure tests; real disk writes in flows are in test seams (no live `%ProgramData%` writes) |
| Update check (WinHTTP, 1x/24h) + download/SHA-256/install | `update_check.*`, `eq_gui` | **NC** (network/elevation) + DEV blocked; pure release/asset URL and sidecar parsing in `engine`, fake flow in `flow:settings_readiness#03` |
| LightLink bus (poll 1 s, publish state) | `lightlink.cpp` | **NC** (IPC/other app); DEV blocked |
| Global hotkey (prod) | `eq_gui.cpp` `RegisterHotKey` | **NC** (OS hotkey delivery; DEV wall disables it) |
| Embedded windows host (Presets / Recordings / Mixer / Recorder setup inside main) | `EmbeddedWindows` setting, `paint_all` | pixels `render:presets/embedded`, `recordings/embedded`; host input-blocking/close/repaint = **pending** |
| DEV identity / walls (data `-DEV`, mutex/classes/AUMID, no hotkey/LightLink/update/elevation, recorder blocked, mixer fake, APO DLL prod-only) | `config_format`, `eq_gui` guards, `mixer_sessions`, `audio_recorder`, `tray`, `rtk_audio` | tested `engine` identity (24 checks, DLL literal scan), flows run in DEV (recorder blocked `flow:main_recorder#01`, `tray_record#01`, mixer empty), render paths run fake-state (no title bar); DEV identity/walls asserted in `engine`/flows (recorder blocked, mixer empty) |

## 14. Summary counts (surface rows above)

- rows: 89 (5 pixel-only rows)
- tested: 63
- fails: 0
- NC: 21
- pending: 16
(rows whose Status includes tested / NC / pending; a row can list both a tested part and an NC part)

Honest gaps: native popup/tray menus, modal prompt/setup windows, all
real COM/audio/network/clipboard/endpoint paths, Settings/Microphone/
Connectors click handlers (renders cover their states only), installer
wizard interaction (pixels only), Copy report button, empty/invalid
preset-name and delete-active-preset prompt flows (static code verified
only), and prompt rename-to-existing conflict.
