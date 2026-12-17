<#
.SYNOPSIS
  1-click setup and build assistant for Most Wanted ReLifted on Windows 10/11 x64.

.DESCRIPTION
  Detects (or installs via winget) required Windows build tools (Git, Python 3,
  LLVM/Clang 20+, Visual Studio C++ Build Tools, CMake, Ninja), prompts for your
  Xbox 360 Need for Speed: Most Wanted ISO or extracted folder, verifies the copy
  in read-only mode, caches the ReXGlue SDK v0.10.0 third-party dependencies in a
  private folder outside the repository, and builds Most Wanted ReLifted.exe.
#>
param(
    [string]$Source = '',
    [string]$Workspace = '',
    [string]$AddressTable = '',
    [int]$Jobs = 0,
    [switch]$NoAutoInstall,
    [switch]$NoLaunch,
    [switch]$CheckToolsOnly
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$RexSdkRepo = 'https://github.com/rexglue/rexglue-sdk.git'
$RexSdkCommit = 'c94f5ebdcb3c9d1a460ca48e04f9758448f8d518'

function Write-Step([string]$Msg) {
    Write-Host ""
    Write-Host ">> $Msg" -ForegroundColor Cyan
}

function Write-Ok([string]$Msg) {
    Write-Host "   [OK] $Msg" -ForegroundColor Green
}

function Write-Warn([string]$Msg) {
    Write-Host "   [!] $Msg" -ForegroundColor Yellow
}

function Refresh-ProcessPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user    = [Environment]::GetEnvironmentVariable('Path', 'User')
    $parts = @()
    foreach ($p in ($machine, $user, $env:Path)) {
        if ($p) {
            foreach ($seg in ($p -split ';')) {
                $t = $seg.Trim()
                if ($t -and ($parts -notcontains $t)) { $parts += $t }
            }
        }
    }
    $env:Path = $parts -join ';'
}

function Test-RealPython([string]$Exe) {
    if (-not $Exe -or -not (Test-Path -LiteralPath $Exe)) { return $false }
    if ($Exe -match 'WindowsApps\\python') { return $false }
    try {
        $ver = & $Exe -c "import sys; print(f'{sys.version_info[0]}.{sys.version_info[1]}')" 2>$null
        if ($LASTEXITCODE -ne 0 -or -not $ver) { return $false }
        $v = [version]$ver.Trim()
        return ($v -ge [version]'3.10')
    } catch {
        return $false
    }
}

function Find-Python {
    $candidates = New-Object System.Collections.Generic.List[string]
    foreach ($cmd in @('python', 'python3')) {
        foreach ($c in (Get-Command $cmd -All -ErrorAction SilentlyContinue)) {
            if ($c.Source) { $candidates.Add($c.Source) }
        }
    }
    $pyLauncher = Get-Command 'py' -ErrorAction SilentlyContinue
    if ($pyLauncher) {
        try {
            $resolved = & $pyLauncher.Source -3 -c "import sys; print(sys.executable)" 2>$null
            if ($LASTEXITCODE -eq 0 -and $resolved) { $candidates.Add($resolved.Trim()) }
        } catch {}
    }
    foreach ($root in @(
        (Join-Path $env:LOCALAPPDATA 'Programs\Python'),
        'C:\Program Files',
        'C:\'
    )) {
        if (Test-Path -LiteralPath $root) {
            foreach ($dir in (Get-ChildItem -LiteralPath $root -Directory -Filter 'Python3*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
                $candidates.Add((Join-Path $dir.FullName 'python.exe'))
            }
        }
    }
    foreach ($cand in $candidates) {
        if (Test-RealPython $cand) { return (Resolve-Path -LiteralPath $cand).Path }
    }
    return $null
}

function Find-Git {
    $cmd = Get-Command 'git' -ErrorAction SilentlyContinue
    if ($cmd -and (Test-Path -LiteralPath $cmd.Source)) { return $cmd.Source }
    foreach ($p in @(
        'C:\Program Files\Git\cmd\git.exe',
        'C:\Program Files (x86)\Git\cmd\git.exe',
        (Join-Path $env:LOCALAPPDATA 'Programs\Git\cmd\git.exe')
    )) {
        if (Test-Path -LiteralPath $p) { return $p }
    }
    return $null
}

function Test-ValidLlvmDir([string]$Dir) {
    if (-not $Dir) { return $false }
    $clangxx = Join-Path $Dir 'bin\clang++.exe'
    $lld     = Join-Path $Dir 'bin\lld-link.exe'
    if (-not (Test-Path -LiteralPath $clangxx) -or -not (Test-Path -LiteralPath $lld)) { return $false }
    try {
        $out = & $clangxx --version 2>$null | Select-Object -First 1
        if ($out -match 'version\s+(\d+)\.') {
            return ([int]$Matches[1] -ge 20)
        }
    } catch {}
    return $false
}

function Find-LlvmDir([string]$SavedDir) {
    $candidates = New-Object System.Collections.Generic.List[string]
    if ($SavedDir) { $candidates.Add($SavedDir) }
    $candidates.Add('C:\Program Files\LLVM')
    $candidates.Add('C:\Program Files (x86)\LLVM')
    $localTools = Join-Path $env:LOCALAPPDATA 'ReLifted\tools'
    if (Test-Path -LiteralPath $localTools) {
        foreach ($d in (Get-ChildItem -LiteralPath $localTools -Directory -Filter 'llvm*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
            $candidates.Add($d.FullName)
        }
    }
    $cmd = Get-Command 'clang++' -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source) {
        $binDir = Split-Path -Parent $cmd.Source
        $candidates.Add((Split-Path -Parent $binDir))
    }
    foreach ($c in $candidates) {
        if (Test-ValidLlvmDir $c) { return (Resolve-Path -LiteralPath $c).Path }
    }
    return $null
}

function Find-VsBuildTools([string]$SavedDir) {
    $candidates = New-Object System.Collections.Generic.List[string]
    if ($SavedDir) { $candidates.Add($SavedDir) }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $found = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if ($found) { $candidates.Add($found.Trim()) }
    }
    foreach ($base in @(
        (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio'),
        (Join-Path $env:ProgramFiles 'Microsoft Visual Studio')
    )) {
        if (-not (Test-Path -LiteralPath $base)) { continue }
        foreach ($ver in @('18', '2022', '2019')) {
            foreach ($ed in @('BuildTools', 'Community', 'Professional', 'Enterprise')) {
                $candidates.Add((Join-Path $base "$ver\$ed"))
            }
        }
    }
    foreach ($c in $candidates) {
        if ($c -and (Test-Path -LiteralPath (Join-Path $c 'VC\Auxiliary\Build\vcvars64.bat'))) {
            return (Resolve-Path -LiteralPath $c).Path
        }
    }
    return $null
}

function Find-CMakeBin([string]$VsRoot) {
    $candidates = @(
        $(if ($VsRoot) { Join-Path $VsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' }),
        'C:\Program Files\CMake\bin\cmake.exe',
        'C:\Program Files (x86)\CMake\bin\cmake.exe'
    )
    $cmd = Get-Command 'cmake' -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source) { $candidates += $cmd.Source }
    foreach ($c in $candidates) {
        if ($c -and (Test-Path -LiteralPath $c)) {
            return (Split-Path -Parent (Resolve-Path -LiteralPath $c).Path)
        }
    }
    return $null
}

function Find-NinjaBin([string]$VsRoot) {
    $candidates = @(
        $(if ($VsRoot) { Join-Path $VsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe' }),
        (Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Links\ninja.exe')
    )
    $cmd = Get-Command 'ninja' -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source) { $candidates += $cmd.Source }
    foreach ($c in $candidates) {
        if ($c -and (Test-Path -LiteralPath $c)) {
            return (Split-Path -Parent (Resolve-Path -LiteralPath $c).Path)
        }
    }
    return $null
}

function Install-WithWinget([string]$Id, [string]$DisplayName, [string[]]$ExtraArgs = @()) {
    if ($NoAutoInstall) {
        throw "$DisplayName is missing and -NoAutoInstall was specified. Please install it and retry."
    }
    $winget = Get-Command 'winget' -ErrorAction SilentlyContinue
    if (-not $winget) {
        throw "$DisplayName is missing and winget is not available. Please install $DisplayName manually (see docs/windows-build.md) and retry."
    }
    Write-Warn "$DisplayName not found. Installing via winget ($Id)..."
    $wingetArgs = @('install', '-e', '--id', $Id, '--accept-package-agreements', '--accept-source-agreements') + $ExtraArgs
    & $winget.Source @wingetArgs
    if ($LASTEXITCODE -ne 0) {
        throw "winget failed to install $DisplayName ($Id), exit code $LASTEXITCODE."
    }
    Refresh-ProcessPath
}

function Select-GameSource([string]$PreviousIso) {
    if ($PreviousIso -and (Test-Path -LiteralPath $PreviousIso)) {
        Write-Host ""
        Write-Host "Previously configured game copy:" -ForegroundColor White
        Write-Host "  $PreviousIso" -ForegroundColor Gray
        $ans = Read-Host "Use this copy? [Y/n]"
        if ([string]::IsNullOrWhiteSpace($ans) -or $ans -match '^[YySs]') {
            return $PreviousIso
        }
    }

    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.Application]::EnableVisualStyles()

    Write-Host "Opening file picker: choose your Xbox 360 Most Wanted .iso (Cancel to pick an extracted folder)..." -ForegroundColor White
    $ofd = New-Object System.Windows.Forms.OpenFileDialog
    $ofd.Title  = 'Select Need for Speed: Most Wanted (Xbox 360) ISO'
    $ofd.Filter = 'Xbox 360 ISO (*.iso)|*.iso|All files (*.*)|*.*'
    $ofd.CheckFileExists = $true
    if ($ofd.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
        return $ofd.FileName
    }

    Write-Host "No ISO chosen. Opening folder picker for an extracted copy (containing default.xex)..." -ForegroundColor White
    $fbd = New-Object System.Windows.Forms.FolderBrowserDialog
    $fbd.Description = 'Select extracted Xbox 360 game folder containing default.xex'
    $fbd.ShowNewFolderButton = $false
    if ($fbd.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
        return $fbd.SelectedPath
    }

    throw 'No ISO or extracted game folder was selected.'
}

function Ensure-ThirdPartyCache([string]$GitExe, [string]$CacheDir) {
    $marker = Join-Path $CacheDir '.relifted_sdk_ready'
    $checkFiles = @(
        'thirdparty\sdl3\CMakeLists.txt',
        'thirdparty\FFmpeg\configure',
        'thirdparty\glslang\CMakeLists.txt',
        'thirdparty\libmspack\libmspack\mspack\lzxd.c',
        'thirdparty\vulkan-headers\include\vulkan\vulkan.h'
    )
    $allPresent = (Test-Path -LiteralPath $marker)
    if ($allPresent) {
        foreach ($rel in $checkFiles) {
            if (-not (Test-Path -LiteralPath (Join-Path $CacheDir $rel))) {
                $allPresent = $false
                break
            }
        }
    }
    if ($allPresent) {
        Write-Ok "ReXGlue SDK v0.10.0 third-party cache ready ($CacheDir)"
        return
    }

    Write-Warn "Downloading ReXGlue SDK v0.10.0 third-party libraries (one-time setup, may take a few minutes)..."
    New-Item -ItemType Directory -Path (Split-Path -Parent $CacheDir) -Force | Out-Null

    if (-not (Test-Path -LiteralPath (Join-Path $CacheDir '.git'))) {
        if (Test-Path -LiteralPath $CacheDir) {
            Remove-Item -LiteralPath $CacheDir -Recurse -Force
        }
        & $GitExe clone --no-checkout $RexSdkRepo $CacheDir
        if ($LASTEXITCODE -ne 0) { throw "Failed to clone $RexSdkRepo" }
    }

    & $GitExe -C $CacheDir cat-file -e "$RexSdkCommit^{commit}" 2>$null
    if ($LASTEXITCODE -ne 0) {
        & $GitExe -C $CacheDir fetch origin $RexSdkCommit
        if ($LASTEXITCODE -ne 0) {
            & $GitExe -C $CacheDir fetch --all --tags
            if ($LASTEXITCODE -ne 0) { throw "Failed to fetch commit $RexSdkCommit from $RexSdkRepo" }
        }
    }

    & $GitExe -C $CacheDir checkout --force $RexSdkCommit
    if ($LASTEXITCODE -ne 0) { throw "Failed to checkout ReXGlue SDK commit $RexSdkCommit" }

    & $GitExe -C $CacheDir submodule sync
    $subLines = & $GitExe -C $CacheDir config --file .gitmodules --get-regexp '^submodule\..*\.path$'
    $subPaths = @()
    foreach ($line in $subLines) {
        $parts = $line -split '\s+', 2
        if ($parts.Count -eq 2) {
            $p = $parts[1].Trim()
            # MoltenVK is macOS/iOS-only and unnecessary on Windows.
            if ($p -and $p -ne 'thirdparty/moltenvk') {
                $subPaths += $p
            }
        }
    }
    if ($subPaths.Count -eq 0) {
        throw 'No third-party submodules found in ReXGlue SDK.'
    }

    Write-Host "   Fetching $($subPaths.Count) third-party submodules..." -ForegroundColor Gray
    & $GitExe -C $CacheDir submodule update --init --depth 1 --jobs 4 -- @subPaths
    if ($LASTEXITCODE -ne 0) {
        Write-Warn "Shallow submodule fetch did not succeed on all remotes; retrying full fetch..."
        & $GitExe -C $CacheDir submodule update --init --jobs 4 -- @subPaths
        if ($LASTEXITCODE -ne 0) { throw 'Failed to initialize ReXGlue SDK third-party submodules.' }
    }

    foreach ($rel in $checkFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $CacheDir $rel))) {
            throw "Expected third-party file missing after checkout: $rel"
        }
    }
    "commit=$RexSdkCommit`n" | Set-Content -LiteralPath $marker -Encoding ASCII
    Write-Ok "ReXGlue SDK v0.10.0 third-party cache initialized."
}

# --- Main flow ---

if (-not $Workspace) {
    $Workspace = Join-Path $env:LOCALAPPDATA 'ReLifted\MostWanted-local'
}
$Workspace = [System.IO.Path]::GetFullPath($Workspace)
if ($Workspace.StartsWith($RepoRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Private workspace ($Workspace) must be outside the source folder ($RepoRoot)."
}
New-Item -ItemType Directory -Path $Workspace -Force | Out-Null

$configPath = Join-Path $Workspace 'config.local.json'
$prevCfg = $null
if (Test-Path -LiteralPath $configPath) {
    try { $prevCfg = Get-Content -LiteralPath $configPath -Raw -Encoding UTF8 | ConvertFrom-Json } catch {}
}

Write-Step 'Step 1/5: Checking Windows build tools'

$gitExe = Find-Git
if (-not $gitExe) {
    Install-WithWinget 'Git.Git' 'Git'
    $gitExe = Find-Git
}
if (-not $gitExe) { throw 'Git was not found after installation. Re-open this script in a new window.' }
Write-Ok "Git: $gitExe"

$pythonExe = Find-Python
if (-not $pythonExe) {
    Install-WithWinget 'Python.Python.3.12' 'Python 3.12'
    $pythonExe = Find-Python
}
if (-not $pythonExe) { throw 'Python 3.10+ was not found after installation. Re-open this script in a new window.' }
Write-Ok "Python: $pythonExe"

$savedLlvm = if ($prevCfg -and $prevCfg.tools) { [string]$prevCfg.tools.llvm_dir } else { '' }
$llvmDir = Find-LlvmDir $savedLlvm
if (-not $llvmDir) {
    try {
        Install-WithWinget 'LLVM.LLVM' 'LLVM/Clang 20.1.8' @('--version', '20.1.8')
    } catch {
        Write-Warn "LLVM 20.1.8 specific version unavailable via winget; installing latest LLVM..."
        Install-WithWinget 'LLVM.LLVM' 'LLVM/Clang'
    }
    $llvmDir = Find-LlvmDir ''
}
if (-not $llvmDir) { throw 'LLVM/Clang 20+ (clang++.exe and lld-link.exe) was not found. Install LLVM and retry.' }
Write-Ok "LLVM/Clang: $llvmDir"

$savedVs = if ($prevCfg -and $prevCfg.tools) { [string]$prevCfg.tools.vs_buildtools } else { '' }
$vsRoot = Find-VsBuildTools $savedVs
if (-not $vsRoot) {
    Install-WithWinget 'Microsoft.VisualStudio.2022.BuildTools' 'Visual Studio C++ Build Tools' @(
        '--override', '--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended'
    )
    $vsRoot = Find-VsBuildTools ''
}
if (-not $vsRoot) { throw 'Visual Studio C++ Build Tools (vcvars64.bat) were not found. Install Desktop C++ Build Tools and retry.' }
Write-Ok "Visual Studio Build Tools: $vsRoot"

$cmakeBin = Find-CMakeBin $vsRoot
if (-not $cmakeBin) {
    Install-WithWinget 'Kitware.CMake' 'CMake'
    $cmakeBin = Find-CMakeBin $vsRoot
}
if (-not $cmakeBin) { throw 'CMake was not found.' }
Write-Ok "CMake: $cmakeBin"

$ninjaBin = Find-NinjaBin $vsRoot
if (-not $ninjaBin) {
    Install-WithWinget 'Ninja-build.Ninja' 'Ninja'
    $ninjaBin = Find-NinjaBin $vsRoot
}
if (-not $ninjaBin) { throw 'Ninja was not found.' }
Write-Ok "Ninja: $ninjaBin"

if ($CheckToolsOnly) {
    Write-Host ""
    Write-Ok 'All required build tools are ready.'
    exit 0
}

Write-Step 'Step 2/5: Selecting and verifying your game copy (read-only)'

$prevIso = if ($prevCfg) { [string]$prevCfg.iso_path } else { '' }
if (-not $Source) {
    $Source = Select-GameSource $prevIso
}
$Source = [System.IO.Path]::GetFullPath($Source)
if (-not (Test-Path -LiteralPath $Source)) {
    throw "Selected game copy does not exist: $Source"
}

$verifyScript = Join-Path $RepoRoot 'tools\relifted\verify_game_copy.py'
$verifyJson = & $pythonExe -B -X utf8 $verifyScript $Source --workspace $Workspace --min-free-gib 8 --json
$verifyExit = $LASTEXITCODE
if (-not $verifyJson) {
    throw 'Game copy verification produced no output.'
}
$report = ($verifyJson -join "`n") | ConvertFrom-Json
if ($verifyExit -ne 0 -or $report.status -ne 'OK') {
    Write-Host ""
    Write-Host "Game copy verification failed:" -ForegroundColor Red
    foreach ($e in $report.errors) {
        Write-Host "  [$($e.code)] $($e.message)" -ForegroundColor Red
    }
    throw 'Please select a valid Xbox 360 Need for Speed: Most Wanted ISO or extracted folder with at least 8 GiB free disk space.'
}

$edition = [string]$report.xex.edition
$editionName = [string]$report.xex.edition_name
Write-Ok "Verified $editionName ($edition) - $($report.nfs_file_count) NFS archives, $($report.movie_count) movies."

if ($edition -eq 'usa' -and -not $AddressTable) {
    throw 'The USA edition requires a verified private address table (-AddressTable <table.tsv>). PAL Europe (eu) works out of the box.'
}

Write-Step 'Step 3/5: Preparing private ReXGlue SDK third-party cache'

$tpCache = if ($prevCfg -and $prevCfg.tools -and $prevCfg.tools.thirdparty_cache -and (Test-Path -LiteralPath $prevCfg.tools.thirdparty_cache)) {
    [string]$prevCfg.tools.thirdparty_cache
} else {
    Join-Path $Workspace 'cache\rexglue-sdk-v0.10.0'
}
Ensure-ThirdPartyCache $gitExe $tpCache

Write-Step 'Step 4/5: Saving private build configuration'

$cfgObj = [ordered]@{
    schema_version = 1
    project_root   = $RepoRoot
    local_root     = $Workspace
    iso_path       = $Source
    edition        = $edition
    tools          = [ordered]@{
        python           = $pythonExe
        llvm_dir         = $llvmDir
        vs_buildtools    = $vsRoot
        cmake_bin        = $cmakeBin
        ninja_bin        = $ninjaBin
        thirdparty_cache = $tpCache
    }
}
$cfgObj | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $configPath -Encoding UTF8
Write-Ok "Saved $configPath"

Write-Step "Step 5/5: Building Most Wanted ReLifted ($edition) - first build takes several minutes"

if ($Jobs -le 0) {
    $cores = [Environment]::ProcessorCount
    $Jobs = [Math]::Max(2, [Math]::Min(8, $cores))
}
$buildScript = Join-Path $RepoRoot 'tools\relifted\build_eu.ps1'
$buildArgs = @{
    ConfigPath = $configPath
    Edition    = $edition
    Jobs       = $Jobs
}
if ($AddressTable) { $buildArgs['AddressTable'] = $AddressTable }

& $buildScript @buildArgs
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE."
}

$runtimeDir = Join-Path $Workspace "build\run-pc-$edition"
$starterExe = Join-Path $runtimeDir 'Most Wanted ReLifted.exe'
$tomlPath   = Join-Path $runtimeDir 'data\nfsmw.toml'
if (-not (Test-Path -LiteralPath $tomlPath)) {
    $isoPosix = $Source.Replace('\', '/')
    @(
        '# Generated by ReLifted 1-click setup'
        "nfsmw_juego = `"$isoPosix`""
    ) | Set-Content -LiteralPath $tomlPath -Encoding UTF8
}

Write-Host ""
Write-Host "============================================================" -ForegroundColor Green
Write-Host "  Most Wanted ReLifted is ready!" -ForegroundColor Green
Write-Host "============================================================" -ForegroundColor Green
Write-Host "  Executable: $starterExe"
Write-Host "  Folder:     $runtimeDir"
Write-Host ""

if (-not $NoLaunch -and (Test-Path -LiteralPath $starterExe)) {
    $launch = Read-Host 'Launch Most Wanted ReLifted now? [Y/n]'
    if ([string]::IsNullOrWhiteSpace($launch) -or $launch -match '^[YySs]') {
        Start-Process -FilePath $starterExe -WorkingDirectory $runtimeDir
    } else {
        Start-Process explorer.exe -ArgumentList $runtimeDir
    }
}
