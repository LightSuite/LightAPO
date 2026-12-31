param([string]$Mode = 'full')

# Incremental MSVC build for LightAPO (invoked by scripts\build.bat after
# vcvars64). Each TU compiles once into build\obj\apo\; an object is rebuilt
# only when its .cpp or any header/script changed, and each binary is linked
# only when one of its inputs changed. Missing objects compile in parallel.
# Modes: full (default) | skip-tests (DLL+GUI) | setup (setup exe only).
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
$Build = Join-Path $Root 'build'
$objDir = Join-Path $Build 'obj\apo'
New-Item -ItemType Directory -Force -Path $objDir | Out-Null
$script:FullBuild = $true

# Newest mtime across all sources/headers of a group (coarse but safe header dep).
$script:HeaderStamp = [DateTime]::MinValue
foreach ($dir in 'src\common', 'src\gui', 'src\apo', 'src\setup') {
    if (Test-Path $dir) {
        foreach ($f in Get-ChildItem $dir -Recurse -File -Include *.h, *.hpp) {
            if ($f.LastWriteTime -gt $HeaderStamp) { $script:HeaderStamp = $f.LastWriteTime }
        }
    }
}
$script:ScriptStamp = (Get-Item $MyInvocation.MyCommand.Path).LastWriteTime

function Get-Obj([string]$name) { return Join-Path $objDir ($name + '.obj') }

function Test-Stale([string]$src, [string]$obj) {
    if (-not (Test-Path $obj)) { return $true }
    $ot = (Get-Item $obj).LastWriteTime
    $sp = Join-Path $Root $src
    if ((Test-Path $sp) -and ((Get-Item $sp).LastWriteTime -gt $ot)) { return $true }
    if ($script:HeaderStamp -gt $ot) { return $true }
    if ($script:ScriptStamp -gt $ot) { return $true }
    return $false
}

function Quote-Arg([string]$v) {
    if ($v -match '[\s"]') { return '"' + ($v -replace '"', '\"') + '"' }
    return $v
}

# Compile all stale TUs in parallel; returns the object paths (in input order).
function Compile-Objects([string[]]$files, [string[]]$commonFlags, [string]$label) {
    $objs = @()
    $jobs = @()
    $cores = [Math]::Min(8, [Math]::Max(1, [Environment]::ProcessorCount))
    $running = @()
    $rebuilt = 0
    foreach ($f in $files) {
        $name = ($f -replace '[\\/:\.]', '_')
        $obj = Get-Obj ($label + '_' + $name)
        $objs += $obj
        if (-not (Test-Stale $f $obj)) { continue }
        while ($running.Count -ge $cores) {
            $running = @($running | Where-Object { -not $_.Process.HasExited })
            if ($running.Count -ge $cores) { Start-Sleep -Milliseconds 20 }
        }
        Write-Host "  CL $f"
        $argList = @('/nologo', '/c') + $commonFlags + @(('/Fo' + (Quote-Arg $obj)), (Join-Path $Root $f))
        $psi = New-Object System.Diagnostics.ProcessStartInfo
        $psi.FileName = 'cl.exe'
        $psi.Arguments = (($argList | ForEach-Object { Quote-Arg $_ }) -join ' ')
        $psi.UseShellExecute = $false
        $psi.CreateNoWindow = $false
        $psi.WorkingDirectory = $Build
        $proc = [System.Diagnostics.Process]::Start($psi)
        $running += [PSCustomObject]@{ Process = $proc; Source = $f }
        $rebuilt++
    }
    $failed = @()
    foreach ($job in $running) {
        $job.Process.WaitForExit()
        if ($job.Process.ExitCode -ne 0) { $failed += $job.Source }
    }
    if ($failed.Count -gt 0) { throw "compile failed: $($failed -join ', ')" }
    Write-Host "$label`: $rebuilt recompiled, $($files.Count) total"
    return $objs
}

function Test-Link([string]$exe, [string[]]$inputs) {
    if (-not (Test-Path $exe)) { return $true }
    $t = (Get-Item $exe).LastWriteTime
    foreach ($i in $inputs) {
        if ((Test-Path $i) -and ((Get-Item $i).LastWriteTime -gt $t)) { return $true }
    }
    return $false
}

function Run([string]$exe, [string[]]$argList, [string]$wd = $Build) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $exe
    $psi.Arguments = (($argList | ForEach-Object { Quote-Arg $_ }) -join ' ')
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $false
    $psi.WorkingDirectory = $wd
    $p = [System.Diagnostics.Process]::Start($psi)
    $p.WaitForExit()
    if ($p.ExitCode -ne 0) { throw "$exe failed with exit code $($p.ExitCode)" }
}

function Assert-StaticRuntime([string[]]$paths) {
    $forbidden = '^(api-ms-win-crt-|vcruntime|msvcp|msvcr|ucrtbase|libwinpthread|libgcc|libstdc\+\+)'
    foreach ($p in $paths) {
        if (-not (Test-Path $p)) { continue }
        $out = & dumpbin.exe /nologo /dependents $p 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) { throw "dumpbin failed for $p" }
        foreach ($line in ($out -split "`r?`n")) {
            $t = $line.Trim()
            if ($t -match '(?i)^([\w\.\-\+]+\.dll)$') {
                $dll = $Matches[1]
                if ($dll -match $forbidden) {
                    throw "non-static runtime import ${dll} in $p"
                }
            }
        }
    }
    Write-Host 'STATIC_RUNTIME_OK'
}

$inc = @((('/I' + (Join-Path $Root 'src\common'))), ('/I' + (Join-Path $Root 'src\gui')), ('/I' + (Join-Path $Root 'src\apo')))
$guiFlags = @('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/MT', '/D_CRT_SECURE_NO_WARNINGS') + $inc
$renderFlags = @('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/std:c++17', '/MT', '/D_CRT_SECURE_NO_WARNINGS',
    '/DLIGHTAPO_TEST_RENDER') + $inc
$setupFlags = @('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/MT', '/D_CRT_SECURE_NO_WARNINGS') + $inc
$dllFlags = @('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/MT', '/D_CRT_SECURE_NO_WARNINGS', '/DLIGHTAPO_APO_BUILD') + $inc

function Build-ResourcesIfNeeded() {
    $res = Join-Path $Build 'LightAPO.res'
    $inputs = @('resources\LightAPO.rc', 'resources\LightAPO.manifest', 'resources\lightapo.ico', 'src\common\app_version.h')
    $stale = -not (Test-Path $res)
    if (-not $stale) {
        $t = (Get-Item $res).LastWriteTime
        foreach ($i in $inputs) { if ((Test-Path $i) -and ((Get-Item $i).LastWriteTime -gt $t)) { $stale = $true } }
    }
    if ($stale) {
        Write-Host '  RC resources\LightAPO.rc'
        Run 'rc.exe' @('/nologo', '/fo', $res, 'LightAPO.rc') (Join-Path $Root 'resources')
    }
    return $res
}

# ---- APO COM DLL + GUI ----
if ($Mode -ne 'setup') {
    $res = Build-ResourcesIfNeeded
    $dllObjs = Compile-Objects @('src\apo\LightAPO.cpp', 'src\apo\apo_engine.cpp',
        'src\apo\limiter.cpp', 'src\common\config_format.cpp') $dllFlags 'dll'
    $dllExe = Join-Path $Build 'LightAPO.dll'
    $def = Join-Path $Root 'src\apo\LightAPO.def'
    if (Test-Link $dllExe ($dllObjs + @($def))) {
        Write-Host '  LINK build\LightAPO.dll'
        Run 'link.exe' (@('/nologo', '/DLL', ('/DEF:' + $def), ('/OUT:' + $dllExe), ('/IMPLIB:' + (Join-Path $Build 'LightAPO.lib')), '/DEBUG',
            '/SUBSYSTEM:WINDOWS', '/MACHINE:X64', '/NODEFAULTLIB:atls.lib') + $dllObjs + @(
            'audiobaseprocessingobject.lib', 'audioeng.lib', 'audiomediatypecrt.lib',
            'legacy_stdio_definitions.lib', 'ole32.lib', 'oleaut32.lib', 'advapi32.lib',
            'uuid.lib', 'user32.lib'))
    }

    $guiFiles = @('src\gui\eq_gui.cpp', 'src\gui\presets_window.cpp', 'src\gui\presets_logic.cpp',
        'src\gui\diagnostics.cpp', 'src\gui\diagnostics_logic.cpp', 'src\gui\recordings_window.cpp',
        'src\gui\recording_player.cpp', 'src\gui\recorder_setup_window.cpp', 'src\gui\rtk_audio.cpp',
        'src\gui\audio_recorder.cpp', 'src\gui\mixer_sessions.cpp', 'src\gui\mixer_window.cpp',
        'src\gui\ui_text.cpp', 'src\gui\tray.cpp', 'src\gui\lightlink.cpp',
        'src\gui\themed_menu.cpp',
        'src\common\config_format.cpp', 'src\common\update_check.cpp', 'src\common\preset_utils.cpp')
    # Note: config_format.cpp is compiled twice with different flags (DLL vs GUI
    # set); both use the same object name only if flags match. Keep one object
    # per (file, flags) by suffixing GUI/config-format conflicts.
    $guiObjs = Compile-Objects $guiFiles $guiFlags 'gui'

    $guiExe = Join-Path $Build 'LightAPO.exe'
    if (Test-Link $guiExe ($guiObjs + @($res))) {
        Write-Host '  LINK build\LightAPO.exe'
        Run 'link.exe' (@('/nologo', ('/OUT:' + $guiExe), '/SUBSYSTEM:WINDOWS', '/MACHINE:X64') + $guiObjs + @($res, 'user32.lib', 'gdi32.lib', 'comctl32.lib', 'ole32.lib',
            'oleaut32.lib', 'uuid.lib', 'propsys.lib', 'shell32.lib', 'advapi32.lib', 'mfplat.lib',
            'mfreadwrite.lib', 'mf.lib', 'mfuuid.lib', 'winmm.lib', 'winhttp.lib', 'bcrypt.lib',
            'taskschd.lib', 'dwrite.lib', 'mmdevapi.lib'))
    }
    try { Copy-Item -LiteralPath $guiExe -Destination (Join-Path $Build 'LightAPO-DEV.exe') -Force -ErrorAction Stop }
    catch { Write-Host 'WARNING: could not refresh build\LightAPO-DEV.exe (locked by a running DEV instance?)' }
}

if ($Mode -eq 'setup') {
    # handled below
} elseif ($Mode -eq 'skip-tests') {
    Assert-StaticRuntime @((Join-Path $Build 'LightAPO.exe'), (Join-Path $Build 'LightAPO.dll'))
    Write-Host 'BUILD_OK'
    exit 0
}

if ($Mode -ne 'setup') {
    # test_engine (same objects as dll but without /DLIGHTAPO_APO_BUILD for
    # config_format: build a dedicated object set to keep flags exact).
    $teFiles = @('src\tests\test_engine.cpp', 'src\apo\apo_engine.cpp', 'src\apo\limiter.cpp',
        'src\common\config_format.cpp', 'src\common\update_check.cpp', 'src\common\preset_utils.cpp',
        'src\gui\presets_logic.cpp', 'src\gui\diagnostics_logic.cpp')
    $teObjs = Compile-Objects $teFiles (@('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/MT',
        '/D_CRT_SECURE_NO_WARNINGS') + $inc) 'test_engine'
    $teExe = Join-Path $Build 'test_engine.exe'
    if (Test-Link $teExe $teObjs) {
        Write-Host '  LINK build\test_engine.exe'
        Run 'link.exe' (@('/nologo', ('/OUT:' + $teExe), '/SUBSYSTEM:CONSOLE', '/MACHINE:X64') + $teObjs)
    }

    # test_com
    $tcFlags = @('/nologo', '/O2', '/Zi', '/FS', '/EHsc', '/W3', '/MT', '/D_CRT_SECURE_NO_WARNINGS',
        ('/I' + (Join-Path $Root 'src\common')))
    $tcObjs = Compile-Objects @('src\tests\test_com.cpp') $tcFlags 'test_com'
    $tcExe = Join-Path $Build 'test_com.exe'
    if (Test-Link $tcExe $tcObjs) {
        Write-Host '  LINK build\test_com.exe'
        Run 'link.exe' (@('/nologo', ('/OUT:' + $tcExe), '/DEBUG', '/SUBSYSTEM:CONSOLE', '/MACHINE:X64',
            '/NODEFAULTLIB:atls.lib') + $tcObjs + @('audiomediatypecrt.lib', 'ole32.lib', 'user32.lib'))
    }

    # test_render (renders + flows harness)
    $trFiles = @('src\tests\render_windows.cpp', 'src\gui\presets_logic.cpp', 'src\gui\diagnostics.cpp',
        'src\gui\diagnostics_logic.cpp', 'src\gui\recording_player.cpp', 'src\gui\rtk_audio.cpp',
        'src\gui\audio_recorder.cpp', 'src\gui\mixer_sessions.cpp', 'src\tests\render_mixer.cpp',
        'src\tests\render_setup.cpp', 'src\gui\ui_text.cpp', 'src\gui\tray.cpp', 'src\gui\lightlink.cpp',
        'src\gui\themed_menu.cpp',
        'src\common\config_format.cpp', 'src\common\update_check.cpp', 'src\common\preset_utils.cpp')
    $trObjs = Compile-Objects $trFiles $renderFlags 'test_render'
    $trExe = Join-Path $Build 'test_render.exe'
    if (Test-Link $trExe ($trObjs + @($res))) {
        Write-Host '  LINK build\test_render.exe'
        Run 'link.exe' (@('/nologo', ('/OUT:' + $trExe), '/SUBSYSTEM:CONSOLE', '/MACHINE:X64') + $trObjs + @(
            $res, 'user32.lib', 'gdi32.lib', 'comctl32.lib', 'ole32.lib', 'oleaut32.lib', 'uuid.lib',
            'propsys.lib', 'shell32.lib', 'advapi32.lib', 'mfplat.lib', 'mfreadwrite.lib', 'mf.lib',
            'mfuuid.lib', 'winmm.lib', 'winhttp.lib', 'bcrypt.lib', 'taskschd.lib', 'dwrite.lib',
            'mmdevapi.lib', 'gdiplus.lib', 'version.lib'))
    }
}

# ---- setup exe (setup mode or full) ----
if ($Mode -eq 'full' -or $Mode -eq 'setup') {
    $sres = Join-Path $Build 'LightAPO-Setup.res'
    $sresInputs = @('src\setup\setup.rc', 'src\setup\setup.manifest', 'src\common\app_version.h',
        'resources\lightapo.ico', 'resources\default_config.txt', 'scripts\install.ps1',
        'scripts\uninstall.ps1', (Join-Path $Build 'LightAPO.exe'), (Join-Path $Build 'LightAPO.dll'))
    $stale = -not (Test-Path $sres)
    if (-not $stale) {
        $t = (Get-Item $sres).LastWriteTime
        foreach ($i in $sresInputs) { if ((Test-Path $i) -and ((Get-Item $i).LastWriteTime -gt $t)) { $stale = $true } }
    }
    if ($stale) {
        Write-Host '  RC src\setup\setup.rc'
        Run 'rc.exe' @('/nologo', '/fo', $sres, 'src\setup\setup.rc') $Root
    }
    $suFiles = @('src\setup\setup.cpp', 'src\gui\ui_text.cpp')
    $suObjs = Compile-Objects $suFiles $setupFlags 'setup'
    $suExe = Join-Path $Build 'LightAPO-Setup.exe'
    if (Test-Link $suExe ($suObjs + @($sres))) {
        Write-Host '  LINK build\LightAPO-Setup.exe'
        Run 'link.exe' (@('/nologo', ('/OUT:' + $suExe), '/DEPENDENTLOADFLAG:0x800', '/SUBSYSTEM:WINDOWS',
            '/MACHINE:X64') + $suObjs + @($sres, 'user32.lib', 'gdi32.lib', 'shell32.lib', 'advapi32.lib',
            'ole32.lib', 'gdiplus.lib', 'dwrite.lib'))
    }
}

Assert-StaticRuntime @((Join-Path $Build 'LightAPO.exe'), (Join-Path $Build 'LightAPO.dll'),
    (Join-Path $Build 'LightAPO-Setup.exe'), (Join-Path $Build 'test_engine.exe'),
    (Join-Path $Build 'test_com.exe'), (Join-Path $Build 'test_render.exe'))
Write-Host 'BUILD_OK'
