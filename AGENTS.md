# LightAPO — Repo Agent Rules

Extends global (`~/.config/opencode/AGENTS.md`) and workspace (`windows_tools/AGENTS.md`).
Read `docs/agents/memory.md` first and update it at task close.

## UI look (mandatory)

**UI look**: read `windows_tools/UI-STANDARD.md` before any UI edit; it overrides older style wording.
Known visual gaps (seen in screenshots; some captures were mid-edit: confirm in code, delete the line if already fixed, fix only when that view is in scope):
- Settings uses `Back`: keep it only when shown inside the main window; a separate window uses caption X.
- Settings toggles already match the standard; keep them.

## Purpose and architecture

- Native Windows x64 C++17 (MSVC `/MT`) audio toolkit: APO DLL (COM) installed on render
  endpoints, EQ/presets/mixer/limiter/auto clip guard/recorder and Realtek controls.
- `src/apo/`: `LightAPO.cpp` (COM exports), `apo_engine.*`, `limiter.*` (DSP), `LightAPO.def`.
- `src/common/`: `config_format.*` (paths, identity DEV/PROD, config parsing),
  `meter_shared.h` (shared-memory layouts), `app_version.h`, `preset_utils.*`,
  `update_check.*`.
- `src/gui/`: `eq_gui.cpp` (WinMain + main window/quick panel), `presets_window.*`,
  `diagnostics*`, `recordings_window*`, `recorder_setup_window.*`, `audio_recorder.*`,
  `mixer_window.*`/`mixer_sessions.*`/`mixer_logic.h`, `rtk_audio.*`, `tray.*`, `lightlink.*`,
  `ui_text.*`, `ui_theme.h`, `hit_test.h`; shared state/logic helpers in `*_logic.h/.cpp`.
- `src/setup/`: installer/uninstaller with embedded payload (`setup.cpp` + `.rc`/`.manifest`),
  UI `asInvoker`, elevates internally with `--auto-install`/`--auto-uninstall`.
- `scripts/` (`install.ps1`, `uninstall.ps1`, `release-local.ps1`, build scripts) and
  `resources/` (profiles, default config).

## Build, tests, and harness

- Build: `scripts\build.bat [setup|skip-tests]` (`full` default; uses MSVC via `vswhere`).
  `skip-tests` builds DLL+GUI, copies `LightAPO-DEV.exe`, prints `BUILD_OK`.
- Tests from `build\`: `build\test_engine.exe` (pure checks) and `build\test_com.exe`
  (loads `LightAPO.dll` with temp ProgramData override; tests COM/offline/flat tap).
- Harness (windowless, fake in-memory state): `build\test_render.exe`
  - `--render <out_dir> [screen|all]` (default lean light-96; `all` = full light/dark × 96/144).
  - `--flows <out_dir> [flow]` (UX flows, real hit-tests; default light-96).
  - There is no `--qa` flag. Guardrails fail loud on text/blank-image issues.
- `src\tests\test_setup.ps1` installs/uninstalls for real and restarts Audiosrv; requires
  `-AllowSystemChanges` or CI. `src\tests\test_installer.ps1`/`test_uninstaller.ps1` parse
  install/uninstall scripts by AST and test on `%TEMP%`; keep scripts PowerShell-parseable.
- `scripts\release-local.ps1` kills `LightAPO`/`LightEQ`, builds/tests/packages/installs and
  verifies hashes; local release/install/relaunch is part of the global delivery rule; full
  GitHub release/tag/push requires explicit approval.

## DEV sandbox and safety

- DEV detected in `WinMain` from `-DEV.` in exe name or `--dev` before AUMID/mutex/routes;
  sets `lighteq_set_dev_mode(dev)`; if `lighteq_dev_isolation_ok()` fails, MessageBox +
  fail-closed exit 1.
- DEV identity: data `%ProgramData%\LightAPO-DEV` (no `LightEQ` fallback), registry
  `Software\LightAPO-DEV`, mutex `Local\LightAPO-DEV.SingleInstance`, AUMID/classes/titles
  `(DEV)`. Never hardcode new literals; use the `config_format.*` helpers.
- The APO DLL is always production (`/DLIGHTAPO_APO_BUILD`): DEV switch is inert there and the
  DLL must not contain DEV literals (`test_engine` scans it). Never add DEV branches outside
  `#ifndef LIGHTAPO_APO_BUILD` in `config_format.*`.
- DEV walls: no hotkey, LightLink, update/elevation/MPO/startup, recorder blocked, mixer has
  no real sessions/volume/mute/solo/master, no Realtek COM writes, initial config forced to
  flat/disabled in memory. Setup exe is production-only.
- Test/render paths must stay windowless and fake: no user registry/files/audio/COM; only
  theme/accent read and `out_dir` writes are tolerated. New paint side effects need a seam
  under `LIGHTAPO_TEST_RENDER`.
- Never run `test_setup.ps1`, `release-local.ps1`, `LightAPO-Setup.exe`, or launch production
  LightAPO from read-only subagents; sandbox agents use `LightAPO-DEV.exe` only.

## Invariants

- Keep the APO CLSID fixed: `{71D47AA9-D7AF-41F5-AE25-1C079DF0E33A}`.
- `APOProcess` publishes the pre-EQ flat tap (heartbeat 2 s; ring 240000 frames; capture only
  with fresh heartbeat) before EQ processing. Layout changes require bumping meter/flat magic
  constants (`LIGHTEQ_METER_MAGIC` / `LIGHTEQ_FLAT_MAGIC`).
- Data lives only under `%ProgramData%\LightAPO` resolved via env (`program_data_base` and
  `lighteq_*_path` helpers); `LightEQ` fallback only in prod; no hardcoded user paths.
- Installer security: never follow reparse points/junctions; keep
  `Assert-NoReparsePoint`/`Assert-AdminOwnedDirectory`; ACLs via `icacls`; never write own
  CLSIDs or Equalizer APO CLSIDs into `backup.json` as originals; sanitize Equalizer APO
  CLSIDs; never add personal presets to `resources/profiles/`.
- Enumerate shared state before editing (meter/flat files, config/working/profiles caches,
  font/theme caches, LightLink mailbox, mixer sessions, HKCU state, recorder); no pointers
  retained across mutating calls; cache keys include every dimension affecting result.
- Protects `Default` preset; confirmation for overwrites/deletes; single-instance mutex
  forwards second launch.
- UI: coordinates scaled from 96 DPI via `px()` and theme helpers; every clickable updates
  all 5 sites (paint/hover, hit-test, mouse move, button up, capture/leave resets); no hardcoded
  colors outside `Theme`/`g_theme`/shared fonts; update `docs/qa-coverage.md` (`kCases`/
  expected labels) when adding screens.

## Version and release

- Single source `src/common/app_version.h`; keep `src/setup/setup.manifest` in sync
  (`X.Y.Z.0`); tag must equal `v<version>` or release workflow fails.
- Bump version only with explicit request. Release workflow uses optional signing secrets;
  never commit secrets/certs.
