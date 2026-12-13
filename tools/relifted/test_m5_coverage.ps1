param(
    [string]$RunDir = 'D:\ReLifted\MostWanted-local\build\run-eu-clean2',
    [string]$IsoPath = '',
    [string]$SeedSaveDir = '',
    [string]$LogDir = 'D:\ReLifted\MostWanted-local\logs',
    [string]$ProfileRoot = 'D:\ReLifted\MostWanted-local\profiles\m5_coverage'
)

$ErrorActionPreference = 'Stop'
$env:TEMP = 'D:\ReLifted\MostWanted-local\tmp'
$env:TMP  = $env:TEMP

if (-not $IsoPath) {
    $cfgPath = 'D:\ReLifted\MostWanted-local\config.local.json'
    if (Test-Path -LiteralPath $cfgPath) {
        $cfg = Get-Content -LiteralPath $cfgPath -Raw -Encoding UTF8 | ConvertFrom-Json
        $IsoPath = $cfg.iso_path
    }
}
if (-not $IsoPath -or -not (Test-Path -LiteralPath $IsoPath)) {
    throw 'ISO path not found. Pass -IsoPath or configure D:\ReLifted\MostWanted-local\config.local.json.'
}

$exe = Join-Path $RunDir 'nfsmw.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Missing executable: $exe" }

New-Item -ItemType Directory -Path $LogDir -Force | Out-Null
New-Item -ItemType Directory -Path $ProfileRoot -Force | Out-Null

function Stop-GameClean([System.Diagnostics.Process]$Proc) {
    if ($null -eq $Proc) { return $false }
    $alive = -not $Proc.HasExited
    if ($alive) {
        $Proc.CloseMainWindow() | Out-Null
        if (-not $Proc.WaitForExit(5000)) {
            Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
            $Proc.WaitForExit(3000) | Out-Null
        }
    }
    return $alive
}

$results = [ordered]@{}

# --- M5.1: Career Free Roam + Save Reload + In-Race Overlay Context Detection ---
Write-Output '=== M5.1: Career Free Roam + Save Reload + Overlay Context ==='
$ud1 = Join-Path $ProfileRoot 'career_ud'
$bk1 = Join-Path $ProfileRoot 'career_bk'
$log1 = Join-Path $LogDir 'm5_1_career_overlay.log'
if (Test-Path -LiteralPath $ud1) { Remove-Item -LiteralPath $ud1 -Recurse -Force }
if (Test-Path -LiteralPath $bk1) { Remove-Item -LiteralPath $bk1 -Recurse -Force }
if (Test-Path -LiteralPath $log1) { Remove-Item -LiteralPath $log1 -Force }
New-Item -ItemType Directory -Path $bk1 -Force | Out-Null

$hasSeedSave = $SeedSaveDir -and (Test-Path -LiteralPath $SeedSaveDir)
if ($hasSeedSave) {
    Copy-Item -LiteralPath $SeedSaveDir -Destination $ud1 -Recurse -Force
} else {
    New-Item -ItemType Directory -Path $ud1 -Force | Out-Null
}

# Enter Career Free Roam -> drive -> Pause -> Resume -> World Map (D-Pad Left) -> Close
$btns1 = '6:start,10:start,14:start,19:a,24:a,29:a,34:a,39:a,45:b,49:start,53:b,57:izquierda,60:b'
$p1 = Start-Process -FilePath $exe -ArgumentList @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--user_data_root=`"$ud1`"",
    "--content_backup_root=`"$bk1`"",
    '--nfsmw_resolucion_interna=1280x720',
    '--nfsmw_limite_fps=30',
    "--nfsmw_prueba_botones=$btns1",
    "--log_file=`"$log1`"",
    '--log_level=info'
) -WorkingDirectory $RunDir -PassThru

Start-Sleep -Seconds 65
$alive1 = Stop-GameClean $p1
$txt1 = if (Test-Path -LiteralPath $log1) { Get-Content -LiteralPath $log1 -Raw -Encoding UTF8 } else { '' }
$reachedRace1 = $txt1 -match '\[entrada\] contexto=conduccion \(estado=6'
$overlayDetected1 = $txt1 -match '\[entrada\] contexto=menu \(estado=6, overlay=''.+''\)'
$saveVerified1 = (-not $hasSeedSave) -or ($txt1 -match 'copia atomica verificada')
$audioOk1 = $txt1 -match 'voz del servidor de audio arrancada: resultado 0x00000000'
$wmvDecoded1 = $txt1 -match 'WMV3 fin de .*: \d+ fotogramas, \d+ con FFmpeg, 0 rechazados'
$noFatal1 = -not ($txt1 -match '\[FATAL\]|\[critical\]|VK_ERROR_DEVICE_LOST')
$pass1 = $alive1 -and $audioOk1 -and $wmvDecoded1 -and $noFatal1 -and $saveVerified1 -and ((-not $hasSeedSave) -or ($reachedRace1 -and $overlayDetected1))
$results['M5_1_career_and_overlays'] = [ordered]@{
    pass = $pass1; alive = $alive1; seed_save_used = $hasSeedSave;
    reached_state6 = $reachedRace1; overlay_menu_detected = $overlayDetected1;
    atomic_save_verified = $saveVerified1; wmv3_clean = $wmvDecoded1; audio_ok = $audioOk1; no_fatal = $noFatal1
}
Write-Output ("  M5.1 pass={0} state6={1} overlay={2} save={3} wmv3={4}" -f $pass1,$reachedRace1,$overlayDetected1,$saveVerified1,$wmvDecoded1)

# --- M5.2: Quick Race + AI Driving + Y Button (#42) + Audio/Video Continuity ---
Write-Output '=== M5.2: Quick Race + AI Driving + Y Button (#42) + Audio/Video ==='
$ud2 = Join-Path $ProfileRoot 'quickrace_ud'
$bk2 = Join-Path $ProfileRoot 'quickrace_bk'
$log2 = Join-Path $LogDir 'm5_2_quickrace_ai.log'
if (Test-Path -LiteralPath $ud2) { Remove-Item -LiteralPath $ud2 -Recurse -Force }
if (Test-Path -LiteralPath $bk2) { Remove-Item -LiteralPath $bk2 -Recurse -Force }
if (Test-Path -LiteralPath $log2) { Remove-Item -LiteralPath $log2 -Force }
New-Item -ItemType Directory -Path $bk2 -Force | Out-Null
if ($hasSeedSave) {
    Copy-Item -LiteralPath $SeedSaveDir -Destination $ud2 -Recurse -Force
} else {
    New-Item -ItemType Directory -Path $ud2 -Force | Out-Null
}

# Navigate Main Menu -> Down to Quick Race -> Select -> Race with AI -> Press Y (look back/restart check) -> Pause -> Resume
$btns2 = '6:start,10:start,14:start,19:a,24:palanca_abajo,27:a,31:a,35:a,39:a,43:a,52:y,56:start,59:b'
$p2 = Start-Process -FilePath $exe -ArgumentList @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--user_data_root=`"$ud2`"",
    "--content_backup_root=`"$bk2`"",
    '--nfsmw_resolucion_interna=1920x1080',
    '--nfsmw_limite_fps=60',
    "--nfsmw_prueba_botones=$btns2",
    '--nfsmw_prueba_ia_conduce=true',
    "--log_file=`"$log2`"",
    '--log_level=info'
) -WorkingDirectory $RunDir -PassThru

Start-Sleep -Seconds 64
$alive2 = Stop-GameClean $p2
$txt2 = if (Test-Path -LiteralPath $log2) { Get-Content -LiteralPath $log2 -Raw -Encoding UTF8 } else { '' }
$vk2 = $txt2 -match 'Vulkan 1\.1 renderer'
$audio2 = $txt2 -match 'SDL en 10 s: \d+ tramas con datos y 0 de silencio por falta de tramas'
$yPressed2 = $txt2 -match 'mando del guion: y pulsado'
$noFatal2 = -not ($txt2 -match '\[FATAL\]|\[critical\]|VK_ERROR_DEVICE_LOST')
$pass2 = $alive2 -and $vk2 -and $audio2 -and $yPressed2 -and $noFatal2
$results['M5_2_quickrace_audio_video_y'] = [ordered]@{
    pass = $pass2; alive = $alive2; vulkan = $vk2; zero_audio_underruns = $audio2;
    y_input_verified = $yPressed2; no_fatal = $noFatal2
}
Write-Output ("  M5.2 pass={0} vk={1} audio_zero_underrun={2} y_input={3}" -f $pass2,$vk2,$audio2,$yPressed2)

# --- M5.3: Multi-Device Input + Clean Reboot + Zero Network Calls ---
Write-Output '=== M5.3: Multi-Device Input + Clean Reboot + Offline Isolation ==='
$log3 = Join-Path $LogDir 'm5_3_input_offline.log'
if (Test-Path -LiteralPath $log3) { Remove-Item -LiteralPath $log3 -Force }
$p3 = Start-Process -FilePath $exe -ArgumentList @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--user_data_root=`"$ud1`"",
    "--content_backup_root=`"$bk1`"",
    '--mnk_mode=true',
    '--nfsmw_resolucion_interna=1280x720',
    '--nfsmw_limite_fps=30',
    '--nfsmw_prueba_botones=8:start,12:a',
    "--log_file=`"$log3`"",
    '--log_level=info'
) -WorkingDirectory $RunDir -PassThru

Start-Sleep -Seconds 18
$netConns = @(Get-NetTCPConnection -OwningProcess $p3.Id -ErrorAction SilentlyContinue)
$udpEnds  = @(Get-NetUDPEndpoint -OwningProcess $p3.Id -ErrorAction SilentlyContinue)
$alive3 = Stop-GameClean $p3
$txt3 = if (Test-Path -LiteralPath $log3) { Get-Content -LiteralPath $log3 -Raw -Encoding UTF8 } else { '' }
$stable3 = $txt3 -match 'arranque confirmado estable'
$noFatal3 = -not ($txt3 -match '\[FATAL\]|\[critical\]|VK_ERROR_DEVICE_LOST')
$zeroNet3 = ($netConns.Count -eq 0) -and ($udpEnds.Count -eq 0)
$pass3 = $alive3 -and $stable3 -and $noFatal3 -and $zeroNet3
$results['M5_3_input_and_offline'] = [ordered]@{
    pass = $pass3; alive = $alive3; stable = $stable3;
    tcp_connections = $netConns.Count; udp_endpoints = $udpEnds.Count; no_fatal = $noFatal3
}
Write-Output ("  M5.3 pass={0} stable={1} tcp={2} udp={3}" -f $pass3,$stable3,$netConns.Count,$udpEnds.Count)

$allPassed = ($results.Values | Where-Object { -not $_.pass }).Count -eq 0
$report = [ordered]@{
    timestamp = (Get-Date).ToString('o')
    edition = 'eu'
    all_passed = $allPassed
    tests = $results
}
$reportPath = Join-Path $LogDir 'm5_coverage_report.json'
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $reportPath -Encoding UTF8
Write-Output ("M5 Coverage Suite complete: all_passed={0} -> {1}" -f $allPassed,$reportPath)
if (-not $allPassed) { exit 1 }
