---
name: lightapo-ui
description: Mandatory LightAPO UI/style rules and the UI-only build, visual verification and delivery workflow. Read before any change to windows, layout, fonts, colors, icons, buttons, lists, popups, prompts or chrome.
---

# LightAPO UI and Style Rules

Canonical for all UI/style rules; wins on any UI conflict. Delivery by change type (UI-only vs logic/runtime) and test cadence: `AGENTS.md`. QA method (elevated, `PrintWindow` capture, HWND-targeted input): workspace `windows_tools\AGENTS.md` elevated-QA contract — not restated here.

## Visual verification (mandatory)

- Capture real windows with `PrintWindow` and inspect every affected window (main, More, Microphone, Connectors, Presets/ inline history, Mixer, Recordings, Recorder setup, tray panel, prompts) for spacing, alignment, fonts, icons, colors and text hierarchy. Wait for repaint after each navigation; never claim visual verification without a capture.
- Synthetic clicks/captures only on an instance launched by you in phase 2 or a sandbox — never on the user's live instance (single-instance mutex forwards there; there is no same-session GUI sandbox).
- Windowless render (phase 1, no live instance): `build\test_render.exe --render build\qa\renders` (tests only, gitignored) paints the real window code with fake state and writes PNGs at light/dark × 96/144 DPI; it fails if an image is blank or text does not rasterize. Lean/optional: use DEV or at most 1-2 changed-surface captures/PNGs when useful; renders are self-check/debug/pre-release tools, never per-iteration/pixel-sweep requirements (full matrix pre-release only); report "not visually verified" without a reviewed capture. Covered screens are listed in `src\tests\render_windows.cpp` (`kCases`); the render does not cover window placement, interactions or real corner clipping.
- Windowless flow harness (phase 1, fake state, no window/registry/files/audio/COM): `build\test_render.exe --flows build\qa\flows [flow]` drives the real hit-tests, window-proc handlers, prompt state machine and logic, asserts PASS/FAIL per step and writes one PNG per step (17 flows, 101 steps/PNG at light-96 in `build\qa\flows\`, gitignored; text-guarded). Open the PNGs of every changed screen/flow. Not covered: native popup menus, modal windows, real audio/COM endpoints, live window placement/chrome. Flow sources: `src\tests\render_flows.inc`, `render_mixer.cpp`, helper `render_ux.h`.
- PNG renders are lossless-compressed; pixel assertions are against decoded pixels.
- Before finishing: grid alignment, gutters, typography hierarchy, icon rendering, hover states, no clipped/overlapping controls.

## Typography — hierarchy (sizes: Measures table, the only numeric home)

Shared fonts only — no ad-hoc fonts, no GDI text where `draw_text`/DirectWrite applies. Mixer fonts scale by DPI only (`client_px`), never by layout scale: scaling layout must not shrink text.

| Level | Font role | Color |
|---|---|---|
| Page title | header font | primary text |
| Subtitle / description (under title) | small font | secondary text |
| Column/section headers (uppercase eyebrow for list sections) | small-bold font | secondary text |
| Body, controls, values | body font (fields/selectors keep body) | primary text |
| Hints, empty states, metadata | small font | secondary text |
| Feedback / status (never hint-styled) | small-bold font | accent (primary when transient) |

Prompt/button labels centered in their rects. Back/Snapshots header buttons are text-only plain buttons, never custom icon buttons.

## Colors and theme

| Role | Rule |
|---|---|
| Positive/confirm/active (Save/OK, Play, Record, Bypass/global on-off, auto-clip, selected toggles, active labels) | `g_theme.accent` + `g_theme.on_accent` (mixer `ink_on` equivalent); never hardcode |
| Cancel/discard/negative (Ignore/discard, Pause, Stop) | neutral `control`/`control_hover`/`control_pressed`/`control_border`/`text` |
| Row `Delete` text button | neutral at rest; hover/pressed accent fill; disabled on Default neutral + `text2` |
| Green/red | only meters, clipping/recording indicators, non-button marks. Meter `green`/`yellow`/`red` derived in `load_theme()` by tinting semantic green/amber/red with the Windows accent; keep green→amber→red meaning |
| Theme changes | only via `Theme`/`g_theme` (`load_theme`, `mixer_set_theme`); no per-window palettes |

Selected segmented-switch segments use accent + on_accent (`Preset contents`, recorder Source/Output-format).

## Icons and chrome

- Native glyphs via `g_icon_font` + DirectWrite (`draw_text`): chevrons down U+E70D / up U+E70E; star U+E734 on every preset row (yours and defaults) and every snapshot row. No hand-drawn pixelated GDI chevrons/arrows.
- All plain buttons (Back/Snapshots/Close/Source/Recordings and header navigation) share the `draw_plain_button` look, text-only centered, drawn with plain `DT_VCENTER` — no vertical nudge, no custom icon buttons for header navigation.
- Presets header carries only its nav button (`Snapshots`, or `Back` in snapshots view); no `Close` in Presets/Snapshots (native title bar closes). Recordings keeps its header `Close`. Embedded Presets additionally shows `Close` next to `Snapshots`/`Back` (no title bar).
- `EmbeddedWindows` setting (default off): Presets/Recordings/Mixer/Recorder setup open as children inside main instead of top-level windows; while one is embedded the main page paints only its background, ignores mouse input, and the meter timer repaints when it closes.
- Snapshots is an inline view in the same Presets window, never a third window: full-width content card, group headers as tinted strips with accent bar, star + title per entry, title count = snapshot entries only; `Back` (top-right) and Esc return to preset view.
- Preset rows: star + label + only `Delete` on user presets (disabled/neutral on Default); no Save/Rename row actions. Selecting a preset/snapshot closes Presets, returns to main, where Save/Discard live.
- Main: header profile selector, Save/Discard icons (unsaved state), Settings, Bypass power; Recorder order `Record · timer · Pause`; right column `Recordings` above `Setup` (Recorder setup window, not the Settings page); `REC`/`PAUSED` centered above the timer.
- Mixer header follows the other windows: title on top, subtitle directly below on the left.
- Settings cards: small secondary card label, body/status, small hint, right-aligned actions. `Updates & diagnostics` is one card with `Check now`/`Update now` and `Copy report` on the same row. Recorder setup copies Settings row styling (label + description + separator per row, switches right-aligned, triple segmented Source switch, Application-audio selector, MP3/MP4 segmented control on the Output-format row); width-stretched when embedded.
- Status/hint line at the bottom of Presets/Recordings: hint = small regular secondary, feedback = small semibold accent; adapt hint to view.

## Tray and quick panel

- Tray icon states: green = EQ on, grayscale = EQ off, red-dot overlay = recording (combined states supported). Tray menu: Show quick panel (checked, `HKCU\Software\LightAPO\TrayMiniLayout`, default on), Open LightAPO, EQ Enabled, Auto clip, Presets submenu, Recorder submenu (Record/Stop, Pause/Resume, Auto-level, Source, Recent recordings), Settings, Quit.
- Quick panel (tray left click): header (icon/name/version/status), EQ On/Bypassed, preset prev/next, TONE sliders (Preamp `preamp_db`, Bass gain `lowshelf_gain_db`, Bass freq `lowshelf_fc`) with drag/click/wheel editing that marks the preset unsaved and saves through the normal debounce, Auto clip switch, Record/Stop, Pause/Resume, Discard changes with inline `Are you sure?` Yes/No, Refresh, and Open LightAPO last (bottom row); Quit is never inside the panel. Opening it never shows the main window; double-click opens the main window; with Show quick panel off, left click does nothing. Closes on outside click (any button), deactivation, capture loss, Escape, `WM_CLOSE`; double-open guarded; close handlers armed after show/focus.

## Interaction

- Layout foundation: logical 96 DPI scaled by `g_scale`; existing helpers only (`px`, `draw_text`, `fill_round`, `draw_thumb`, `draw_plain_button`, `draw_action_button`). Preserve theme colors, hover/pressed states and live-state reads — never cache toggle state without reading system state.
- Main header order: profile button, Save icon, Ignore icon, Settings, power-icon Bypass. Bypass/EQ and CLIP are controls: accent + on_accent when active, neutral when off; CLIP red only while clipping.
- Direction, never inverted: wheel up ↑ value/scroll, down ↓; drag up/right ↑; scrollbars move down/right with offset.
- Popup menus: shared `show_anchored_popup_menu()` (`px()` + `ClientToScreen()`), anchored under the trigger, flipped above if needed, clamped to the monitor work area; never at cursor/unrelated positions.
- Prompts: confirm before destructive overwrite/delete. No literal tutorial text where concise labels suffice; status feedback stays contextual.

## Measures (single numeric home — every px/pt/scale below lives only here)

| Item | Measure |
|---|---|
| Fonts (`eq_gui`, mixer equivalents) | body 14 normal · small 11 normal · small-bold 11 semibold · title/section 14 semibold · header/page-title 26 semibold · every button label 13 semibold (`g_button_font`/`button_font`) · icons 12 Fluent/MDL2 fallback |
| Spacing scale / card padding / gap between controls | 4·8·12·16 logical px / 12–16 / ≥ 8 |
| List scrollbar gutter (scrollable lists only, never volume/EQ sliders) | 12 px content→scrollbar; centered in gutter, ≥ 8 px engagement |
| Custom-window pattern | bg `theme.bg`; header card x16 y6..70 r8 (`card`+`card_border`); title x32 y8; subtitle x32 y42; content card y78 r8; header action button 592..696 or 464..528, y23..53 |
| Page-header geometry (Settings/Microphone/Connectors, like Presets/Recordings) | title y8..42, subtitle y42..58, header button y23..53 |
| Main client | 960×824 |
| Presets window | 728×568; two 340-wide cards (left x16, right x372); 9 visible rows; flat rows + separators/hover/accent current bar |
| Recordings window | 560×572; header + content cards; flat rows, per-row Copy then Play/Stop; standardized 12 px scrollbar gutter |
| Prompt dialogs | 420×150; inner x26 w368; message centered H+V; buttons centered 121..205 / 215..299, single OK 168..252; edit 26..394 |
| Plain buttons | rounded r4, neutral fill/border, text-only centered |
| Mixer | authored 960×824 canvas, `kLayoutScale` 880/960 = 0.9167 to the 880×756 client, centered via `layout_off_x/y` in `px`/`py`/`logical_x`/`logical_y` + GDI+ transform (never top-left-anchored); embedded 1:1 in the 960×824 main client. Header card 72 logical tall. App rows 66 tall on 76 pitch, 5 visible; volume 0..100% 1:1 with Windows scalar, wheel 5 points. Limiter row centers: Ceiling +64, Lookahead +104, Release +146, Gain reduction +188 (aligned horizontally across label/button/slider/value) |
| Tray quick panel | class `LightAPOTrayFlyout`, 324 logical px wide, anchored bottom-right of anchor-monitor work area with 8 px scaled margin, scrolls when short; closed-watchdog 200 ms while neither foreground nor capture |
| Setup window | 560×396 logical |
| Recorder setup window | 560×436; card x16 y78; 50 px rows pitch, x28..win-28 (label x44 +7 body, desc +27 small secondary, separators x44..win-40), switches at win-80; width-stretched when embedded |
| Popup menus | anchored under trigger with 8 px gap, flip above if needed, clamp to monitor work area |


## Coverage inventory

Every window/page/dialog/button/menu/shortcut listed from code with its status (probado / falla / no cubrible / pendiente) and code/harness reference: `docs\qa-coverage.md`. Keep it updated when a control or harness item is added; it is a reference map, not a per-iteration ritual.
