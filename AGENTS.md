# LightAPO - Agent Guide

Native C++/Win32 audio toolkit (APO DLL + GUI + mixer + recorder + setup) replacing Equalizer APO/Peace/vendor console/recorder. Self-contained in any clone; optional layers add, never replace — on conflict the precedence chain applies and the lower copy is fixed in the same task.

## Condensed rules (detail: skills below)

- Precedence: user request > safety/Safe testing > this file > active skill > memory/history (never normative).
- Phase 1 (safe, default): investigation/tests/subagents/audits/docs — no launch/close/kill/elevate/install/schedule, no synthetic input or UAC, no touching live session/user state. Pure tests, static review, temp-isolated sandbox and attach-only measurement only; report what was not verified live. Never kill a running exe to unblock a build/link — report the lock.
- Phase 2 (delivery, parent session only, code change, user present or explicit request): ends with latest build running per repo delivery recipe, verified by hash/process, never stale behind a fresh build. If install/UAC/a check is blocked, give actual output and which build remains. UI/style-only: build + tests, relaunch `build\LightAPO.exe`, no setup/APO reinstall. Logic/runtime (APO/DSP, COM/endpoints, installer payload, audio): full `release-local.ps1`, verify launched GUI/DLL hashes vs `build\`.
- Tests by phase: iterating = compile only (`skip-tests`) + pure test exe when logic changed; full gate (build, `test_engine`, `test_com`, installer/sandbox, visual) only at phase-2 delivery/pre-release/release. Report actual output; never weaken a test to pass.
- Diagnose: one-place symptom → zoom in (smallest repro, call site); multi-surface → zoom out (shared state/caches/registries first). Before editing shared infrastructure enumerate every consumer/writer (engineering skill). Full method: global canonical (pointers below).
- Never commit/push/tag/publish unless explicitly asked; Conventional Commits, English. Artifacts in English; chat in Spanish.
- Data protection: never hardcode user dirs, drive letters or `C:\...` paths in runtime code (use `%ProgramData%`, `%ProgramFiles%`, known folders, repo-relative paths); no personal paths, machine config, secrets or tokens in code/docs/logs/commits; tests leave no user state (recordings, presets, registry).

Canonical pointers (optional; condensed rules govern standalone): `skills\lightapo-engineering\SKILL.md` (invariants, shared state), `skills\lightapo-ui\SKILL.md` (UI/style — wins on UI conflict; render + flow gate), `skills\lightapo-release\SKILL.md` (release); workspace `windows_tools\AGENTS.md` (phases, Safe testing, UI QA); user `~/.config/opencode/AGENTS.md` (chat, code, shell, diagnosis).

## Commands

| Command | Purpose |
|---|---|
| `scripts\build.bat` | Build APO DLL, GUI, setup, tests; copies `build\LightAPO-DEV.exe`; `skip-tests` = DLL+GUI |
| `build\test_engine.exe` / `build\test_com.exe` | Pure tests: DSP/config/identity; COM exports + offline/flat pipeline |
| `build\test_render.exe` | Windowless: `--render build\qa\renders` (192 PNG, light/dark × 96/144); `--flows build\qa\flows` (101 steps/PNG) |
| `scripts\release-local.ps1 -BackupDir <dir>` | Build+test+package+sync+install same build (verifies hash); `-NoInstall` skips install, no `-BackupDir` outputs `dist\` |
| `scripts\install.ps1` / `uninstall.ps1` | Elevated install/uninstall (inside setup exe) |
| `docs\testing-checklist.md` | Manual/VM verification cases |

## DEV sandbox (parent launches one, minimized, phase 2; subagents never launch it)

- Detection: `-DEV.` exe name or `--dev`, resolved in WinMain before AUMID/mutex/data path; fail-closed abort if `lighteq_dev_isolation_ok()` fails. `config_format.*` helpers: data `%ProgramData%\LightAPO-DEV`, key `HKCU\Software\LightAPO-DEV`, mutex `Local\LightAPO-DEV.SingleInstance`, classes `*-DEV`, AUMID `LightSuite.LightAPO-DEV`, title/tray tip `(DEV)`. APO DLL builds `/DLIGHTAPO_APO_BUILD` (dev inert, no DEV literals; `test_engine` scans DLL).
- Walls in DEV: no hotkey, LightLink, update check, elevation/MPO/startup writes, recorder start/app list, mixer session list/volume/mute/solo, Realtek COM writes; registry writes only `HKCU\Software\LightAPO-DEV`; silent flat config. Setup exe is prod-only. `build.bat` copies GUI to `build\LightAPO-DEV.exe` (warn if locked). Identity tests: `test_engine`; fake-state flows: `render_flows.inc`, `render_mixer.cpp`.

## Versioning

- Single source: `src/common/app_version.h` (`LIGHTAPO_VERSION_MAJOR/MINOR/PATCH`, `_ANSI`, `_WIDE`); GUI title, setup VERSIONINFO and uninstall registry version consume it. Keep `src/setup/setup.manifest` in sync.
- Bump only that header (+manifest), rebuild, then release. Never duplicate version strings in source/scripts.

## Module map

| Path | What |
|---|---|
| `src/apo/LightAPO.cpp` | APO COM DLL; watches config, crossfades DSP, publishes meter + pre-EQ flat tap |
| `src/apo/apo_engine.*`, `limiter.*` | DSP: preamp, low shelf, 31-band EQ, min-phase filters; optional lookahead limiter |
| `src/common/config_format.*`, `meter_shared.h` | Config, portable paths (`%ProgramData%\LightAPO`, legacy `LightEQ` fallback); data: `config.txt`, `meter.bin`, `flat.bin`, `profiles\`, `history\`, `active_profile.txt` |
| `src/common/app_version.h`, `update_check.*`, `preset_utils.*` | Version constants; preset helpers; WinHTTP update check max 1x/24 h (`UpdateLastCheck`/`UpdateCheckEnabled`), never downloads/executes; opens release page |
| `src/gui/eq_gui.cpp` | Main GDI+ UI: main/More/Microphone/Connectors, diagnostics/copy-report |
| `src/gui/presets_window.*`, `presets_logic.*` | Presets/Snapshots window and pure preset logic |
| `src/gui/recordings_window.*`, `recording_player.*` | Recent recordings (Copy/Play) and Media Foundation playback |
| `src/gui/recorder_setup_window.*` | Recorder setup (source/apply-EQ/format), embeddable |
| `src/gui/audio_recorder.*`, `flat_fallback.h` | WASAPI mic/loopback + flat-tap recorder, mix/pause/auto-level, MP3/MP4 |
| `src/gui/mixer_window.*`, `mixer_sessions.*`, `mixer_logic.h` | Per-app mixer (volume/pan/mute/solo) + limiter; pure fader/pan/solo logic |
| `src/gui/rtk_audio.*` | Realtek COM/Core Audio backend (popup, mic, jack retasking, recording mode) |
| `src/gui/tray.*`, `tray_logic.h`, `lightlink.*` | Tray icon/menu/quick panel + rules; LightLink bus (poll 1 s, heartbeat 2 s, TTL 4 s; protocol: LightSuite engineering skill) |
| `src/gui/diagnostics.*`, `ui_text.*`, `ui_theme.h`, `hit_test.h` | System report (`Copy report`, `%USERPROFILE%` redacted; log rotates 512 KB); DirectWrite caches; theme; hit-test |
| `src/setup/setup.cpp` (+`.rc`/`.manifest`) | Setup/uninstaller exe (asInvoker UI, embedded payload, elevates internally) |
| `scripts/`, `resources/`, `src/tests/` | Build/install/uninstall/release; icon/default config/bundled profiles; pure + installer tests |

## Critical invariants (detail: engineering skill)

- APO CLSID is stable product identity — never change it. `publish_flat` (pre-EQ) runs before the engine in `APOProcess`; limiter gain never steps or rises above what a delayed sample needs.
- Data lives in `%ProgramData%\LightAPO` (`config.txt`, `meter.bin`, `flat.bin`, `profiles\`, `history\`, `active_profile.txt`, logs); legacy `%ProgramData%\LightEQ` is fallback only when new dir is absent.
- `backup.json` must never restore Equalizer APO CLSIDs; uninstall sanitizes them. Endpoint setup preserves/migrates Equalizer APO/LightAPO endpoints; Equalizer APO optional. Injection target persists in `HKLM\SOFTWARE\LightAPO\InjectionTarget[Guid]`.
- Mixer solo: apps muted by solo are saved in `HKCU\Software\LightAPO\MixerSoloMuted` **before** muting and restored on exit or next start after a crash — keep that order.
- Setup overwrites `Uninstall.exe` on upgrades (`CopyFileW` with `FALSE`). Never bundle personal presets or default to one; fall back to `Default`.

## Memory

`docs\memory.md` is a non-normative handoff log: read newest entries at task start, update it (newest first: date, files, summary, verification, follow-ups) after changes; older entries in `docs\history\`. No secrets.
