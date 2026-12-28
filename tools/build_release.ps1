# Shared Windows packaging entry point. Keep title-specific inputs in stage_game.ps1.
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '0.2.1',
    [string]$OutputDir,
    [string]$RuntimeDir,
    [ValidateSet('eu','es','fr','it','de','usa','jpn')][string]$Edition = 'eu',
    [switch]$PortableOnly
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'launcher_release.ps1')
. (Join-Path $PSScriptRoot 'stage_game.ps1')

if (!$OutputDir) { $OutputDir = Join-Path $root 'build\release' }
$output = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
if (!$PortableOnly) {
    $compiler = @(
        "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
        "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
        "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
        (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source
    ) | Where-Object { $_ -and (Test-Path -LiteralPath $_ -PathType Leaf) } | Select-Object -First 1
    if (!$compiler) { throw 'Install Inno Setup 6 or use -PortableOnly.' }
    $setup = Resolve-ReLiftedAsset setup
}
$work = Join-Path ([IO.Path]::GetTempPath()) ("relifted-package-" + [guid]::NewGuid().ToString('N'))
$stage = Join-Path $work $gameName
$data = Join-Path $stage 'data'
$prefix = "$gameSlug-ReLifted-$Version"
try {
    New-Item -ItemType Directory -Path $data -Force | Out-Null
    New-GamePayload -Root $root -Stage $stage -Version $Version -RuntimeDir $RuntimeDir -Edition $Edition
    $manifestPath = Join-Path $stage 'relifted.game.json'
    $manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
    $icon = Join-Path $stage $manifest.artwork.icon
    $starter = Join-Path $stage "$gameName.exe"
    if (!(Test-Path -LiteralPath $starter -PathType Leaf)) {
        New-ReLiftedStarter -Destination $starter -Icon $icon
    }
    $expected = @("$gameName.exe",'relifted.game.json','data')
    if (Compare-Object $expected @(Get-ChildItem -LiteralPath $stage -Force -Name)) {
        throw 'Unexpected root layout. Only the game starter, manifest and data directory are allowed.'
    }
    if ($manifest.packageVersion -ne $Version -or $manifest.gameId -notmatch '^[a-z0-9_-]+$') {
        throw 'Incorrect game ID or package version.'
    }
    foreach ($target in $manifest.targets) {
        if ([IO.Path]::GetFileName($target.executable) -eq 'ReLiftedLauncher.exe' -or
            ($target.executable -eq "$gameName.exe" -and '--direct' -notin $target.arguments)) {
            throw 'The target would reopen the library.'
        }
        foreach ($rel in @($target.executable,$target.originalLauncherExecutable,$manifest.artwork.icon,$manifest.artwork.logo)) {
            if (!$rel) { continue }
            $path = [IO.Path]::GetFullPath((Join-Path $stage $rel))
            if (!$path.StartsWith("$stage\", [StringComparison]::OrdinalIgnoreCase) -or !(Test-Path -LiteralPath $path -PathType Leaf)) {
                throw "Missing or invalid package file: $rel"
            }
        }
    }
    foreach ($file in Get-ChildItem -LiteralPath $stage -Recurse -File -Force) {
        if ($file.Name -match '^(ReLiftedLauncher(Setup)?\.exe|relifted\.portable|disc\.txt|settings\.ini|input\.ini|relifted\.ini|nfsmw\.toml)$|\.(iso|bin|elf|cue|psarc|xex|sav|log|pdb|cmd|bat|ps1)$') {
            throw "Unexpected private or generated file: $($file.Name)"
        }
    }

    $files = @()
    if (!$PortableOnly) {
        & $compiler /Q "/DGameId=$($manifest.gameId)" "/DGameName=$gameName" "/DGameVersion=$Version" `
            "/DPackageName=$prefix" "/DStage=$stage" "/DOutput=$work" "/DIcon=$icon" `
            "/DLauncherSetup=$setup" (Join-Path $PSScriptRoot 'GameSetup.iss')
        if ($LASTEXITCODE -ne 0) { throw 'Game installer compilation failed.' }
        $files += "$prefix-Setup.exe"
    }
    Copy-ReLiftedLauncher -Destination $data
    $zip = "$prefix-Windows-x64.zip"
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, (Join-Path $work $zip), [IO.Compression.CompressionLevel]::Optimal, $true)
    $files += $zip
    foreach ($name in $files) {
        $path = Join-Path $output $name
        Copy-Item -LiteralPath (Join-Path $work $name) -Destination $path -Force
        $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $name" | Set-Content -LiteralPath "$path.sha256" -Encoding ASCII
        Write-Output $path
    }
} finally {
    if ((Test-Path -LiteralPath $work) -and (Split-Path -Leaf $work) -match '^relifted-package-[0-9a-f]{32}$' -and
        (Resolve-Path -LiteralPath $work).Path -eq [IO.Path]::GetFullPath($work)) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
