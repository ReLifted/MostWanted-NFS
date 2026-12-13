param(
    [string]$RepoRoot = '',
    [string]$OutputDir = '',
    [string]$Version = '0.1.0'
)

$ErrorActionPreference = 'Stop'
if (-not $RepoRoot) {
    $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
}
if (-not $OutputDir) {
    if (Test-Path -LiteralPath 'D:\ReLifted\MostWanted-local') {
        $OutputDir = 'D:\ReLifted\MostWanted-local\build\public-release'
    } else {
        $OutputDir = Join-Path ([System.IO.Path]::GetTempPath()) 'relifted-public-release'
    }
}
if (Test-Path -LiteralPath 'D:\ReLifted\MostWanted-local\tmp') {
    $env:TEMP = 'D:\ReLifted\MostWanted-local\tmp'
    $env:TMP  = $env:TEMP
}

# Explicit allowlist of tracked top-level files and directories eligible for public redistribution.
# Game modules (nfsmw_*.dll), executables (.exe), shaders (.nfsp), ISO/XEX, generated/, assets/, saves/, logs/
# are NEVER included and are also explicitly verified absent after unpacking.
$allowlistRoots = @(
    '.gitattributes',
    '.github',
    '.gitignore',
    '.githooks',
    'Build-ReLifted.bat',
    'LICENSE',
    'PLAN.md',
    'README.md',
    'THIRD_PARTY_NOTICES.md',
    'UPSTREAM_PROVENANCE.md',
    'app',
    'docs',
    'sdk',
    'shaders',
    'tools'
)

$forbiddenExtensions = @('.iso','.xex','.nfsp','.dll','.exe','.wmv','.bin','.dmp','.sav','.7z','.zip','.pdb')
$forbiddenPathRegex  = '(^|/)(generated|assets|saves|profiles|logs|build|copias_literales|Movies|NFS)(/|$)'

Push-Location $RepoRoot
try {
    $gitCommit = (git rev-parse --short HEAD).Trim()
    $tracked = @(git ls-files)
} finally {
    Pop-Location
}

$selected = New-Object System.Collections.Generic.List[string]
foreach ($rel in $tracked) {
    $top = ($rel -split '/')[0]
    if ($allowlistRoots -notcontains $top) { continue }
    $ext = [System.IO.Path]::GetExtension($rel).ToLowerInvariant()
    if ($forbiddenExtensions -contains $ext) {
        throw "Refusing to package forbidden binary/asset extension: $rel"
    }
    if ($rel -match $forbiddenPathRegex) {
        throw "Refusing to package forbidden directory entry: $rel"
    }
    $selected.Add($rel)
}

if ($selected.Count -eq 0) { throw 'Allowlist matched 0 tracked files.' }

New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
$stageDir   = Join-Path $OutputDir "stage-$Version"
$inspectDir = Join-Path $OutputDir "inspect-$Version"
$zipName    = "MostWanted-ReLifted-Source-$Version-$gitCommit.zip"
$zipPath    = Join-Path $OutputDir $zipName

if (Test-Path -LiteralPath $stageDir)   { Remove-Item -LiteralPath $stageDir -Recurse -Force }
if (Test-Path -LiteralPath $inspectDir) { Remove-Item -LiteralPath $inspectDir -Recurse -Force }
if (Test-Path -LiteralPath $zipPath)    { Remove-Item -LiteralPath $zipPath -Force }
New-Item -ItemType Directory -Path $stageDir -Force | Out-Null

$sums = New-Object System.Collections.Generic.List[string]
foreach ($rel in $selected) {
    $srcFile = Join-Path $RepoRoot ($rel -replace '/','\')
    $dstFile = Join-Path $stageDir ($rel -replace '/','\')
    $dstParent = Split-Path -Parent $dstFile
    if (-not (Test-Path -LiteralPath $dstParent)) {
        New-Item -ItemType Directory -Path $dstParent -Force | Out-Null
    }
    Copy-Item -LiteralPath $srcFile -Destination $dstFile -Force
    $h = (Get-FileHash -LiteralPath $dstFile -Algorithm SHA256).Hash.ToLowerInvariant()
    $sums.Add("$h  $rel")
}

$sumsPath = Join-Path $stageDir 'SHA256SUMS.txt'
$sums | Set-Content -LiteralPath $sumsPath -Encoding UTF8

$manifest = [ordered]@{
    product = 'Most Wanted ReLifted'
    package_type = 'public-source-and-tools-only'
    version = $Version
    git_commit = $gitCommit
    generated_utc = (Get-Date).ToUniversalTime().ToString('o')
    license = 'GPL-3.0-only'
    third_party_notices = 'THIRD_PARTY_NOTICES.md'
    file_count = $selected.Count
    contains_game_assets = $false
    contains_compiled_binaries = $false
    toolchain_requirements = [ordered]@{
        os = 'Windows 10/11 x64'
        compiler = 'LLVM/Clang 20.1.8 + MSVC Build Tools'
        cmake = 'CMake 3.28+ & Ninja'
        vulkan_sdk = 'Vulkan SDK 1.4+'
        python = 'Python 3.10+'
    }
}
$manifestPath = Join-Path $stageDir 'PACKAGE_MANIFEST.json'
$manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

# Create ZIP archive
Compress-Archive -Path (Join-Path $stageDir '*') -DestinationPath $zipPath -CompressionLevel Optimal
$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$zipSize = (Get-Item -LiteralPath $zipPath).Length

# Inspect unpacked ZIP strictly to confirm zero forbidden artifacts leaked in
Expand-Archive -LiteralPath $zipPath -DestinationPath $inspectDir -Force
$unpacked = @(Get-ChildItem -LiteralPath $inspectDir -Recurse -File)
foreach ($f in $unpacked) {
    $rel = $f.FullName.Substring($inspectDir.Length + 1).Replace('\','/')
    $ext = $f.Extension.ToLowerInvariant()
    if ($forbiddenExtensions -contains $ext) { throw "Unpacked package leaked forbidden extension: $rel" }
    if ($rel -match $forbiddenPathRegex)     { throw "Unpacked package leaked forbidden path: $rel" }
}
# Verify SHA256SUMS inside unpacked package
foreach ($line in (Get-Content -LiteralPath (Join-Path $inspectDir 'SHA256SUMS.txt') -Encoding UTF8)) {
    if (-not $line.Trim()) { continue }
    $parts = $line -split '  ', 2
    $expected = $parts[0].Trim().ToLowerInvariant()
    $rel = $parts[1].Trim()
    $actual = (Get-FileHash -LiteralPath (Join-Path $inspectDir ($rel -replace '/','\')) -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $expected) { throw "Checksum mismatch in unpacked package for $rel" }
}

# Clean up temporary stage/inspect folders, keep final ZIP + checksum file
Remove-Item -LiteralPath $stageDir -Recurse -Force
Remove-Item -LiteralPath $inspectDir -Recurse -Force
"$zipHash  $zipName" | Set-Content -LiteralPath ($zipPath + '.sha256') -Encoding UTF8

Write-Output ("Public package verified OK: {0} ({1} bytes, {2} tracked files, SHA256={3})" -f $zipName,$zipSize,$selected.Count,$zipHash)
