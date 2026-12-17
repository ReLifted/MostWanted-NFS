<#
.SYNOPSIS
  Build a private Windows Vulkan host and edition module. Defaults to PAL Europe.
#>
param(
    [string]$ConfigPath = 'D:\ReLifted\MostWanted-local\config.local.json',
    [ValidateSet('eu','es','fr','it','de','usa')][string]$Edition = 'eu',
    [string]$Source,
    [string]$AddressTable,
    [string]$WorktreeName,
    [string]$BuildName,
    [switch]$CleanWorktree,
    [switch]$CleanBuild,
    [switch]$SkipCodegen,
    [int]$Jobs = 0
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $ConfigPath)) {
    throw "Private config not found: $ConfigPath"
}
$cfg = Get-Content -LiteralPath $ConfigPath -Encoding UTF8 | ConvertFrom-Json
$repo = $cfg.project_root
$local = $cfg.local_root
$Edition = $Edition.ToLowerInvariant()
$family = if ($Edition -in @('fr','de','it')) { 'es' } else { $Edition }
$iso = if ($Source) { $Source } else { $cfg.iso_path }
if (!$WorktreeName) { $WorktreeName = "worktree-$Edition" }
if (!$BuildName) { $BuildName = "pc-$Edition" }
foreach ($name in $WorktreeName,$BuildName) {
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9_-]*$') { throw "Invalid private directory name: $name" }
}
if ($WorktreeName -eq $BuildName -or $WorktreeName -eq "run-$BuildName") {
    throw 'Use separate build, runtime and worktree directories.'
}
$llvmBin = Join-Path $cfg.tools.llvm_dir 'bin'
$vsRoot = $cfg.tools.vs_buildtools
$tpCache = $cfg.tools.thirdparty_cache

$tmpDir = Join-Path $local 'tmp'
$sdkMerged = Join-Path $local 'build\sdk-merged'
$rexBuild = Join-Path $local 'build\host-rexglue'
$rexglue = Join-Path $sdkMerged 'out\win-amd64\rexglue.exe'
$worktree = Join-Path $local "build\$WorktreeName"
$buildDir = Join-Path $local "build\$BuildName"

New-Item -ItemType Directory -Path $tmpDir -Force | Out-Null
$env:TEMP = $tmpDir
$env:TMP = $tmpDir

$pythonExe = if ($cfg.tools.PSObject.Properties['python'] -and $cfg.tools.python) { [string]$cfg.tools.python } else { 'python' }
$cmakeBin = if ($cfg.tools.PSObject.Properties['cmake_bin'] -and $cfg.tools.cmake_bin) {
    [string]$cfg.tools.cmake_bin
} else {
    Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
}
if (-not (Test-Path -LiteralPath (Join-Path $cmakeBin 'cmake.exe'))) {
    $cmdCmake = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmdCmake) { $cmakeBin = Split-Path -Parent $cmdCmake.Source }
}
$ninjaBin = if ($cfg.tools.PSObject.Properties['ninja_bin'] -and $cfg.tools.ninja_bin) {
    [string]$cfg.tools.ninja_bin
} else {
    Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja'
}
if (-not (Test-Path -LiteralPath (Join-Path $ninjaBin 'ninja.exe'))) {
    $cmdNinja = Get-Command ninja -ErrorAction SilentlyContinue
    if ($cmdNinja) { $ninjaBin = Split-Path -Parent $cmdNinja.Source }
}
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'

if (-not (Test-Path -LiteralPath (Join-Path $llvmBin 'clang++.exe'))) {
    throw "Clang 20+ not found at $llvmBin"
}
if (-not (Test-Path -LiteralPath $vcvars)) {
    throw "vcvars64.bat not found at $vcvars"
}

# 1. Sync merged private SDK
& $pythonExe -B -X utf8 (Join-Path $repo 'tools\relifted\prepare_sdk.py') `
    --repo $repo --thirdparty-cache $tpCache --dest $sdkMerged
if ($LASTEXITCODE -ne 0) { throw "prepare_sdk.py failed" }

# 2. Build rexglue.exe if missing
if (-not (Test-Path -LiteralPath $rexglue)) {
    $batRex = Join-Path $tmpDir 'relifted_build_rexglue.cmd'
    @"
@echo off
setlocal
set "TEMP=$tmpDir"
set "TMP=$tmpDir"
call "$vcvars" >nul
if errorlevel 1 exit /b 10
set "PATH=$llvmBin;$cmakeBin;$ninjaBin;%PATH%"
cmake -S "$sdkMerged" -B "$rexBuild" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2 -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH"
if errorlevel 1 exit /b 11
cmake --build "$rexBuild" --target rexglue
if errorlevel 1 exit /b 12
"@ | Set-Content -LiteralPath $batRex -Encoding ASCII
    & cmd.exe /c $batRex
    if ($LASTEXITCODE -ne 0) { throw "rexglue build failed: $LASTEXITCODE" }
}

# 3. Prepare EU worktree & codegen
if (-not $SkipCodegen) {
    $prepArgs = @(
        '-B', '-X', 'utf8',
        (Join-Path $repo 'tools\relifted\prepare_eu_tree.py'),
        '--repo', $repo,
        '--source', $iso,
        '--edition', $Edition,
        '--rexglue', $rexglue,
        '--worktree', $worktree
    )
    if ($AddressTable) { $prepArgs += @('--address-table', $AddressTable) }
    if ($CleanWorktree) { $prepArgs += '--clean' }
    & $pythonExe @prepArgs
    if ($LASTEXITCODE -ne 0) { throw "prepare_eu_tree.py failed: $LASTEXITCODE" }
}

# A pre-generated tree must correspond to this exact edition.
$marker = Join-Path $worktree 'edition.txt'
if ($SkipCodegen -and (Test-Path -LiteralPath $marker)) {
    if ((Get-Content -LiteralPath $marker -Raw).Trim() -ne $Edition) { throw 'Wrong edition in the existing worktree.' }
} elseif ($SkipCodegen) {
    # Trees created before edition.txt can be identified by the executable hash.
    $xex = Join-Path $worktree 'assets\game_root\default.xex'
    $hash = (Get-FileHash -LiteralPath $xex -Algorithm SHA256).Hash.ToLowerInvariant()
    $known = Join-Path $repo 'tools\relifted\verify_game_copy.py'
    if (!(Select-String -LiteralPath $known -SimpleMatch ('"' + $hash + '": ("' + $Edition + '"'))) {
        throw 'No matching codegen tree for this edition.'
    }
}
# 4. Configure and build Windows x64 Vulkan host + module
if ($CleanBuild -and (Test-Path -LiteralPath $buildDir)) {
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}

$jobsArg = if ($Jobs -gt 0) { "-j $Jobs" } else { "" }
$batApp = Join-Path $tmpDir "relifted_build_${BuildName}.cmd"
@"
@echo off
setlocal
set "TEMP=$tmpDir"
set "TMP=$tmpDir"
call "$vcvars" >nul
if errorlevel 1 exit /b 20
set "PATH=$llvmBin;$cmakeBin;$ninjaBin;%PATH%"
cmake -S "$worktree\app" -B "$buildDir" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ ^
  -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2 -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH" ^
  -DREXSDK_DIR="$sdkMerged" ^
  -DREXGLUE_USE_VULKAN=ON ^
  -DREXGLUE_ENABLE_TRACY=OFF ^
  -DNFSMW_BUILD_LAUNCHER=OFF ^
  -DNFSMW_EDICION=$family ^
  -DNFSMW_VERSION=0.1.0-relifted ^
  -DREXGLUE_RECOMP_DEBUG_INFO=none
if errorlevel 1 exit /b 21
cmake --build "$buildDir" --target nfsmw nfsmw_anfitrion nfsmw_inicio $jobsArg
if errorlevel 1 exit /b 22
"@ | Set-Content -LiteralPath $batApp -Encoding ASCII

& cmd.exe /c $batApp
if ($LASTEXITCODE -ne 0) { throw "$Edition app build failed: $LASTEXITCODE" }

# The starter loads data\nfsmw.exe. Keep user data outside the CMake tree
# so a clean rebuild of this configuration preserves settings and profiles.
$runtimeDir = Join-Path $local "build\run-$BuildName"
$dataDir = Join-Path $runtimeDir 'data'
New-Item -ItemType Directory -Path $dataDir -Force | Out-Null
foreach ($file in 'nfsmw.exe',"nfsmw_${family}.dll",'rexgpu-xenos.dll','rexruntime.dll') {
    Copy-Item -LiteralPath (Join-Path $buildDir $file) -Destination $dataDir -Force
}
$starter = 'Most Wanted ReLifted.exe'
Copy-Item -LiteralPath (Join-Path $buildDir $starter) -Destination $runtimeDir -Force
. (Join-Path $PSScriptRoot 'launcher_package.ps1')
try {
    Add-MostWantedLauncher -RepoRoot $repo -Destination $runtimeDir -Version '0.1.0' -Edition $Edition
} catch {
    Write-Warning "$_ The original Most Wanted launcher remains available."
}
Write-Output "Start ReLifted with $(Join-Path $runtimeDir $starter)"
Write-Output "=== Built $Edition artifacts in $buildDir ==="
Get-ChildItem -LiteralPath $buildDir -File |
    Where-Object { $_.Name -in @('nfsmw.exe',"nfsmw_${family}.dll",'Most Wanted ReLifted.exe','rexgpu-xenos.dll','rexruntime.dll') } |
    Select-Object FullName,Length | Format-Table -AutoSize
