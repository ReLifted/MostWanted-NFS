param(
    [string]$RunDir = 'D:\ReLifted\MostWanted-local\build\run-eu-clean2',
    [string]$IsoPath = '',
    [string]$SeedSaveDir = '',
    [string]$LogDir = 'D:\ReLifted\MostWanted-local\logs',
    [string]$ProfileRoot = 'D:\ReLifted\MostWanted-local\profiles\m6_bench',
    [int]$Repeats = 3,
    [int]$RunSeconds = 52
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

function Get-Percentile([double[]]$Values, [double]$Pct) {
    if (-not $Values -or $Values.Count -eq 0) { return 0.0 }
    $sorted = $Values | Sort-Object
    $idx = [int][math]::Ceiling(($Pct / 100.0) * $sorted.Count) - 1
    if ($idx -lt 0) { $idx = 0 }
    if ($idx -ge $sorted.Count) { $idx = $sorted.Count - 1 }
    return [math]::Round([double]$sorted[$idx], 2)
}

function Parse-LogMetrics([string]$LogPath) {
    $lines = Get-Content -LiteralPath $LogPath -Encoding UTF8
    $inRace = $false
    $tStart = $null
    $tMenu = $null
    $tRace = $null

    $fpsSamples = New-Object System.Collections.Generic.List[double]
    $gpuMsSamples = New-Object System.Collections.Generic.List[double]
    $drawMsSamples = New-Object System.Collections.Generic.List[double]
    $presentMsSamples = New-Object System.Collections.Generic.List[double]
    $worstFrameSamples = New-Object System.Collections.Generic.List[double]
    $over40Count = 0
    $slowOver100Count = 0
    $racePipelinesCreated = 0
    $raceShadersTranslated = 0
    $audioUnderruns = 0
    $fatalCount = 0

    foreach ($line in $lines) {
        $ts = $null
        if ($line -match '^\[(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3})\]') {
            $ts = [datetime]::ParseExact($Matches[1], 'yyyy-MM-dd HH:mm:ss.fff', [System.Globalization.CultureInfo]::InvariantCulture)
            if ($null -eq $tStart) { $tStart = $ts }
        }
        if ($null -eq $tMenu -and $line -match '\[entrada\] contexto=menu \(estado=3') { $tMenu = $ts }
        if ($line -match '\[entrada\] contexto=conduccion \(estado=6') {
            if ($null -eq $tRace) { $tRace = $ts }
            $inRace = $true
        }
        if ($line -match '\[FATAL\]|\[critical\]|VK_ERROR_DEVICE_LOST') { $fatalCount++ }
        if ($line -match 'SDL en 10 s: \d+ tramas con datos y (\d+) de silencio por falta de tramas') {
            $audioUnderruns += [int]$Matches[1]
        }
        if (-not $inRace) { continue }

        if ($line -match '\[renderer\]\s+([0-9.]+)\s+fps\s+\|\s+per frame:\s+\d+\s+draws in\s+([0-9.]+)\s+ms,\s+present\s+([0-9.]+)\s+ms') {
            $fpsSamples.Add([double]$Matches[1])
            $drawMsSamples.Add([double]$Matches[2])
            $presentMsSamples.Add([double]$Matches[3])
        }
        if ($line -match '\[renderer\]\s+GPU per frame:\s+([0-9.]+)\s+ms') {
            $gpuMsSamples.Add([double]$Matches[1])
        }
        if ($line -match '\[renderer\]\s+stability:\s+worst frame\s+([0-9.]+)\s+ms,\s+(\d+)\s+frames over 40 ms\s+\|\s+ring thread created\s+(\d+)\s+pipelines.*\|\s+(\d+)\s+shaders translated') {
            $wf = [double]$Matches[1]
            $worstFrameSamples.Add($wf)
            $over40Count += [int]$Matches[2]
            $racePipelinesCreated += [int]$Matches[3]
            $raceShadersTranslated += [int]$Matches[4]
        }
        if ($line -match '\[renderer\]\s+slow frame\s+([0-9.]+)\s+ms') {
            if ([double]$Matches[1] -gt 100.0) { $slowOver100Count++ }
        }
    }

    $ftMsSamples = @($fpsSamples | Where-Object { $_ -gt 0.1 } | ForEach-Object { 1000.0 / $_ })
    $bootToMenuS = if ($tStart -and $tMenu) { [math]::Round(($tMenu - $tStart).TotalSeconds, 2) } else { $null }
    $bootToRaceS = if ($tStart -and $tRace) { [math]::Round(($tRace - $tStart).TotalSeconds, 2) } else { $null }

    return [ordered]@{
        reached_race = ($null -ne $tRace)
        boot_to_menu_s = $bootToMenuS
        boot_to_race_s = $bootToRaceS
        fps_samples = $fpsSamples.Count
        fps_median = Get-Percentile $fpsSamples.ToArray() 50
        frame_time_median_ms = Get-Percentile $ftMsSamples 50
        frame_time_p95_ms = Get-Percentile $ftMsSamples 95
        frame_time_p99_ms = Get-Percentile $ftMsSamples 99
        gpu_ms_median = Get-Percentile $gpuMsSamples.ToArray() 50
        gpu_ms_p95 = Get-Percentile $gpuMsSamples.ToArray() 95
        draw_cpu_ms_median = Get-Percentile $drawMsSamples.ToArray() 50
        present_ms_median = Get-Percentile $presentMsSamples.ToArray() 50
        worst_frame_max_ms = if ($worstFrameSamples.Count -gt 0) { [math]::Round(($worstFrameSamples | Measure-Object -Maximum).Maximum, 2) } else { 0.0 }
        frames_over_40ms = $over40Count
        slow_frames_over_100ms = $slowOver100Count
        race_pipelines_created = $racePipelinesCreated
        race_shaders_translated = $raceShadersTranslated
        audio_underruns = $audioUnderruns
        fatal_errors = $fatalCount
    }
}

$profiles = @(
    @{ name = '720p_30fps';  res = '1280x720';  fps = '30'; fullscreen = 'false' },
    @{ name = '1080p_60fps'; res = '1920x1080'; fps = '60'; fullscreen = 'false' },
    @{ name = '1440p_60fps'; res = '2560x1440'; fps = '60'; fullscreen = 'false' }
)

$hasSeedSave = $SeedSaveDir -and (Test-Path -LiteralPath $SeedSaveDir)
$btns = '6:start,10:start,14:start,19:a,24:a,29:a,34:a,39:a,45:b'

$summaryProfiles = [ordered]@{}

foreach ($prof in $profiles) {
    Write-Output ("=== Benchmarking {0} ({1} @ {2} FPS) x {3} runs ===" -f $prof.name,$prof.res,$prof.fps,$Repeats)
    $runs = @()
    for ($i = 1; $i -le $Repeats; $i++) {
        $ud = Join-Path $ProfileRoot ("{0}_r{1}_ud" -f $prof.name,$i)
        $bk = Join-Path $ProfileRoot ("{0}_r{1}_bk" -f $prof.name,$i)
        $log = Join-Path $LogDir ("m6_{0}_run{1}.log" -f $prof.name,$i)
        if (Test-Path -LiteralPath $ud) { Remove-Item -LiteralPath $ud -Recurse -Force }
        if (Test-Path -LiteralPath $bk) { Remove-Item -LiteralPath $bk -Recurse -Force }
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
        New-Item -ItemType Directory -Path $bk -Force | Out-Null
        if ($hasSeedSave) {
            Copy-Item -LiteralPath $SeedSaveDir -Destination $ud -Recurse -Force
        } else {
            New-Item -ItemType Directory -Path $ud -Force | Out-Null
        }

        $p = Start-Process -FilePath $exe -ArgumentList @(
            '--nfsmw_modulo=eu',
            "--game_data_root=`"$IsoPath`"",
            "--user_data_root=`"$ud`"",
            "--content_backup_root=`"$bk`"",
            "--nfsmw_resolucion_interna=$($prof.res)",
            "--nfsmw_limite_fps=$($prof.fps)",
            "--fullscreen=$($prof.fullscreen)",
            "--nfsmw_prueba_botones=$btns",
            "--log_file=`"$log`"",
            '--log_level=info'
        ) -WorkingDirectory $RunDir -PassThru

        $peakRamMb = 0.0
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt $RunSeconds) {
            if ($p.HasExited) { break }
            try {
                $p.Refresh()
                $mb = [double]$p.WorkingSet64 / 1MB
                if ($mb -gt $peakRamMb) { $peakRamMb = $mb }
            } catch {}
            Start-Sleep -Milliseconds 500
        }
        $alive = -not $p.HasExited
        if ($alive) {
            $p.CloseMainWindow() | Out-Null
            if (-not $p.WaitForExit(5000)) {
                Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
                $p.WaitForExit(3000) | Out-Null
            }
        }
        $m = Parse-LogMetrics $log
        $m['run'] = $i
        $m['alive'] = $alive
        $m['peak_ram_mb'] = [math]::Round($peakRamMb, 1)
        $runs += $m
        Write-Output ("  Run {0}/{1}: alive={2} race={3} fps_med={4} ft_p95={5}ms gpu_med={6}ms worst={7}ms ram={8}MB fatal={9}" -f `
            $i,$Repeats,$alive,$m.reached_race,$m.fps_median,$m.frame_time_p95_ms,$m.gpu_ms_median,$m.worst_frame_max_ms,$m.peak_ram_mb,$m.fatal_errors)
        Start-Sleep -Seconds 1
    }

    $summaryProfiles[$prof.name] = [ordered]@{
        resolution = $prof.res
        fps_limit = [int]$prof.fps
        repeats = $Repeats
        runs = $runs
        aggregate = [ordered]@{
            all_alive = (@($runs | Where-Object { -not $_.alive }).Count -eq 0)
            all_reached_race = (@($runs | Where-Object { -not $_.reached_race }).Count -eq 0)
            zero_fatal = (@($runs | Where-Object { $_.fatal_errors -gt 0 }).Count -eq 0)
            fps_median = Get-Percentile (@($runs | ForEach-Object { [double]$_.fps_median })) 50
            frame_time_median_ms = Get-Percentile (@($runs | ForEach-Object { [double]$_.frame_time_median_ms })) 50
            frame_time_p95_ms = Get-Percentile (@($runs | ForEach-Object { [double]$_.frame_time_p95_ms })) 95
            frame_time_p99_ms = Get-Percentile (@($runs | ForEach-Object { [double]$_.frame_time_p99_ms })) 99
            gpu_ms_median = Get-Percentile (@($runs | ForEach-Object { [double]$_.gpu_ms_median })) 50
            peak_ram_max_mb = [math]::Round((($runs | ForEach-Object { [double]$_.peak_ram_mb }) | Measure-Object -Maximum).Maximum, 1)
            total_slow_over_100ms = (($runs | ForEach-Object { [int]$_.slow_frames_over_100ms }) | Measure-Object -Sum).Sum
            total_race_shaders_translated = (($runs | ForEach-Object { [int]$_.race_shaders_translated }) | Measure-Object -Sum).Sum
            total_audio_underruns = (($runs | ForEach-Object { [int]$_.audio_underruns }) | Measure-Object -Sum).Sum
        }
    }
}

$gpuInfo = (Get-CimInstance Win32_VideoController | Where-Object { $_.Name -notmatch 'Virtual|Basic|Remote|Parsec|MuMu' } | Select-Object -First 1 Name,DriverVersion)
if (-not $gpuInfo) { $gpuInfo = (Get-CimInstance Win32_VideoController | Select-Object -First 1 Name,DriverVersion) }
$cpuInfo = (Get-CimInstance Win32_Processor | Select-Object -First 1 Name)
$osInfo  = (Get-CimInstance Win32_OperatingSystem | Select-Object -First 1 Caption,Version)

$report = [ordered]@{
    timestamp = (Get-Date).ToString('o')
    edition = 'eu'
    hardware = [ordered]@{
        os = $osInfo.Caption
        os_version = $osInfo.Version
        cpu = $cpuInfo.Name
        gpu = $gpuInfo.Name
        gpu_driver = $gpuInfo.DriverVersion
    }
    profiles = $summaryProfiles
}

$reportPath = Join-Path $LogDir 'm6_benchmark_report.json'
$report | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $reportPath -Encoding UTF8
Write-Output ("M6 Benchmark complete -> {0}" -f $reportPath)
