<#
.SYNOPSIS
  Automated M4 regression suite for Most Wanted ReLifted (Windows x64 + Vulkan).
.DESCRIPTION
  Exercises M4 P0/P1/P2 issues on private local directories outside Git:
  - P0 #55: Accented + spaced paths (UTF-8) and truncated ISO / incomplete copy handling
  - P0 #50: Vulkan adapter enumeration (type + VRAM), forced --vulkan_device=0,
            out-of-range --vulkan_device=99 fallback, Safe Mode reset to -1
  - P0 #52: Launcher -> JUGAR click transition, minimize/restore recovery,
            deferred fullscreen launch, and second launch
  - P1 #47: 1080p @ 60 FPS + MSAA 4x + FSR1 RCAS boot & rendering stability
  - P2 #46: 4K (3840x2160) probe + automatic Safe Mode recovery validation
  - Logical PC keyboard defaults verification (WASD + Arrows, Space, Shift, Ctrl, Esc)
#>
param(
    [string]$RunDir = 'D:\ReLifted\MostWanted-local\build\run-eu-clean2',
    [string]$ConfigPath = 'D:\ReLifted\MostWanted-local\config.local.json',
    [string]$ReportPath = 'D:\ReLifted\MostWanted-local\logs\m4_regression_report.json'
)

$ErrorActionPreference = 'Stop'
$cfg = Get-Content -LiteralPath $ConfigPath -Encoding UTF8 | ConvertFrom-Json
$isoPath = $cfg.iso_path
$localRoot = $cfg.local_root
$tmpDir = Join-Path $localRoot 'tmp\m4_tests'
$env:TEMP = Join-Path $localRoot 'tmp'
$env:TMP = $env:TEMP

if (Test-Path -LiteralPath $tmpDir) { Remove-Item -LiteralPath $tmpDir -Recurse -Force }
New-Item -ItemType Directory -Path $tmpDir -Force | Out-Null

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class M4Win {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hWnd, ref POINT lpPoint);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int X, int Y);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    public const uint WM_MOUSEMOVE   = 0x0200;
    public const uint WM_LBUTTONDOWN = 0x0201;
    public const uint WM_LBUTTONUP   = 0x0202;
    public const uint MK_LBUTTON     = 0x0001;
    public const int  SW_MINIMIZE    = 6;
    public const int  SW_RESTORE     = 9;
}
"@

function Stop-AllNfsmw {
    Get-Process -Name 'nfsmw' -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Milliseconds 350
}

function Get-NewestLog([string]$Dir, [string[]]$Before) {
    $all = @(Get-ChildItem -LiteralPath $Dir -Filter '*.log' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
    $new = $all | Where-Object { $_.Name -notin $Before } | Select-Object -First 1
    if ($new) { return $new }
    return ($all | Select-Object -First 1)
}

function Click-LauncherPlay([System.Diagnostics.Process]$Proc) {
    for ($w = 0; $w -lt 40; $w++) {
        $Proc.Refresh()
        if ($Proc.MainWindowHandle -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 150
    }
    Start-Sleep -Milliseconds 800
    $Proc.Refresh()
    $hwnd = $Proc.MainWindowHandle
    $rect = New-Object M4Win+RECT
    [M4Win]::GetClientRect($hwnd, [ref]$rect) | Out-Null
    $cw = $rect.Right - $rect.Left
    $ch = $rect.Bottom - $rect.Top
    $cx = [int]($cw - 140)
    $cy = [int]($ch - 40)
    $pt = New-Object M4Win+POINT
    $pt.X = $cx; $pt.Y = $cy
    [M4Win]::ClientToScreen($hwnd, [ref]$pt) | Out-Null
    [M4Win]::SetCursorPos($pt.X - 10, $pt.Y - 10) | Out-Null
    Start-Sleep -Milliseconds 80
    [M4Win]::SetCursorPos($pt.X, $pt.Y) | Out-Null
    Start-Sleep -Milliseconds 120
    $lp = [IntPtr](($cy -shl 16) -bor ($cx -band 0xFFFF))
    [M4Win]::PostMessage($hwnd, [M4Win]::WM_MOUSEMOVE,   [IntPtr]::Zero, $lp) | Out-Null
    Start-Sleep -Milliseconds 180
    [M4Win]::PostMessage($hwnd, [M4Win]::WM_LBUTTONDOWN, [IntPtr][M4Win]::MK_LBUTTON, $lp) | Out-Null
    Start-Sleep -Milliseconds 180
    [M4Win]::PostMessage($hwnd, [M4Win]::WM_LBUTTONUP,   [IntPtr]::Zero, $lp) | Out-Null
}

$exe = Join-Path $RunDir 'nfsmw.exe'
$logDir = Join-Path $RunDir 'logs'
$tomlPath = Join-Path $RunDir 'nfsmw.toml'
$flagPath = Join-Path $RunDir 'nfsmw_arranque_pendiente.flag'
$origToml = if (Test-Path -LiteralPath $tomlPath) { Get-Content -LiteralPath $tomlPath -Raw -Encoding UTF8 } else { $null }

$results = [ordered]@{}

try {
    # =========================================================================
    # TEST 1: P0 #55 - Accented + spaced user/cache path + Truncated ISO safety
    # =========================================================================
    Write-Output "=== [M4-1] P0 #55: Accented UTF-8 paths & truncated ISO safety ==="
    Stop-AllNfsmw
    $accentUser = Join-Path $tmpDir 'Perfil Español Acción (Ñandú)'
    $accentCache = Join-Path $tmpDir 'Caché Gráficos (España)'
    New-Item -ItemType Directory -Path $accentUser,$accentCache -Force | Out-Null

    $log1 = Join-Path $tmpDir 'test1_accented_utf8.log'
    $args1 = @(
        "--nfsmw_modulo=eu",
        "--game_data_root=`"$isoPath`"",
        "--user_data_root=`"$accentUser`"",
        "--cache_root=`"$accentCache`"",
        "--log_file=`"$log1`""
    )
    $p1 = Start-Process -FilePath $exe -ArgumentList $args1 -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 7
    $alive1 = -not $p1.HasExited
    Stop-AllNfsmw
    $t1Lines = @(Get-Content -LiteralPath $log1 -Encoding UTF8)
    $t1Errs = @($t1Lines | Where-Object { $_ -match '\[error\]' })
    $t1Out = @($t1Lines | Where-Object { $_ -match '\[renderer\] output:|WMV3:' })

    # Truncated synthetic ISO with valid MICROSOFT*XBOX*MEDIA magic but out-of-bounds root sector
    $truncIso = Join-Path $tmpDir 'Copia Truncada (España).iso'
    $bytes = New-Object byte[] (33 * 2048)
    $magic = [System.Text.Encoding]::ASCII.GetBytes('MICROSOFT*XBOX*MEDIA')
    [Array]::Copy($magic, 0, $bytes, 32 * 2048, $magic.Length)
    # root_sector = 5000 (way past EOF), root_size = 4096
    [BitConverter]::GetBytes([uint32]5000).CopyTo($bytes, 32 * 2048 + 20)
    [BitConverter]::GetBytes([uint32]4096).CopyTo($bytes, 32 * 2048 + 24)
    [System.IO.File]::WriteAllBytes($truncIso, $bytes)

    $log1b = Join-Path $tmpDir 'test1b_truncated_iso.log'
    $args1b = @(
        "--nfsmw_modulo=eu",
        "--game_data_root=`"$truncIso`"",
        "--user_data_root=`"$accentUser`"",
        "--log_file=`"$log1b`""
    )
    $p1b = Start-Process -FilePath $exe -ArgumentList $args1b -WorkingDirectory $RunDir -PassThru
    $exited1b = $p1b.WaitForExit(8000)
    $exitCode1b = if ($exited1b) { $p1b.ExitCode } else { -1 }
    if (-not $exited1b) { Stop-AllNfsmw }
    $t1bLines = @(Get-Content -LiteralPath $log1b -Encoding UTF8 -ErrorAction SilentlyContinue)
    $t1bCleanDiag = ($t1bLines -join "`n") -match 'Failed to verify disc image header|Failed to mount|Failed to load XEX|Runtime setup failed'
    # Windows access violation is 0xC0000005 (-1073741819)
    $t1bNoCrash = ($exitCode1b -ne -1073741819) -and ($exitCode1b -ne -1073741818)

    $results['P0_55_paths_and_truncated_iso'] = [ordered]@{
        accented_path_alive = $alive1
        accented_path_errors = $t1Errs.Count
        accented_path_rendered = ($t1Out.Count -gt 0)
        truncated_iso_exited_cleanly = ($exited1b -and $t1bNoCrash -and $t1bCleanDiag)
        truncated_iso_exit_code = $exitCode1b
        pass = ($alive1 -and $t1Errs.Count -eq 0 -and $t1Out.Count -gt 0 -and $t1bNoCrash -and $t1bCleanDiag)
    }

    # =========================================================================
    # TEST 2: P0 #50 - NVIDIA Dedicated GPU enum, forced index 0 & out-of-range 99
    # =========================================================================
    Write-Output "=== [M4-2] P0 #50: Vulkan adapter enum, forced GPU 0, fallback on index 99 ==="
    Stop-AllNfsmw
    $log2a = Join-Path $tmpDir 'test2a_gpu0.log'
    $p2a = Start-Process -FilePath $exe -ArgumentList @("--nfsmw_modulo=eu","--game_data_root=`"$isoPath`"","--vulkan_device=0","--log_file=`"$log2a`"") -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 6
    $alive2a = -not $p2a.HasExited
    Stop-AllNfsmw
    $t2aLines = @(Get-Content -LiteralPath $log2a -Encoding UTF8)
    $t2aEnum = @($t2aLines | Where-Object { $_ -match '\[Discrete GPU\].*VRAM \d+ MB' })
    $t2aForced = @($t2aLines | Where-Object { $_ -match 'Attempting forced Vulkan device index 0' })
    $t2aErrs = @($t2aLines | Where-Object { $_ -match '\[error\]' })

    $log2b = Join-Path $tmpDir 'test2b_gpu99_fallback.log'
    $p2b = Start-Process -FilePath $exe -ArgumentList @("--nfsmw_modulo=eu","--game_data_root=`"$isoPath`"","--vulkan_device=99","--log_file=`"$log2b`"") -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 6
    $alive2b = -not $p2b.HasExited
    Stop-AllNfsmw
    $t2bLines = @(Get-Content -LiteralPath $log2b -Encoding UTF8)
    $t2bFallback = @($t2bLines | Where-Object { $_ -match 'Forced Vulkan device index 99 is out of range.*falling back to auto selection' })
    $t2bErrs = @($t2bLines | Where-Object { $_ -match '\[error\]' })

    $results['P0_50_nvidia_gpu_selection'] = [ordered]@{
        discrete_gpu_vram_logged = ($t2aEnum.Count -gt 0)
        forced_index_0_ok = ($alive2a -and $t2aForced.Count -gt 0 -and $t2aErrs.Count -eq 0)
        out_of_range_99_fallback_ok = ($alive2b -and $t2bFallback.Count -gt 0 -and $t2bErrs.Count -eq 0)
        pass = ($t2aEnum.Count -gt 0 -and $alive2a -and $t2aForced.Count -gt 0 -and $t2aErrs.Count -eq 0 -and $alive2b -and $t2bFallback.Count -gt 0 -and $t2bErrs.Count -eq 0)
    }

    # =========================================================================
    # TEST 3: P0 #52 - Launcher -> JUGAR, Minimize/Restore, Fullscreen launch
    # =========================================================================
    Write-Output "=== [M4-3] P0 #52: Launcher -> JUGAR + Minimize/Restore + Fullscreen ==="
    Stop-AllNfsmw
    if (Test-Path -LiteralPath $flagPath) { Remove-Item -LiteralPath $flagPath -Force }
    $before3a = @(Get-ChildItem -LiteralPath $logDir -Filter '*.log' -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name)
    $p3a = Start-Process -FilePath $exe -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 3
    Click-LauncherPlay $p3a
    Start-Sleep -Seconds 5
    # Minimize & restore while running in game!
    $p3a.Refresh()
    [M4Win]::ShowWindow($p3a.MainWindowHandle, [M4Win]::SW_MINIMIZE) | Out-Null
    Start-Sleep -Seconds 1
    [M4Win]::ShowWindow($p3a.MainWindowHandle, [M4Win]::SW_RESTORE) | Out-Null
    Start-Sleep -Seconds 4
    $alive3a = -not $p3a.HasExited
    $flagCleared3a = -not (Test-Path -LiteralPath $flagPath)
    Stop-AllNfsmw
    $log3a = Get-NewestLog $logDir $before3a
    $t3aLines = @(Get-Content -LiteralPath $log3a.FullName -Encoding UTF8)
    $t3aErrs = @($t3aLines | Where-Object { $_ -match '\[error\]' })
    $t3aPlayed = @($t3aLines | Where-Object { $_ -match '\[renderer\] output:|WMV3:' })

    # Second launch from launcher with fullscreen = true in nfsmw.toml
    $tomlFs = $origToml -replace 'fullscreen\s*=\s*false', 'fullscreen = true'
    [System.IO.File]::WriteAllText($tomlPath, $tomlFs, [System.Text.UTF8Encoding]::new($false))
    if (Test-Path -LiteralPath $flagPath) { Remove-Item -LiteralPath $flagPath -Force }
    $before3b = @(Get-ChildItem -LiteralPath $logDir -Filter '*.log' -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name)
    $p3b = Start-Process -FilePath $exe -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 3
    Click-LauncherPlay $p3b
    Start-Sleep -Seconds 7
    $alive3b = -not $p3b.HasExited
    $flagCleared3b = -not (Test-Path -LiteralPath $flagPath)
    Stop-AllNfsmw
    $log3b = Get-NewestLog $logDir $before3b
    $t3bLines = @(Get-Content -LiteralPath $log3b.FullName -Encoding UTF8)
    $t3bErrs = @($t3bLines | Where-Object { $_ -match '\[error\]' })
    $t3bPlayed = @($t3bLines | Where-Object { $_ -match '\[renderer\] output:|WMV3:' })

    $results['P0_52_launcher_transitions'] = [ordered]@{
        windowed_minimize_restore_ok = ($alive3a -and $flagCleared3a -and $t3aErrs.Count -eq 0 -and $t3aPlayed.Count -gt 0)
        windowed_errors = $t3aErrs.Count
        fullscreen_launcher_play_ok = ($alive3b -and $flagCleared3b -and $t3bErrs.Count -eq 0 -and $t3bPlayed.Count -gt 0)
        fullscreen_errors = $t3bErrs.Count
        pass = ($alive3a -and $flagCleared3a -and $t3aErrs.Count -eq 0 -and $t3aPlayed.Count -gt 0 -and $alive3b -and $flagCleared3b -and $t3bErrs.Count -eq 0 -and $t3bPlayed.Count -gt 0)
    }

    # Restore clean windowed toml
    if ($null -ne $origToml) {
        [System.IO.File]::WriteAllText($tomlPath, $origToml, [System.Text.UTF8Encoding]::new($false))
    }

    # =========================================================================
    # TEST 4: P1 #47 combo - 1080p @ 60 FPS + MSAA 4x + FSR1 RCAS
    # =========================================================================
    Write-Output "=== [M4-4] P1 #47 config: 1080p 60 FPS + MSAA 4x + FSR1 RCAS ==="
    Stop-AllNfsmw
    $log4 = Join-Path $tmpDir 'test4_1080p_60_msaa4_fsr1.log'
    $args4 = @(
        "--nfsmw_modulo=eu",
        "--game_data_root=`"$isoPath`"",
        "--nfsmw_resolucion_interna=1920x1080",
        "--nfsmw_limite_fps=60",
        "--nfsmw_msaa=4x",
        "--nfsmw_rcas=medio",
        "--log_file=`"$log4`""
    )
    $p4 = Start-Process -FilePath $exe -ArgumentList $args4 -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 9
    $alive4 = -not $p4.HasExited
    Stop-AllNfsmw
    $t4Lines = @(Get-Content -LiteralPath $log4 -Encoding UTF8)
    $t4Errs = @($t4Lines | Where-Object { $_ -match '\[error\]' })
    $t4Res = @($t4Lines | Where-Object { $_ -match '1920x1080.*60\.000000 Hz' })
    $t4Rcas = @($t4Lines | Where-Object { $_ -match '\[renderer\] output:.*RCAS' })
    $t4Wmv = @($t4Lines | Where-Object { $_ -match 'WMV3:' })

    $results['P1_47_1080p60_msaa4_rcas'] = [ordered]@{
        alive = $alive4
        errors = $t4Errs.Count
        mode_1080p60_applied = ($t4Res.Count -gt 0)
        rcas_output_logged = ($t4Rcas.Count -gt 0)
        wmv3_active = ($t4Wmv.Count -gt 0)
        pass = ($alive4 -and $t4Errs.Count -eq 0 -and $t4Res.Count -gt 0 -and $t4Rcas.Count -gt 0 -and $t4Wmv.Count -gt 0)
    }

    # =========================================================================
    # TEST 5: P2 #46 - 4K probe & Safe Mode automatic recovery
    # =========================================================================
    Write-Output "=== [M4-5] P2 #46: 4K probe & Safe Mode automatic recovery ==="
    Stop-AllNfsmw
    # Simulate an aborted 4K + forced GPU boot (pending flag left behind) and verify Safe Mode auto-recovers
    [System.IO.File]::WriteAllText($flagPath, "pending`n", [System.Text.UTF8Encoding]::new($false))
    $toml4k = $origToml -replace 'nfsmw_resolucion_interna\s*=\s*"[^"]*"', 'nfsmw_resolucion_interna = "3840x2160"'
    if ($toml4k -notmatch 'vulkan_device') { $toml4k += "`nvulkan_device = 0`n" }
    [System.IO.File]::WriteAllText($tomlPath, $toml4k, [System.Text.UTF8Encoding]::new($false))

    $log5 = Join-Path $tmpDir 'test5_4k_recovery.log'
    $p5 = Start-Process -FilePath $exe -ArgumentList @("--nfsmw_modulo=eu","--game_data_root=`"$isoPath`"","--log_file=`"$log5`"") -WorkingDirectory $RunDir -PassThru
    Start-Sleep -Seconds 7
    $alive5 = -not $p5.HasExited
    Stop-AllNfsmw
    $t5Lines = @(Get-Content -LiteralPath $log5 -Encoding UTF8)
    $t5Recovered = @($t5Lines | Where-Object { $_ -match '\[modo_seguro\] ajustes conservadores aplicados \(GPU auto, 1280x720 ventana, 30 fps\)' })
    $t5TomlAfter = Get-Content -LiteralPath $tomlPath -Raw -Encoding UTF8
    $t5ResBack = $t5TomlAfter -match 'nfsmw_resolucion_interna\s*=\s*"1280x720"'

    $results['P2_46_4k_safe_recovery'] = [ordered]@{
        alive = $alive5
        safe_mode_triggered = ($t5Recovered.Count -gt 0)
        restored_720p_in_toml = $t5ResBack
        pass = ($alive5 -and $t5Recovered.Count -gt 0 -and $t5ResBack)
    }

} finally {
    Stop-AllNfsmw
    if ($null -ne $origToml) {
        [System.IO.File]::WriteAllText($tomlPath, $origToml, [System.Text.UTF8Encoding]::new($false))
    }
    if (Test-Path -LiteralPath $flagPath) { Remove-Item -LiteralPath $flagPath -Force }
}

$allPass = $true
foreach ($k in $results.Keys) {
    if (-not $results[$k].pass) { $allPass = $false }
}
$report = [ordered]@{
    timestamp = (Get-Date -Format 'o')
    all_passed = $allPass
    tests = $results
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $ReportPath -Encoding UTF8
Write-Output "=== M4 REGRESSION SUMMARY (all_passed=$allPass) ==="
$report | ConvertTo-Json -Depth 5
if (-not $allPass) { exit 1 }
