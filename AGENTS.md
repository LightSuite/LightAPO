# LightAPO - Agent Guide

Native C++/Win32 audio toolkit (APO DLL + GUI + mixer + recorder + setup) replacing Equalizer APO/Peace/vendor console/recorder in one app. Self-contained: works in any clone with no user/workspace files; optional layers add, never replace — on conflict the session precedence chain applies and the lower copy is fixed in the same task.

## Condensed rules (detail: skills below)

- Precedence: user request > safety/Safe testing > this file > active skill > memory/history (never normative).
- Phase 1 (safe, default): investigation/tests/subagents/audits/docs-only — no launch/close/kill/elevate/install/schedule, no synthetic input or UAC, no touching the live session or user state. Pure tests, static review, temp-isolated sandbox and attach-only measurement only; report what was not verified live. Never kill a running exe to unblock a build/link — report the lock.
- Phase 2 (delivery, parent session only, code change, user present or explicit in-session request): ends with the latest build running for the user **per the repo's delivery recipe**, verified by hash/process, never a stale copy left behind a fresh build. If install/UAC/a check is blocked, say so with actual output and which build remains. UI/style-only: build + tests, relaunch `build\LightAPO.exe`, no setup/APO reinstall. Logic/runtime (APO/DSP, COM/endpoints, installer/setup payload, audio paths): full `release-local.ps1` workflow per the recipe, verify the launched copy's GUI/DLL hashes vs `build\`.
- Tests by phase: iterating = compile only (`skip-tests` fast path) + pure test exe when pure logic changed; full gate (complete build, `test_engine` + `test_com`, installer/sandbox, visual) only at phase-2 delivery/pre-release/release. Report actual output; never weaken a test to pass.
- Diagnose condensed: one-place symptom → zoom in (smallest repro, exact call site); multi-surface → zoom out (shared state/caches/registries first). Before editing shared infrastructure, enumerate every consumer/writer (list: engineering skill). Full method: global canonical (pointers below).
- Never commit/push/tag/publish unless explicitly asked; Conventional Commits, English. Artifacts in English; chat in Spanish.
- Data protection: never hardcode user directories, drive letters or absolute `C:\...` paths in runtime code (use `%ProgramData%`, `%ProgramFiles%`, known folders, repo-relative paths); never put personal paths, machine config, secrets or tokens in code/docs/logs/commits; tests must not touch or leave behind user state (recordings, presets, registry values).

Canonical pointers (optional when present; the condensed rules above govern standalone): `skills\lightapo-engineering\SKILL.md` (invariants, shared state), `skills\lightapo-ui\SKILL.md` (all UI/style rules — wins on UI conflict), `skills\lightapo-release\SKILL.md` (release checklist); workspace `windows_tools\AGENTS.md` (phases, Safe testing, elevated UI QA contract); user-level `~/.config/opencode/AGENTS.md` (communication, code, shell, diagnosis).

## Commands

| Command | Purpose |
|---|---|
| `scripts\build.bat` | Build APO DLL, GUI, setup, tests. `skip-tests` = DLL+GUI only (iteration fast path) |
| `build\test_engine.exe` / `build\test_com.exe` | Pure tests: DSP/config/DSP-logic; COM exports + offline/flat pipeline |
| `scripts\release-local.ps1 -BackupDir <dir>` | Build+test+package+backup sync+local install of the same build (verifies hash); `-NoInstall` skips install, no `-BackupDir` outputs to `dist\` |
| `scripts\install.ps1` / `scripts\uninstall.ps1` | Elevated install/uninstall (embedded in setup exe) |
| `docs\testing-checklist.md` | Manual/VM/tester verification cases |

## Versioning

- Single source: `src/common/app_version.h` (`LIGHTAPO_VERSION_MAJOR/MINOR/PATCH`, `_ANSI`, `_WIDE`); GUI title `LightAPO v<version>`, setup VERSIONINFO and uninstall registry version consume it. Keep `src/setup/setup.manifest` in sync.
- Bump only that header (+manifest), rebuild, then release. Never duplicate version strings in source/scripts.

## Module map

| Path | What |
|---|---|
| `src/apo/LightAPO.cpp` | APO COM DLL (`IAudioProcessingObject`/`IAudioSystemEffects`); watches `config.txt`, crossfades DSP, publishes meter + pre-EQ flat tap |
| `src/apo/apo_engine.*`, `src/apo/limiter.*` | DSP: preamp, low shelf, 31-band EQ, min-phase filters; optional lookahead limiter |
| `src/common/config_format.*`, `meter_shared.h` | Config/profile format + portable paths (`%ProgramData%\LightAPO`, legacy `LightEQ` fallback); data: `config.txt` (`enabled`, `preamp_db`, `lowshelf_fc/gain_db`, `graphic_eq` 31 bands 20 Hz-20 kHz), `meter.bin`, `flat.bin`, `profiles\`, `history\`, `active_profile.txt` |
| `src/common/app_version.h`, `update_check.*`, `preset_utils.*` | Version constants; preset helpers; update check: background WinHTTP GET to GitHub Releases `latest`, max 1x/24 h (`UpdateLastCheck`, toggle `UpdateCheckEnabled` in `HKCU\Software\LightAPO`), never downloads or executes anything - opens the release page via `ShellExecuteW` only |
| `src/gui/eq_gui.cpp` | Main custom-drawn GDI+ UI: main/More/Microphone/Connectors, diagnostics/copy-report |
| `src/gui/presets_window.*`, `presets_logic.*` | Presets/Snapshots window and pure preset logic |
| `src/gui/recordings_window.*`, `recording_player.*` | Recent recordings (Copy/Play) and Media Foundation playback |
| `src/gui/recorder_setup_window.*` | Recorder setup (source/apply-EQ/format), embedded-child capable |
| `src/gui/audio_recorder.*`, `flat_fallback.h` | WASAPI mic/loopback + flat-tap recorder, resample/mix/pause/auto-level, MP3/MP4 |
| `src/gui/mixer_window.*`, `mixer_sessions.*`, `mixer_logic.h` | Per-app mixer (volume/pan/mute/solo) + master limiter controls; pure fader/pan/solo logic |
| `src/gui/rtk_audio.*` | Realtek COM/Core Audio backend (popup, mic, jack retasking, recording mode) |
| `src/gui/tray.*`, `tray_logic.h`, `lightlink.*` | Tray icon/menu/quick panel + pure rules; vendored LightLink hub bus (GUI thread only; protocol canonical in LightSuite `skills\lightsuite-engineering\SKILL.md`: poll 1 s, heartbeat 2 s, hub TTL 4 s) |
| `src/gui/diagnostics.*`, `ui_text.*`, `ui_theme.h`, `hit_test.h` | System report (More > Copy report: OS, settings, Realtek detection, APO registration/endpoints, update state, tails of `lightapo.log`/`install.log`, `%USERPROFILE%` redacted; `log_line()` rotates `lightapo.log` at 512 KB); DirectWrite text/font caches; theme; hit-test helpers |
| `src/setup/setup.cpp` (+`.rc`/`.manifest`) | Self-contained setup/uninstaller exe (asInvoker UI, embeds payload, elevates internally) |
| `scripts/`, `resources/`, `src/tests/` | Build/install/uninstall/release workflows; icon/default config/bundled profiles; pure tests + installer tests |

## Critical invariants (detail: engineering skill)

- APO CLSID is stable product identity — never change it. `publish_flat` (pre-EQ) runs before the engine in `APOProcess`; limiter gain must never step or rise above what a delayed sample needs.
- Data lives in `%ProgramData%\LightAPO` (`config.txt`, `meter.bin`, `flat.bin`, `profiles\`, `history\`, `active_profile.txt`, logs); legacy `%ProgramData%\LightEQ` is fallback/migrated only when the new dir is absent.
- `backup.json` must never restore Equalizer APO CLSIDs; uninstall sanitizes them. Endpoint setup preserves/migrates Equalizer APO/LightAPO endpoints; Equalizer APO is optional, never a runtime dependency. Injection target persists in `HKLM\SOFTWARE\LightAPO\InjectionTarget[Guid]`.
- Mixer solo: apps muted by solo are saved in `HKCU\Software\LightAPO\MixerSoloMuted` **before** muting and restored on exit or next start after a crash — keep that order.
- Setup overwrites `Uninstall.exe` on upgrades (`CopyFileW` with `FALSE` overwrites). Never bundle personal presets or default to one; fall back to `Default`.

## Memory

`docs\memory.md` is a non-normative handoff log: read its newest entries at task start, update it (newest first: date, files, summary, verification, open follow-ups) after meaningful changes; older entries live in `docs\history\`. No secrets or personal/machine data in it.
