---
name: lightapo-release
description: 'Prepare and publish a LightAPO release - bump version, build, test, package, update backup, install locally, commit, tag, push and publish GitHub release assets. Use when the user asks to prepare/publish a release or push a release tag. Plain compilation is not a release; use the engineering/UI workflow instead.'
---

# LightAPO Release

## Steps

1. **Bump version** in `src/common/app_version.h` only — `LIGHTAPO_VERSION_MAJOR/MINOR/PATCH`, `LIGHTAPO_VERSION_ANSI` (e.g. `"1.2.4"`), `LIGHTAPO_VERSION_WIDE` (e.g. `L"1.2.4"`) — and keep `src/setup/setup.manifest` in sync. GUI title, setup VERSIONINFO and uninstall registry version all consume the header.
2. **Build + test + package + local install**:
   ```powershell
   .\scripts\release-local.ps1 -BackupDir <backup-directory>
   ```
   Runs `scripts\build.bat`, `build\test_engine.exe`, `build\test_com.exe`; creates `LightAPO-v<version>-win64.zip`, `LightAPO-Setup.exe` and `.sha256` files in the backup directory (or `dist\` without `-BackupDir`); syncs source/docs/build into it; installs the exact build locally (accept UAC) and verifies the launched copy's hash matches `build\`. `-NoInstall` builds/packages without installing.
3. **Verify**: launched copy hash = `build\LightAPO.exe`; window title `LightAPO v<version>`; uninstaller version = `<version>`; `git status` shows only intended release changes.
4. **Commit, tag, publish** (only when explicitly requested):
   ```powershell
   git status --porcelain   # must list ONLY the intended release paths; stop and sort anything else out first
   git add src\common\app_version.h src\setup\setup.manifest   # plus any other intended release files, listed explicitly — never `git add -A`
   git commit -m "chore(release): v<version>"   # Conventional Commits, English, imperative, lowercase
   git tag v<version>
   git push origin main   # explicit release request authorizes the direct-to-main push (exception to the branch-first git rule)
   git push origin v<version>
   ```
   The tag triggers `.github/workflows/release.yml` (build, test, sign when secrets exist, attest, publish). It is idempotent: an existing release gets the workflow-built assets re-uploaded with `--clobber`. Prefer letting the workflow publish; if publishing locally first, use the same asset names so the workflow can replace them.
5. Confirm `git status` clean, the tag's Release workflow run succeeds, and assets exist (`gh release view v<version>`).

## Pitfalls (never soften)

| Pitfall | Rule |
|---|---|
| Rebuilding without reinstalling | Leaves the previous version on the user's machine — always release via `release-local.ps1` or rerun setup |
| Payload embedding | Setup embeds `install.ps1`/`uninstall.ps1`, bundled profiles and version resources at build time; `scripts\build.bat setup` compiles `setup.cpp` + `ui_text.cpp` + `setup.manifest` — edit/rebuild in the right order |
| Installer behavior | UI stays asInvoker and auto-continues after UAC via `--auto-install`/`--auto-uninstall` (elevated process shows Done directly, no second click). App launches unelevated only on the Finish click of a successful Done page — never from `perform_install`, never on Done X-close, never in `--quiet`/unattended. Injection target (`-Target all\|selected`) persists in `HKLM\SOFTWARE\LightAPO`; never make it decorative |
| Personal content | Never add personal presets to `resources\profiles` |
| Machine-specific data | Never put local user paths, backup drive paths or machine-specific directories in repo files or release notes |
