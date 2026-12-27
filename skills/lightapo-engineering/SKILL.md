---
name: lightapo-engineering
description: Work safely on LightAPO's APO DSP, Win32 GUI, recorder pipeline, Realtek backend and installer. Use when modifying recording, EQ, presets, tray behavior, setup/install scripts or fixing UI/audio bugs in LightAPO.
---

# LightAPO Engineering

Start: `AGENTS.md`, then `skills\lightapo-ui\SKILL.md` for any UI change (it wins on UI conflict). Delivery/test cadence: `AGENTS.md` (condensed) — not restated here.

## Shared state — enumerate before editing shared infrastructure

Every consumer/writer and its invariants, checked before any change to these:

| Shared state | Consumers / writers |
|---|---|
| `meter.bin` / `flat.bin` layouts (`src/common/meter_shared.h`: `LightEqMeterShared`, `LightEqFlatShared`, 240000-frame ring) | APO writes; GUI meter/auto-clip and recorder tap read |
| `LightEqConfig`, `config.txt`/`working.txt`, profiles (`resources/profiles/`, `%ProgramData%\LightAPO\profiles\`) | APO reloads on watch; GUI writes via presets/actions |
| GUI text/GFX caches and font registry (`g_font_descs` in `ui_text.cpp`, theme/`g_theme`) | All windows paint through them |
| LightLink mailbox (`cmd\apo\*.cmd`, `apo.state`) | Hub writes commands; GUI UI thread drains (protocol canonical: LightSuite `skills\lightsuite-engineering\SKILL.md`) |
| Mixer session state + icon cache (`mixer_window/sessions`) | Session callbacks + window refresh |
| Registry `HKCU\Software\LightAPO` (toggles, `MixerSoloMuted`, update state) | GUI/tray/mixer read+write |
| Recorder state (source, gains, pause, heartbeat `recorder_tick`) | Recorder thread + GUI/tray/hotkey |

Invariants for all of the above: no pointer/reference held across a call that can mutate/reallocate the container (copy or re-fetch); a cache key includes every input dimension affecting the result (size, scale, theme, context) unless compensation at use time is proven.

Local zoom levels: N0 sample/line · N1 DSP block/GUI component · N2 pipeline (APO→GUI→config) · N3 global state/config/shared memory · N4 OS/audio driver/endpoint/hardware.

APO field diagnosis: record OS build, endpoint, driver version, sample rate/bit depth/channels, buffer size and other installed APOs before theorizing. "No effect" ⇒ verify endpoint APO registration first (Windows/driver updates unregister it; exclusive/ASIO bypass it). Clicks/dropouts ⇒ process time vs buffer duration and DPC latency at N4 before DSP math. Crashes ⇒ the `audiodg.exe` dump, not the GUI. Group failures by (OS + driver + device); ship consent-based diagnostics without personal data. Every install change must be reversible without leaving the user silent.

## Invariants by area

### APO / EQ / meter

| Invariant | Detail |
|---|---|
| Flat tap first | `LightEqAPO::APOProcess` publishes pre-EQ input with `publish_flat` before running the engine; recorder heartbeat `recorder_tick` gates capture (stale heartbeat ⇒ no capture, crashed recorder cannot leave it running) |
| Meter | Peak decay `exp(-dt/0.8)` in APO, publish throttled to 16 ms; GUI `TIMER_METER` 33 ms visible (200 ms hidden), bars fast-smoothed, numeric dB text every 4 ticks (~132 ms) |
| Auto-clip guard | Lowers `preamp_db` by 1 dB steps, ~300 ms throttle, while `clip_tick` is fresh; writes `config.txt` |
| Limiter | Moving-minimum/release/cascaded box filters over the lookahead; gain never steps or rises above what a delayed sample needs |
| DLL swap | After changing the APO DLL, restart the audio service or rerun setup — running audio engines keep the old DLL loaded |

### GUI (non-visual; visual rules: UI skill only)

- Custom-painted; all coordinates logical 96 DPI scaled by `g_scale`. Use existing helpers/theme fields; never hardcode colors outside an existing state pattern.
- A new clickable area updates all five places: paint/hover, hit-test/view mouse-down, `WM_MOUSEMOVE`, `WM_LBUTTONUP`, `WM_MOUSELEAVE`/`WM_CAPTURECHANGED` resets.
- Labels short and English; no literal tutorial text in footers.
- Presets window reads `g_profiles`/`g_profile`, reloads history via `list_history_files`, reuses `action_*`. Recordings window: per-row hit-test (Copy then Play/Stop), draggable scrollbar, wheel scrolling; timer `1` resets Play/Stop at playback end.

### Recorder

| Invariant | Detail |
|---|---|
| Stereo source, flat by default | Use the pre-EQ `flat.bin` tap when active; loopback fallback only if the tap is unavailable. A still tap may just be silence: switch only while loopback is audible and tap still, return when tap advances (`flat_fallback.h`). `Apply EQ` on ⇒ record default-output loopback post-EQ (event-driven, 50 ms buffer); off keeps the flat tap |
| Output | MP3 default or MP4 via the `Output` toggle (registry `RecorderMp4`), both Media Foundation SinkWriter; MP3 44.1 kHz stereo 128 kbps; MP4 AAC 44.1 kHz stereo 128 kbps + H.264 320×180 black 5 fps. Saved to `Music\LightAPO Recordings` (`recorder_save_folder_wide()`) |
| Pause | Freezes the timer and discards captured audio while paused; resume continues the same file |
| Auto-level | Mic + stereo-mix only (stereo reference, mic only, gain clamped 0.2..8.0, fast attenuation/slow boost, instantaneous RMS limiter). Moving a manual Mic/Stereo slider (`recorder_set_manual_gains`) disables it and applies manual gains immediately, even while recording. Do not raise max gain aggressively without re-testing quiet-microphone cases |
| Capture worker | `record_thread` (`audio_recorder.cpp`), 10 ms poll, visualizer peaks every 33 ms; sources `RECORDER_SOURCE_MIC/STEREO/BOTH` |
| Stop | Every user stop (GUI/tray/hotkey) saves and calls `finish_recording_ui(hwnd, true, true)`: copies the file to the clipboard, sends a native notification |
| Playback | Media Foundation `IMFSourceReader` → `waveOut` (`recording_player.*`), one file at a time; never MCI `mpegvideo` (visible video window for MP4) |
| Recent recordings | Per-row Copy then Play/Stop; Copy uses `CF_HDROP` with copy drop effect so `Ctrl+V` works in Explorer/Discord/WhatsApp |

### Installer / portable paths

| Invariant | Detail |
|---|---|
| Paths | `config_format.cpp` resolves `%ProgramData%\LightAPO` with legacy `LightEQ` fallback; setup resolves Program Files/ProgramData from environment. Never hardcode `C:\...` |
| Setup behavior | UI asInvoker; Install/Uninstall elevates with `--auto-install`/`--auto-uninstall` so the elevated process runs and shows Done directly (never a second click). App launches unelevated only on Finish of a successful Done page (`--quiet`/unattended and Done-X never launch). `--quiet`, `--remove-data`, `--extract <dir>`, `--wait-pid <pid>` stay supported; installs `Uninstall.exe`, registers the HKLM entry |
| Audio detection | Active `MMDevices\Audio\Render` endpoints (`DeviceState=1`), friendly name/driver from properties; AUDIO OUTPUT card status right-aligned on the driver/hint line |
| Injection target | Step 2: all endpoints vs selected (persisted `HKLM\SOFTWARE\LightAPO\InjectionTarget[Guid]`, preloaded by setup UI). `install.ps1` `-Target all\|selected`, `-TargetEndpoint <GUID>`, `-NoDesktop`, `-NoStartMenu`; selected mode configures only that endpoint, restores/detaches other LightAPO-configured endpoints from `backup.json`, validates the GUID, aborts if missing. `uninstall.ps1` removes the key |
| Payload | Setup embeds `install.ps1`/`uninstall.ps1`, all bundled public profiles and `default_config.txt` at build time — editing the scripts requires a rebuild to embed them. Data migration, ACLs and APO/endpoint registration live in `install.ps1` |

## Verification

Repo asserts (cadence and delivery by change type: `AGENTS.md`): `scripts\build.bat` → `BUILD_OK`; `build\test_engine.exe` and `build\test_com.exe` → exit 0; installed GUI/DLL SHA256 vs `build\` after a logic install; window title `LightAPO v<version>`. Leave no test recordings, presets or registry values behind.

Recorder QA case (phase 2 / user-live only): pause freezes the timer and discards captured audio while paused; resume continues recording into the same file.

## UI QA profile

Method: the elevated-QA contract in workspace `windows_tools\AGENTS.md` (canonical; not restated). LightAPO deltas only:

- Lean QA default per edit: one build/test pass and, for a UI change, inspect only the changed surface (at most 1-2 captures); rely on existing regression assertions; full matrices, pixel sweeps and coverage audits are pre-release only. Never weaken or delete a test to pass.
- GUI/setup are owner-drawn (no UIA tree): drive phase-2 instances by `PostMessageW` (`WM_LBUTTONDOWN/UP`) with paint geometry; captures are evidence, never the assertion surface.
- No same-session GUI sandbox: the single-instance mutex (`Local\LightAPO.SingleInstance`) forwards a second launch to the live instance, and APO endpoints are system state. Live GUI/installer QA is phase 2 (parent session) only.
- Elevated installer/APO/COM surfaces only via phase-2 `release-local.ps1`; declare every UAC approval in the log; blocked steps are `BLOCKED`, never `PASS`. Cleanup asserts install dir, `%ProgramData%\LightAPO` per data policy and the HKLM entry; leftovers are `KNOWN-DEFECT`, separate from the verdict.
- Optional external skills are never vendored or required, and none is adopted without explicit confirmation. Before any use, verify the candidate itself — install count, source reputation, GitHub stars, skills.sh audits — and read its actual `SKILL.md`; search-result metadata is not trustworthy evidence. In particular: `microsoft/winappcli@winapp-ui-automation` only when the `winapp` CLI exists **and** the surface exposes real UIA controls (this owner-drawn GUI/setup mostly do not); `find-skills` is discovery-only.
