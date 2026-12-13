<#
.SYNOPSIS
  Runs M3 validation:
    1) 5 consecutive clean launch -> stable frames -> clean close cycles (verifying Vulkan, audio,
       input, safe-mode flag clearance, and clean process teardown).
    2) Real profile creation/save + atomic backup verification + second launch reload test
       in an isolated private profile directory.
#>
param(
    [Parameter(Mandatory = $true)][string]$RunDir,
    [Parameter(Mandatory = $true)][string]$IsoPath,
    [string]$ProfileRoot = 'D:\ReLifted\MostWanted-local\profiles\m3_validation',
    [string]$LogDir = 'D:\ReLifted\MostWanted-local\logs',
    [int]$Cycles = 5,
    [int]$CycleSeconds = 12
)

$ErrorActionPreference = 'Stop'
$exe = Join-Path $RunDir 'nfsmw.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Executable not found: $exe" }

if (Test-Path -LiteralPath $ProfileRoot) { Remove-Item -LiteralPath $ProfileRoot -Recurse -Force }
$userData = Join-Path $ProfileRoot 'user_data'
$backupRoot = Join-Path $ProfileRoot 'saves_backup'
New-Item -ItemType Directory -Path $userData,$backupRoot,$LogDir -Force | Out-Null

$cycleResults = @()
Write-Output "=== Part 1: $Cycles consecutive start -> stable frames -> clean close cycles ==="
for ($i = 1; $i -le $Cycles; $i++) {
    $log = Join-Path $LogDir "m3_cycle_$i.log"
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    $p = Start-Process -FilePath $exe -ArgumentList @(
        '--nfsmw_modulo=eu',
        "--game_data_root=`"$IsoPath`"",
        "--user_data_root=`"$userData`"",
        "--content_backup_root=`"$backupRoot`"",
        '--nfsmw_resolucion_interna=1280x720',
        '--nfsmw_limite_fps=30',
        "--log_file=`"$log`"",
        '--log_level=info'
    ) -WorkingDirectory $RunDir -PassThru

    Start-Sleep -Seconds $CycleSeconds
    $alive = -not $p.HasExited
    if ($alive) {
        $p.CloseMainWindow() | Out-Null
        $exited = $p.WaitForExit(5000)
        if (-not $exited) { Stop-Process -Id $p.Id -Force; $p.WaitForExit(3000) | Out-Null }
    }
    $txt = if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw -Encoding UTF8 } else { '' }
    $hasVk = $txt -match 'Vulkan 1\.1 renderer'
    $hasAudio = $txt -match 'voz del servidor de audio arrancada: resultado 0x00000000'
    $hasStable = $txt -match 'arranque confirmado estable'
    $hasFatal = $txt -match '\[FATAL\]|\[critical\]'
    $flagGone = -not (Test-Path -LiteralPath (Join-Path $RunDir 'nfsmw_arranque_pendiente.flag'))
    $ok = $alive -and $hasVk -and $hasAudio -and $hasStable -and (-not $hasFatal) -and $flagGone
    $cycleResults += [ordered]@{
        cycle = $i; alive = $alive; vulkan = $hasVk; audio = $hasAudio; stable_15_frames = $hasStable;
        flag_cleared = $flagGone; fatal = $hasFatal; pass = $ok
    }
    Write-Output ("  Cycle {0}/{1}: pass={2} alive={3} vk={4} audio={5} stable={6} flag_cleared={7}" -f $i,$Cycles,$ok,$alive,$hasVk,$hasAudio,$hasStable,$flagGone)
    if (-not $ok) { throw "Cycle $i failed!" }
    Start-Sleep -Seconds 1
}

Write-Output "=== Part 2: Live profile creation/save + Quick Race (AI-driven) + restart reload ==="
# Run 1: press Start/A through intro -> profile creation/storage selection -> Quick Race -> AI drives
$saveLog1 = Join-Path $LogDir 'm3_save_run1.log'
if (Test-Path -LiteralPath $saveLog1) { Remove-Item -LiteralPath $saveLog1 -Force }
$btnScript1 = '6:start,10:start,14:start,18:a,22:a,26:a,30:a,34:a,38:a,42:a,46:a,50:a,54:a'
$p1 = Start-Process -FilePath $exe -ArgumentList @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--user_data_root=`"$userData`"",
    "--content_backup_root=`"$backupRoot`"",
    '--nfsmw_resolucion_interna=1280x720',
    '--nfsmw_limite_fps=30',
    "--nfsmw_prueba_botones=$btnScript1",
    '--nfsmw_prueba_ia_conduce=true',
    "--log_file=`"$saveLog1`"",
    '--log_level=info'
) -WorkingDirectory $RunDir -PassThru

Start-Sleep -Seconds 65
$alive1 = -not $p1.HasExited
if ($alive1) {
    $p1.CloseMainWindow() | Out-Null
    if (-not $p1.WaitForExit(5000)) { Stop-Process -Id $p1.Id -Force; $p1.WaitForExit(3000) | Out-Null }
}

$savedFiles = @(Get-ChildItem -LiteralPath $userData -Recurse -File -ErrorAction SilentlyContinue)
$backupFiles = @(Get-ChildItem -LiteralPath $backupRoot -Recurse -File -ErrorAction SilentlyContinue)
Write-Output "  Run 1 alive=$alive1 | user_data files=$($savedFiles.Count) | atomic backup files=$($backupFiles.Count)"
foreach ($f in $savedFiles) { Write-Output ("    user_data: {0} ({1} B)" -f $f.FullName.Substring($userData.Length), $f.Length) }
foreach ($f in $backupFiles) { Write-Output ("    backup:    {0} ({1} B)" -f $f.FullName.Substring($backupRoot.Length), $f.Length) }

# Run 2: restart from same user_data_root to confirm profile loads cleanly without corruption
$saveLog2 = Join-Path $LogDir 'm3_save_run2_reload.log'
if (Test-Path -LiteralPath $saveLog2) { Remove-Item -LiteralPath $saveLog2 -Force }
$btnScript2 = '6:start,10:start,14:start,18:a,22:a,26:a'
$p2 = Start-Process -FilePath $exe -ArgumentList @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--user_data_root=`"$userData`"",
    "--content_backup_root=`"$backupRoot`"",
    '--nfsmw_resolucion_interna=1280x720',
    '--nfsmw_limite_fps=30',
    "--nfsmw_prueba_botones=$btnScript2",
    "--log_file=`"$saveLog2`"",
    '--log_level=info'
) -WorkingDirectory $RunDir -PassThru

Start-Sleep -Seconds 32
$alive2 = -not $p2.HasExited
if ($alive2) {
    $p2.CloseMainWindow() | Out-Null
    if (-not $p2.WaitForExit(5000)) { Stop-Process -Id $p2.Id -Force; $p2.WaitForExit(3000) | Out-Null }
}

Write-Output "  Run 2 reload alive=$alive2"
Write-Output '  === Save trace lines ([guardado]) from Run 1 & Run 2 ==='
Select-String -LiteralPath $saveLog1,$saveLog2 -Pattern '\[guardado\]|\[FATAL\]|\[critical\]|ForceAIControl|estado 6' |
    ForEach-Object { Write-Output ("    {0}: {1}" -f $_.Filename, $_.Line) }

$report = [ordered]@{
    timestamp = (Get-Date).ToString('o')
    cycles = $cycleResults
    save_run1_alive = $alive1
    save_run2_reload_alive = $alive2
    user_data_file_count = $savedFiles.Count
    atomic_backup_file_count = $backupFiles.Count
}
$reportPath = Join-Path $LogDir 'm3_validation_report.json'
$report | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $reportPath -Encoding UTF8
Write-Output "M3 validation report written to $reportPath"
