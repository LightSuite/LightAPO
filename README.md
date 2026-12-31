<div align="center">
  <img src="docs/screenshots/icon.png" alt="LightAPO icon" width="96">
  <h1>LightAPO</h1>
  <p><strong>Your entire audio chain in one small app.</strong></p>
  <p>LightAPO replaces a stack of EQ, preset, mixer and recorder tools with one native Windows app. Tune 31 bands, save presets, balance every app and record clean MP3 or MP4 — from the same window and tray panel.</p>
  <p>
    <a href="https://github.com/LightSuite/LightAPO/releases/latest"><img src="https://img.shields.io/github/v/release/LightSuite/LightAPO?style=flat&label=release&color=08C" alt="Latest release"></a>
    <a href="#notes"><img src="https://img.shields.io/badge/Windows%2010%2022H2%20%7C%2011%20x64-4493F8?style=flat-square&logo=windows&logoColor=white" alt="Windows 10 22H2 and Windows 11 x64"></a>
    <a href="LICENSE"><img src="https://img.shields.io/github/license/LightSuite/LightAPO?style=flat&color=08C" alt="MIT License"></a>
  </p>
  <p>
    <a href="https://github.com/LightSuite/LightAPO/releases/latest">Download</a> ·
    <a href="#features">Features</a> ·
    <a href="#screenshots">Screenshots</a> ·
    <a href="#installation">Installation</a> ·
    <a href="#usage">Usage</a> ·
    <a href="#building-from-source">Build from source</a> ·
    <a href="#notes">Notes</a>
  </p>
</div>

<p align="center">
  <img src="docs/screenshots/demo.gif" alt="LightAPO tone sliders, EQ and mixer" width="100%">
</p>

## Why LightAPO

Getting good sound on Windows usually means chaining an APO equalizer, a preset manager, a separate per-app mixer and a recorder, each with its own configuration and window. LightAPO installs one audio processing object on your playback endpoints and gives you the equalizer, presets, mixer, limiter and recorder in one app that also lives in the tray.

| | LightAPO | Usual stack of separate tools |
|---|---|---|
| Apps to configure | One app | Equalizer + mixer + recorder, often more |
| Per-app mixer built in | Yes, with limiter | Usually a separate tool or not available |
| Recorder with MP3/MP4 output | Yes, one hotkey | Usually separate software |
| Presets include mixer and limiter | Yes, chosen when saving | Rarely |
| Update checks | Only when you ask; no personal data sent | Varies |
| License | MIT | Varies |

## Table of contents

- [Why LightAPO](#why-lightapo)
- [Features](#features)
- [Screenshots](#screenshots)
- [Installation](#installation)
- [Usage](#usage)
- [Building from source](#building-from-source)
- [Notes](#notes)
- [Contributing](#contributing)
- [License](#license)
- [Acknowledgements](#acknowledgements)

## Features

**Equalizer**

- **31 bands:** a 31-band graphic EQ with preamp, low-shelf bass and a live response view. Shape your sound, compare with bypass, and watch the built-in meters as you go.
- **Auto clip guard:** turns the preamp down automatically when the signal clips, while preserving your manual preamp setting.

**Presets**

- **Built-in and your own:** save custom presets and snapshots, or start from nine built-in defaults such as Bass Clarity, Late Night and Warm Bass.
- **Presets carry your chain:** presets store the EQ scope, mixer and limiter as configured, and **Save** can store EQ only, EQ + Mixer, or EQ + Mixer + Limiter. The `Default` preset is protected, and overwrites or deletes ask for confirmation first.

**Mixer and limiter**

- **Every app at the right volume:** per-app volume, pan, mute and solo on the default output. Solo restores everything on exit — even after a crash.
- **Soft limiter:** set ceiling, lookahead and release to keep peaks under control.

**Recorder**

- **Record, play, paste:** capture the microphone, stereo mix (a pre-EQ flat tap) or both, optionally apply EQ on capture, and write MP3 or MP4. Stopping copies the file to your clipboard with a notification, and recent recordings play or copy from one list.
- **One-key recording:** `Ctrl+Alt+R` starts and stops recording.

**Microphone and Realtek**

- **Microphone controls:** mic level, mute, boost, noise suppression, echo cancellation and default format.
- **Realtek controls:** front-panel popup, jack retasking and format options where the Realtek driver supports them.

**Desktop**

- **Tray quick panel:** EQ on/off, preset switcher, tone sliders, auto clip and record/pause from one click; left-click opens the panel, double-click opens the full window.
- **Layout that fits:** open Presets, Mixer and Recordings inside the main window or as separate windows; start with Windows, minimize to tray, or keep always on top.
- **Settings and readiness:** per-system checks for the APO, audio service and driver with one-click Repair, plus optional update checks from GitHub Releases.

## Screenshots

<p align="center">
  <img src="docs/screenshots/main-window.png" alt="LightAPO main window with preamp, bass controls, 31-band EQ, mixer button and recorder" width="49%">
  <img src="docs/screenshots/feature-mixer.png" alt="LightAPO per-app mixer with Spotify, Chrome and Discord, output meters and limiter" width="49%">
</p>
<p align="center">
  <img src="docs/screenshots/quick-panel.png" alt="LightAPO tray quick panel" width="30%">
</p>

## Installation

Download the latest `LightAPO-Setup.exe` from [GitHub Releases](https://github.com/LightSuite/LightAPO/releases/latest) and run it. This is an all-users install and Windows asks for elevation once.

Setup detects your playback devices, then lets you pick **All playback devices** or **Selected output device** as the injection target; the choice is saved. Data lives in `%ProgramData%\LightAPO` (legacy `LightEQ` data migrates). Uninstall from Settings > Apps.

## Usage

| To… | Do this |
|---|---|
| Open the quick panel | Left-click the tray icon. |
| Open the full window | Double-click the tray icon. |
| Save or discard EQ changes | Use the Save/Discard icons, which appear only while something differs from the saved preset. |
| Start or stop recording | Press `Ctrl+Alt+R`, or use record/pause in the app or tray panel. |
| Play or copy a recording | Pick it from the recent recordings list. |
| Switch presets on the fly | Use the preset switcher in the tray quick panel. |
| Attach the APO to a new device | Re-run Setup and choose **All playback devices** (needed for USB, Bluetooth or HDMI endpoints added after install). |
| Check the APO and driver state | Open **Settings** and use the readiness checks or **Repair**. |

## Building from source

Requires Visual Studio with **Desktop development with C++** (x64).

```powershell
.\scripts\build.bat              # full build: DLL, GUI, setup, test binaries
.\scripts\build.bat skip-tests   # iteration: DLL + GUI only, fast
.\scripts\release-local.ps1 -BackupDir <dir>   # build + test_engine + test_com + package + local install
```

To build, install, verify and launch the current production version locally:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\release-local-run.ps1
```

This closes the running app, runs the local release build and tests, packages the artifacts, installs the production build (showing UAC when needed), verifies the installed executable's SHA-256, and leaves the installed app running.

LightAPO's quiet installer restarts the Windows Audio service while updating the APO.


## Notes

- **Compatibility:** Windows 10 22H2 and Windows 11, x64.
- **Shared mode only:** exclusive-mode and ASIO streams bypass the APO (Windows behavior).
- **N/KN editions:** Windows N/KN needs the Media Feature Pack for MP3/MP4 recording.
- **Realtek:** Realtek pages need a compatible Realtek driver.
- **New endpoints:** devices added after install (USB, Bluetooth, HDMI) need a Setup re-run with **All playback devices** to attach the APO.
- **DEV sandbox:** `LightAPO-DEV.exe` or `--dev` uses isolated data, registry, mutex and titles, with hotkeys, LightLink, updates, elevation, recorder, mixer sessions and Realtek COM writes disabled. The APO DLL itself is always production.

## Contributing

Found a bug or have a suggestion? Open an issue on [GitHub Issues](https://github.com/LightSuite/LightAPO/issues).

## License

MIT License — see [LICENSE](LICENSE). Made by Daniel Khadour.

## Acknowledgements

Designed and built by Daniel Khadour. Part of the [LightSuite](https://github.com/LightSuite) family.
