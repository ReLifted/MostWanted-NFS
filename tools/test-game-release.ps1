# Verify one pair of Windows artifacts on a machine with the shared launcher installed.
param([Parameter(Mandatory)][string]$SetupPath)
$ErrorActionPreference = 'Stop'
$setup = (Resolve-Path -LiteralPath $SetupPath).Path
if ($setup -notmatch '-Setup\.exe$') { throw 'Expected a game Setup.exe.' }
$zip = $setup -replace '-Setup\.exe$', '-Windows-x64.zip'
foreach ($file in $setup, $zip) {
    $expected = ((Get-Content -LiteralPath "$file.sha256" -Raw) -split '\s+')[0]
    if ((Get-FileHash -LiteralPath $file).Hash -ne $expected) { throw "Checksum mismatch for $file" }
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    $names = @($archive.Entries | ForEach-Object { $_.FullName.Replace('\','/') })
    $entry = @($archive.Entries | Where-Object { $_.Name -eq 'relifted.game.json' })
    if ($entry.Count -ne 1) { throw 'Expected one manifest.' }
    $base = $entry[0].FullName.Replace('\','/').Split('/')[0]
    $reader = [IO.StreamReader]::new($entry[0].Open())
    try { $game = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    foreach ($rel in "$base.exe",'relifted.game.json','data/relifted.portable','data/ReLiftedLauncher.exe') {
        if ("$base/$rel" -notin $names) { throw "Missing $rel" }
    }
    $portable = $archive.Entries[$names.IndexOf("$base/data/ReLiftedLauncher.exe")].Open()
    try { $portableHash = (Get-FileHash -InputStream $portable -Algorithm SHA256).Hash }
    finally { $portable.Dispose() }
    foreach ($name in $names) {
        if ((!$name.StartsWith("$base/data/") -and $name -notin "$base/$base.exe","$base/relifted.game.json") -or
            $name -match 'ReLiftedLauncherSetup\.exe$|/disc\.txt$|\.(cmd|bin|elf|cue|iso|sav|psarc|log)$') {
            throw "Unexpected ZIP entry: $name"
        }
    }
} finally { $archive.Dispose() }

$shared = Join-Path $env:LOCALAPPDATA 'ReLifted\Launcher'
$library = Join-Path $shared 'ReLiftedLauncher.exe'
$registration = Join-Path $shared 'registered.json'
$key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ReLifted.$($game.gameId)_is1"
if ((Test-Path -LiteralPath $key) -or (Get-Process ReLiftedLauncher -ErrorAction SilentlyContinue)) {
    throw 'Close the launcher and run on a profile without this game installed.'
}
$hash = (Get-FileHash -LiteralPath $library).Hash
$pin = Join-Path $PSScriptRoot 'launcher-release.json'
if ((Test-Path -LiteralPath $pin) -and $portableHash -ne (Get-Content -Raw -LiteralPath $pin | ConvertFrom-Json).launcher.sha256) {
    throw 'The portable launcher does not match the reviewed release.'
}
function Read-GameRegistrations {
    if (Test-Path -LiteralPath $registration) {
        $items = Get-Content -LiteralPath $registration -Raw | ConvertFrom-Json
        foreach ($item in $items) { $item }
    }
}
$before = @(Read-GameRegistrations)
$folder = Join-Path ([IO.Path]::GetTempPath()) ("ReLifted test " + [guid]::NewGuid().ToString('N'))
$manifest = Join-Path $folder 'relifted.game.json'
$uninstall = Join-Path $folder 'data\uninstall\unins000.exe'
function Invoke-GameSetup([string]$File, [string]$Options) {
    $process = Start-Process -FilePath $File -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART $Options" -Wait -WindowStyle Hidden -PassThru
    if ($process.ExitCode -ne 0) { throw "$File failed with $($process.ExitCode)" }
}

try {
    foreach ($pass in 1,2) {
        Invoke-GameSetup $setup ('/NOICONS /DIR="' + $folder + '"')
        $paths = @(Read-GameRegistrations)
        if (@($paths | Where-Object { $_ -eq $manifest }).Count -ne 1) { throw 'Registration failed.' }
        if (!(Test-Path -LiteralPath $key)) { throw 'Missing Windows uninstaller registration.' }
        if (Compare-Object @('data', "$base.exe", 'relifted.game.json') @(Get-ChildItem -LiteralPath $folder -Name -Force)) {
            throw 'Unexpected installation layout.'
        }
        if (Get-ChildItem -LiteralPath $folder -File -Recurse | Where-Object Name -Match '^ReLiftedLauncher.*\.exe$|^relifted\.portable$') {
            throw 'Private launcher in installed payload.'
        }
        foreach ($target in $game.targets) {
            foreach ($path in $target.executable,$target.originalLauncherExecutable,$target.workingDirectory) {
                if ($path -and !(Test-Path -LiteralPath (Join-Path $folder $path))) { throw "Missing $path" }
            }
        }
        if ($pass -eq 1) {
            $save = Join-Path $folder 'data\saves\test.sav'
            $config = Join-Path $folder $game.configFiles[0].path
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $save) | Out-Null
            foreach ($path in $save,$config) { Set-Content -LiteralPath $path -Value 'preserve' -Encoding ASCII }
        }
    }
    Invoke-GameSetup $uninstall ''
    foreach ($path in $save,$config) {
        if ((Get-Content -LiteralPath $path) -ne 'preserve') { throw "Lost player data at $path" }
    }
    if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $manifest) -or (Test-Path -LiteralPath (Join-Path $folder "$base.exe"))) {
        throw 'Game files or registration left behind.'
    }
    $after = @(Read-GameRegistrations)
    if ($after.Count -ne $before.Count -or ($before -and (Compare-Object $before $after)) -or (Get-FileHash $library).Hash -ne $hash) {
        throw 'Shared launcher or another registration was changed.'
    }
    Write-Output "PASS $base - ZIP, install, repair, uninstall and data preservation."
} finally {
    if (Test-Path -LiteralPath $uninstall) { Invoke-GameSetup $uninstall '' }
    if ((Test-Path -LiteralPath $folder) -and (Split-Path -Leaf $folder) -match '^ReLifted test [a-f0-9]{32}$' -and
        (Resolve-Path -LiteralPath $folder).Path -eq [IO.Path]::GetFullPath($folder)) {
        Remove-Item -LiteralPath $folder -Recurse -Force
    }
}
