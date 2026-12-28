<#
.SYNOPSIS
  Build a standalone Windows x64 GUI installer (.exe) for Most Wanted ReLifted.

.DESCRIPTION
  Packages a privately built runtime folder (Most Wanted ReLifted.exe + data\*)
  together with matching Microsoft VC++ redistributable runtime DLLs and a native
  Uninstall.exe into a single LZX-compressed self-contained Windows Setup .exe
  with zero external DLL dependencies. Output is always written outside Git.
#>
param(
    [string]$RuntimeDir = '',
    [string]$OutputDir = '',
    [string]$ConfigPath = 'D:\ReLifted\MostWanted-local\config.local.json',
    [string]$Version = '0.1.0',
    [ValidateSet('eu','es','fr','it','de','usa','jpn')][string]$Edition = 'eu',
    [switch]$StageOnly
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$InstallerSrcDir = Join-Path $PSScriptRoot 'installer'

$cfg = $null
if ($ConfigPath -and (Test-Path -LiteralPath $ConfigPath)) {
    $cfg = Get-Content -LiteralPath $ConfigPath -Raw -Encoding UTF8 | ConvertFrom-Json
}

if (-not $RuntimeDir) {
    if ($cfg -and $cfg.local_root) {
        $candidates = @(
            (Join-Path $cfg.local_root "build\run-pc-$Edition-clean2"),
            (Join-Path $cfg.local_root "build\run-pc-$Edition")
        )
        foreach ($c in $candidates) {
            if (Test-Path -LiteralPath (Join-Path $c 'Most Wanted ReLifted.exe')) {
                $RuntimeDir = $c
                break
            }
        }
    }
}
if (-not $RuntimeDir -or -not (Test-Path -LiteralPath (Join-Path $RuntimeDir 'Most Wanted ReLifted.exe'))) {
    throw "Runtime directory with 'Most Wanted ReLifted.exe' not found. Pass -RuntimeDir <path>."
}

if (-not $OutputDir) {
    if ($cfg -and $cfg.local_root) {
        $OutputDir = Join-Path $cfg.local_root 'build\public-release'
    } else {
        $OutputDir = Join-Path ([System.IO.Path]::GetTempPath()) 'relifted-installer-out'
    }
}
$OutputDir = [System.IO.Path]::GetFullPath($OutputDir)
if ($OutputDir.StartsWith($RepoRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Output directory ($OutputDir) must be outside the Git repository ($RepoRoot)."
}

$llvmDir = if ($cfg -and $cfg.tools -and $cfg.tools.llvm_dir) { [string]$cfg.tools.llvm_dir } else { 'C:\Program Files\LLVM' }
$llvmBin = Join-Path $llvmDir 'bin'
$vsRoot  = if ($cfg -and $cfg.tools -and $cfg.tools.vs_buildtools) { [string]$cfg.tools.vs_buildtools } else { '' }
if (-not $vsRoot) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $vsRoot = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null).Trim()
    }
}
$vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath (Join-Path $llvmBin 'clang++.exe'))) {
    throw "Clang++ not found in $llvmBin"
}
if (-not (Test-Path -LiteralPath $vcvars)) {
    throw "vcvars64.bat not found at $vcvars"
}

# Locate matching VC++ CRT redistributable DLLs (app-local deployment)
$crtDllDir = $null
$redistRoot = Join-Path $vsRoot 'VC\Redist\MSVC'
if (Test-Path -LiteralPath $redistRoot) {
    $found = Get-ChildItem -LiteralPath $redistRoot -Recurse -Filter 'msvcp140_atomic_wait.dll' -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match '\\x64\\Microsoft\.VC\d+\.CRT\\' -and $_.FullName -notmatch '\\onecore\\' } |
        Sort-Object FullName -Descending |
        Select-Object -First 1
    if ($found) { $crtDllDir = $found.DirectoryName }
}
if (-not $crtDllDir) {
    throw "Could not find x64 Microsoft.VC*.CRT redistributable DLLs under $redistRoot"
}

# Validate required built files exist
$family = if ($Edition -in @('fr','de','it')) { 'es' } else { $Edition }
$requiredRuntimeFiles = @(
    'Most Wanted ReLifted.exe',
    'data\nfsmw.exe',
    "data\nfsmw_${family}.dll",
    'data\rexruntime.dll',
    'data\rexgpu-xenos.dll'
)
foreach ($rel in $requiredRuntimeFiles) {
    $p = Join-Path $RuntimeDir $rel
    if (-not (Test-Path -LiteralPath $p)) {
        throw "Required runtime binary missing: $p"
    }
}

$workDir  = Join-Path $OutputDir "installer-work-$Version"
$stageDir = Join-Path $workDir 'stage'
$stageData = Join-Path $stageDir 'data'
if (Test-Path -LiteralPath $workDir) { Remove-Item -LiteralPath $workDir -Recurse -Force }
New-Item -ItemType Directory -Path $stageData -Force | Out-Null
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null

# Version header for RC + C++
$verClean = ($Version -replace '-.*$', '')
$verParts = @($verClean.Split('.'))
while ($verParts.Count -lt 4) { $verParts += '0' }
$verCsv = ($verParts[0..3] -join ',')
$verHeader = Join-Path $workDir 'installer_version.h'
@"
#pragma once
#define RELIFTED_VER_CSV $verCsv
#define RELIFTED_VER_STR "$Version"
#define RELIFTED_MODULE_FAMILY L"$family"
"@ | Set-Content -LiteralPath $verHeader -Encoding ASCII

# Copy icon and manifest into workDir so RC finds them locally
Copy-Item -LiteralPath (Join-Path $RepoRoot 'app\resources\nfsmw.ico') -Destination (Join-Path $workDir 'nfsmw.ico') -Force
Copy-Item -LiteralPath (Join-Path $InstallerSrcDir 'setup.manifest') -Destination (Join-Path $workDir 'setup.manifest') -Force

# 1. Stage application binaries, all matching VC++ CRT DLLs in data\, and licenses
# Recompile the top-level starter (Most Wanted ReLifted.exe) with static CRT (/MT)
# so the root folder stays clean (no CRT DLLs needed next to the starter).
$starterCpp = Join-Path $RepoRoot 'app\stub\main.cpp'
$starterRc  = Join-Path $RepoRoot 'app\resources\nfsmw.rc'
$starterVerH = Join-Path $workDir 'version_rc.h'
@"
#define NFSMW_VERSION_RC $verCsv
#define NFSMW_VERSION_STR "$Version-relifted"
"@ | Set-Content -LiteralPath $starterVerH -Encoding ASCII
$starterRes = Join-Path $workDir 'starter.res'
$starterExe = Join-Path $stageDir 'Most Wanted ReLifted.exe'
$batStarter = Join-Path $workDir 'build_starter.cmd'
@"
@echo off
setlocal
call "$vcvars" >nul
if errorlevel 1 exit /b 5
set "PATH=$llvmBin;%PATH%"
rc /nologo /i "$workDir" /i "$RepoRoot\app\resources" /fo "$starterRes" "$starterRc"
if errorlevel 1 exit /b 6
clang++ -std=c++20 -O2 -fms-runtime-lib=static -DUNICODE -D_UNICODE -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH ^
  "$starterCpp" "$starterRes" -o "$starterExe" -Wl,/SUBSYSTEM:WINDOWS -luser32
if errorlevel 1 exit /b 7
"@ | Set-Content -LiteralPath $batStarter -Encoding ASCII
Write-Host ">> Compiling standalone static-CRT starter (Most Wanted ReLifted.exe)..." -ForegroundColor Cyan
& cmd.exe /c $batStarter
if ($LASTEXITCODE -ne 0) { throw "Failed to compile standalone starter (exit $LASTEXITCODE)" }

foreach ($rel in @('data\nfsmw.exe', "data\nfsmw_${family}.dll", 'data\rexruntime.dll', 'data\rexgpu-xenos.dll')) {
    Copy-Item -LiteralPath (Join-Path $RuntimeDir $rel) -Destination $stageData -Force
}
# Bundle any additional built edition modules (e.g. nfsmw_eu.dll, nfsmw_usa.dll, nfsmw_jpn.dll)
# so a single Windows package automatically supports all verified editions out of the box.
foreach ($extraDll in (Get-ChildItem -LiteralPath (Join-Path $RuntimeDir 'data') -Filter 'nfsmw_*.dll' -File -ErrorAction SilentlyContinue)) {
    $dstDll = Join-Path $stageData $extraDll.Name
    if (-not (Test-Path -LiteralPath $dstDll)) {
        Copy-Item -LiteralPath $extraDll.FullName -Destination $dstDll -Force
    }
}
if ($cfg -and $cfg.local_root) {
    foreach ($ed in @('eu', 'usa', 'jpn')) {
        $candDll = Join-Path $cfg.local_root "build\run-pc-$ed\data\nfsmw_$ed.dll"
        $dstDll  = Join-Path $stageData "nfsmw_$ed.dll"
        if ((Test-Path -LiteralPath $candDll) -and -not (Test-Path -LiteralPath $dstDll)) {
            Copy-Item -LiteralPath $candDll -Destination $dstDll -Force
            Write-Host "   [+] Bundled additional edition module: nfsmw_$ed.dll" -ForegroundColor Cyan
        }
    }
}
foreach ($dll in (Get-ChildItem -LiteralPath $crtDllDir -Filter '*.dll' -File)) {
    Copy-Item -LiteralPath $dll.FullName -Destination $stageData -Force
}

foreach ($doc in @('LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md')) {
    Copy-Item -LiteralPath (Join-Path $RepoRoot $doc) -Destination $stageDir -Force
}

if ($StageOnly) {
    . (Join-Path $PSScriptRoot 'launcher_package.ps1')
    Add-MostWantedLauncher -RepoRoot $RepoRoot -Destination $stageDir -Version $Version -Edition $Edition
    return
}

# Build portable Windows ZIP alongside the Setup .exe (clean folder: Most Wanted ReLifted\ + data\)
$portableStage = Join-Path $workDir 'portable\Most Wanted ReLifted'
$portableData  = Join-Path $portableStage 'data'
New-Item -ItemType Directory -Path $portableData -Force | Out-Null
Copy-Item -LiteralPath $starterExe -Destination $portableStage -Force
foreach ($f in (Get-ChildItem -LiteralPath $stageData -File)) {
    Copy-Item -LiteralPath $f.FullName -Destination $portableData -Force
}
if (-not (Test-Path -LiteralPath (Join-Path $portableData "nfsmw_${family}.dll"))) {
    throw "Portable staging missing data\nfsmw_${family}.dll"
}
. (Join-Path $PSScriptRoot 'launcher_package.ps1')
Add-MostWantedLauncher -RepoRoot $RepoRoot -Destination $stageDir -Version $Version -Edition $Edition -Installer
Add-MostWantedLauncher -RepoRoot $RepoRoot -Destination $portableStage -Version $Version -Edition $Edition -Portable
$portableZipName = "MostWanted-ReLifted-$Version-Windows-x64.zip"
$portableZipPath = Join-Path $OutputDir $portableZipName
if (Test-Path -LiteralPath $portableZipPath) { Remove-Item -LiteralPath $portableZipPath -Force }
Write-Host ">> Packaging portable archive ($portableZipName)..." -ForegroundColor Cyan
Compress-Archive -Path $portableStage -DestinationPath $portableZipPath -CompressionLevel Optimal
$pZipHash = (Get-FileHash -LiteralPath $portableZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$pZipSize = (Get-Item -LiteralPath $portableZipPath).Length
if ($pZipSize -lt 10MB) { throw "Portable ZIP unexpectedly small ($pZipSize bytes)" }
"$pZipHash  $portableZipName" | Set-Content -LiteralPath ($portableZipPath + '.sha256') -Encoding UTF8
Write-Host ("   [OK] {0} ({1:N2} MB, SHA256={2})" -f $portableZipName, ($pZipSize / 1MB), $pZipHash) -ForegroundColor Green

# 2. Compile native Uninstall.exe (statically linked /MT, zero external CRT deps)
$uninstallExe = Join-Path $stageDir 'Uninstall.exe'
$uninstallRes = Join-Path $workDir 'uninstall.res'
$uninstallRc  = Join-Path $InstallerSrcDir 'uninstall.rc'
$uninstallCpp = Join-Path $InstallerSrcDir 'uninstall_main.cpp'

$batUninstall = Join-Path $workDir 'build_uninstall.cmd'
@"
@echo off
setlocal
call "$vcvars" >nul
if errorlevel 1 exit /b 10
set "PATH=$llvmBin;%PATH%"
rc /nologo /i "$workDir" /fo "$uninstallRes" "$uninstallRc"
if errorlevel 1 exit /b 11
clang++ -std=c++20 -O2 -fms-runtime-lib=static -DUNICODE -D_UNICODE -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH ^
  -I"$workDir" "$uninstallCpp" "$uninstallRes" -o "$uninstallExe" ^
  -Wl,/SUBSYSTEM:WINDOWS -lshell32 -lole32 -ladvapi32 -luser32
if errorlevel 1 exit /b 12
"@ | Set-Content -LiteralPath $batUninstall -Encoding ASCII

Write-Host ">> Compiling Uninstall.exe..." -ForegroundColor Cyan
& cmd.exe /c $batUninstall
if ($LASTEXITCODE -ne 0) { throw "Failed to compile Uninstall.exe (exit $LASTEXITCODE)" }

# 3. Compress staged files into a single LZX:21 CAB archive
$ddfPath = Join-Path $workDir 'payload.ddf'
$ddfLines = New-Object System.Collections.Generic.List[string]
$ddfLines.Add('.OPTION EXPLICIT')
$ddfLines.Add('.Set CabinetNameTemplate=payload.cab')
$ddfLines.Add(".Set DiskDirectoryTemplate=$workDir")
$ddfLines.Add('.Set Cabinet=on')
$ddfLines.Add('.Set Compress=on')
$ddfLines.Add('.Set CompressionType=LZX')
$ddfLines.Add('.Set CompressionMemory=21')
$ddfLines.Add('.Set MaxDiskSize=0')
$ddfLines.Add('.Set FolderSizeThreshold=500000000')
$ddfLines.Add('.Set UniqueFiles=OFF')

$rootFiles = Get-ChildItem -LiteralPath $stageDir -File | Sort-Object Name
foreach ($f in $rootFiles) {
    $ddfLines.Add("`"$($f.FullName)`" `"$($f.Name)`"")
}
$ddfLines.Add('.Set DestinationDir=data')
$dataFiles = Get-ChildItem -LiteralPath $stageData -File | Sort-Object Name
foreach ($f in $dataFiles) {
    $ddfLines.Add("`"$($f.FullName)`" `"$($f.Name)`"")
}
$ddfLines | Set-Content -LiteralPath $ddfPath -Encoding ASCII

Write-Host ">> Compressing payload with LZX:21 (makecab)..." -ForegroundColor Cyan
Push-Location $workDir
try {
    & makecab.exe /V1 /F $ddfPath
    if ($LASTEXITCODE -ne 0) { throw "makecab failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}
$cabPath = Join-Path $workDir 'payload.cab'
if (-not (Test-Path -LiteralPath $cabPath)) { throw "payload.cab was not generated" }
$cabSizeMB = [Math]::Round((Get-Item -LiteralPath $cabPath).Length / 1MB, 2)
Write-Host "   [OK] payload.cab created ($cabSizeMB MB)" -ForegroundColor Green

# 4. Compile Setup.exe embedding payload.cab as RCDATA
$setupName = "MostWanted-ReLifted-$Version-Setup.exe"
$setupExe  = Join-Path $OutputDir $setupName
$setupRes  = Join-Path $workDir 'setup.res'
$setupRc   = Join-Path $InstallerSrcDir 'setup.rc'
$setupCpp  = Join-Path $InstallerSrcDir 'setup_main.cpp'

$batSetup = Join-Path $workDir 'build_setup.cmd'
@"
@echo off
setlocal
call "$vcvars" >nul
if errorlevel 1 exit /b 20
set "PATH=$llvmBin;%PATH%"
rc /nologo /i "$workDir" /fo "$setupRes" "$setupRc"
if errorlevel 1 exit /b 21
clang++ -std=c++20 -O2 -fms-runtime-lib=static -DUNICODE -D_UNICODE -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH ^
  -I"$workDir" "$setupCpp" "$setupRes" -o "$setupExe" ^
  -Wl,/SUBSYSTEM:WINDOWS -lcomctl32 -lcabinet -lole32 -lshell32 -ladvapi32 -lgdi32 -luser32 -luuid
if errorlevel 1 exit /b 22
"@ | Set-Content -LiteralPath $batSetup -Encoding ASCII

Write-Host ">> Compiling $setupName..." -ForegroundColor Cyan
& cmd.exe /c $batSetup
if ($LASTEXITCODE -ne 0) { throw "Failed to compile $setupName (exit $LASTEXITCODE)" }

# 5. Verify Setup.exe has ZERO non-system DLL dependencies
$readobj = Join-Path $llvmBin 'llvm-readobj.exe'
$imports = & $readobj --coff-imports $setupExe | Select-String '^\s*Name:\s*(.+)$' | ForEach-Object { $_.Matches[0].Groups[1].Value.Trim() }
$badImports = $imports | Where-Object { $_ -match '^(MSVCP|VCRUNTIME|CONCRT)' }
if ($badImports) {
    throw "Setup.exe must not depend on MSVC runtime DLLs, found: $($badImports -join ', ')"
}

# 6. Write SHA-256 checksum and clean up temp workDir
$hash = (Get-FileHash -LiteralPath $setupExe -Algorithm SHA256).Hash.ToLowerInvariant()
$size = (Get-Item -LiteralPath $setupExe).Length
$shaPath = $setupExe + '.sha256'
"$hash  $setupName" | Set-Content -LiteralPath $shaPath -Encoding UTF8

Remove-Item -LiteralPath $workDir -Recurse -Force

Write-Host ""
Write-Host ("Installer built and verified OK: {0} ({1:N2} MB, SHA256={2})" -f $setupName, ($size / 1MB), $hash) -ForegroundColor Green
Write-Host "  Output:   $setupExe"
Write-Host "  Checksum: $shaPath"
Write-Host "  Imports:  $($imports -join ', ')"
