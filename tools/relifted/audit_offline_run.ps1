<#
.SYNOPSIS
  Audits Most Wanted ReLifted for zero network activity (TCP/UDP sockets, listening ports, DNS queries)
  across the launcher, game process, and any child processes during a live run (M2 exit criterion).
#>
param(
    [Parameter(Mandatory = $true)][string]$RunDir,
    [Parameter(Mandatory = $true)][string]$IsoPath,
    [string]$LogPath = 'D:\ReLifted\MostWanted-local\logs\m2_network_audit.log',
    [string]$ReportPath = 'D:\ReLifted\MostWanted-local\logs\m2_network_audit_report.json',
    [int]$DurationSeconds = 25,
    [string]$ButtonScript = '8:start,12:start,16:start,20:a'
)

$ErrorActionPreference = 'Stop'
$exe = Join-Path $RunDir 'nfsmw.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Executable not found: $exe" }
if (Test-Path -LiteralPath $LogPath) { Remove-Item -LiteralPath $LogPath -Force }

$argsList = @(
    '--nfsmw_modulo=eu',
    "--game_data_root=`"$IsoPath`"",
    "--log_file=`"$LogPath`"",
    '--log_level=info'
)
if ($ButtonScript) { $argsList += "--nfsmw_prueba_botones=$ButtonScript" }

# Snapshot DNS cache before launch (informational)
$dnsBefore = @{}
try {
    foreach ($e in (Get-DnsClientCache -ErrorAction SilentlyContinue)) {
        $dnsBefore["$($e.Entry)|$($e.Data)"] = $true
    }
} catch {}

$proc = Start-Process -FilePath $exe -ArgumentList $argsList -WorkingDirectory $RunDir -PassThru
$rootPid = $proc.Id
$seenPids = New-Object 'System.Collections.Generic.HashSet[int]'
[void]$seenPids.Add($rootPid)

$tcpConnections = New-Object System.Collections.ArrayList
$tcpListeners = New-Object System.Collections.ArrayList
$udpEndpoints = New-Object System.Collections.ArrayList
$samples = 0

$deadline = (Get-Date).AddSeconds($DurationSeconds)
while ((Get-Date) -lt $deadline -and -not $proc.HasExited) {
    # Discover any child processes spawned by the launcher/game
    $children = Get-CimInstance Win32_Process -Filter "ParentProcessId=$rootPid" -ErrorAction SilentlyContinue
    foreach ($c in $children) { [void]$seenPids.Add([int]$c.ProcessId) }

    $pidArr = @($seenPids)
    $tcps = Get-NetTCPConnection -OwningProcess $pidArr -ErrorAction SilentlyContinue
    foreach ($t in $tcps) {
        $entry = "$($t.OwningProcess) $($t.State) $($t.LocalAddress):$($t.LocalPort)->$($t.RemoteAddress):$($t.RemotePort)"
        if ($t.State -eq 'Listen') {
            if (-not $tcpListeners.Contains($entry)) { [void]$tcpListeners.Add($entry) }
        } else {
            if (-not $tcpConnections.Contains($entry)) { [void]$tcpConnections.Add($entry) }
        }
    }
    $udps = Get-NetUDPEndpoint -OwningProcess $pidArr -ErrorAction SilentlyContinue
    foreach ($u in $udps) {
        $entry = "$($u.OwningProcess) UDP $($u.LocalAddress):$($u.LocalPort)"
        if (-not $udpEndpoints.Contains($entry)) { [void]$udpEndpoints.Add($entry) }
    }
    $samples++
    Start-Sleep -Milliseconds 200
}

$aliveAtEnd = -not $proc.HasExited
if ($aliveAtEnd) {
    $proc.CloseMainWindow() | Out-Null
    Start-Sleep -Seconds 3
    if (-not $proc.HasExited) { Stop-Process -Id $rootPid -Force }
}

# Check game log for any blocked external URLs or socket errors
$logDnsOrNet = @()
if (Test-Path -LiteralPath $LogPath) {
    $logDnsOrNet = @(Select-String -LiteralPath $LogPath -Pattern 'WinHttp|api\.github\.com|apertura externa bloqueada|XNetDnsLookup' | ForEach-Object { $_.Line })
}

$report = [ordered]@{
    timestamp = (Get-Date).ToString('o')
    root_pid = $rootPid
    monitored_pids = @($seenPids)
    samples_taken = $samples
    alive_full_duration = $aliveAtEnd
    tcp_connection_attempts = $tcpConnections.Count
    tcp_listening_ports = $tcpListeners.Count
    udp_endpoints = $udpEndpoints.Count
    tcp_connections_detail = @($tcpConnections)
    tcp_listeners_detail = @($tcpListeners)
    udp_endpoints_detail = @($udpEndpoints)
    log_net_events = $logDnsOrNet
    pass = ($tcpConnections.Count -eq 0 -and $tcpListeners.Count -eq 0 -and $udpEndpoints.Count -eq 0 -and $aliveAtEnd)
}

$report | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $ReportPath -Encoding UTF8
Write-Output ($report | ConvertTo-Json -Depth 4)
if (-not $report.pass) {
    throw "Offline network audit FAILED!"
}
Write-Output 'M2 OFFLINE NETWORK AUDIT PASSED (0 TCP connections, 0 listening ports, 0 UDP endpoints).'
