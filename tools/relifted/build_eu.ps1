<#
.SYNOPSIS
  End-to-end ReLifted Windows x64 (Vulkan) PAL Europa (eu) build script.
.DESCRIPTION
  Reads paths from a private config.local.json outside Git (or CLI parameters),
  verifies the ISO read-only, prepares the merged SDK and EU codegen worktree
  in private directories, compiles rexglue.exe (if needed), generates EU C++,
  and builds nfsmw.exe (host), nfsmw_eu.dll (EU game module), and ReLifted starter.
#>
param(
    [string]$ConfigPath = 'D:\ReLifted\MostWanted-local\config.local.json',
    [string]$WorktreeName = 'worktree-eu',
    [string]$BuildName = 'pc-eu',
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
$iso = $cfg.iso_path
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

$cmakeBin = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin'
$ninjaBin = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja'
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'

if (-not (Test-Path -LiteralPath (Join-Path $llvmBin 'clang++.exe'))) {
    throw "Clang 20 not found at $llvmBin"
}

# 1. Sync merged private SDK
python -B -X utf8 (Join-Path $repo 'tools\relifted\prepare_sdk.py') `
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
cmake -S "$sdkMerged" -B "$rexBuild" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2"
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
        '--rexglue', $rexglue,
        '--worktree', $worktree
    )
    if ($CleanWorktree) { $prepArgs += '--clean' }
    & python @prepArgs
    if ($LASTEXITCODE -ne 0) { throw "prepare_eu_tree.py failed: $LASTEXITCODE" }
}

# 4. Configure and build Windows x64 Vulkan host + EU module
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
  -DCMAKE_C_FLAGS="-march=x86-64-v2" -DCMAKE_CXX_FLAGS="-march=x86-64-v2" ^
  -DREXSDK_DIR="$sdkMerged" ^
  -DREXGLUE_USE_VULKAN=ON ^
  -DREXGLUE_ENABLE_TRACY=OFF ^
  -DNFSMW_BUILD_LAUNCHER=OFF ^
  -DNFSMW_EDICION=eu ^
  -DNFSMW_VERSION=0.1.0-relifted ^
  -DREXGLUE_RECOMP_DEBUG_INFO=none
if errorlevel 1 exit /b 21
cmake --build "$buildDir" --target nfsmw nfsmw_anfitrion nfsmw_inicio $jobsArg
if errorlevel 1 exit /b 22
"@ | Set-Content -LiteralPath $batApp -Encoding ASCII

& cmd.exe /c $batApp
if ($LASTEXITCODE -ne 0) { throw "EU app build failed: $LASTEXITCODE" }

Write-Output "=== Built EU artifacts in $buildDir ==="
Get-ChildItem -LiteralPath $buildDir -File |
    Where-Object { $_.Name -in @('nfsmw.exe','nfsmw_eu.dll','Most Wanted ReLifted.exe','rexgpu-xenos.dll','rexruntime.dll') } |
    Select-Object FullName,Length | Format-Table -AutoSize
