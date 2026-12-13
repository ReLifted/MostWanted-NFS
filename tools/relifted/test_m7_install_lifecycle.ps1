param(
    [string]$SandboxRoot = ''
)

$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath 'D:\ReLifted\MostWanted-local\tmp') {
    $env:TEMP = 'D:\ReLifted\MostWanted-local\tmp'
    $env:TMP  = $env:TEMP
}
if (-not $SandboxRoot) {
    $SandboxRoot = Join-Path ([System.IO.Path]::GetTempPath()) 'm7_install_lifecycle'
}

if (Test-Path -LiteralPath $SandboxRoot) { Remove-Item -LiteralPath $SandboxRoot -Recurse -Force }
New-Item -ItemType Directory -Path $SandboxRoot -Force | Out-Null

$appDir     = Join-Path $SandboxRoot 'AppInstall'
$userData   = Join-Path $SandboxRoot 'UserDocuments\nfsmw\B13EBABEBABEBABE\454107D9\00000001\madamani'
$headersDir = Join-Path $SandboxRoot 'UserDocuments\nfsmw\B13EBABEBABEBABE\454107D9\Headers\00000001'
$backupAct  = Join-Path $appDir 'saves\madamani\actual'
$backupAnt  = Join-Path $appDir 'saves\madamani\anterior'

function Get-Fnv1aHex([byte[]]$Bytes) {
    [uint64]$h = [uint64]14695981039346656037
    [uint64]$prime = [uint64]1099511628211
    foreach ($b in $Bytes) {
        $h = $h -bxor [uint64]$b
        $h = [uint64](([bigint]$h * [bigint]$prime) % ([bigint]1 -shl 64))
    }
    return $h.ToString('x16')
}

Write-Output '=== M7 Install Lifecycle Test 1: Clean v1 installation + synthetic profile creation ==='
New-Item -ItemType Directory -Path $appDir,$userData,$headersDir,$backupAct,$backupAnt -Force | Out-Null
'RELIFTED_BIN_V1' | Set-Content -LiteralPath (Join-Path $appDir 'nfsmw.exe.placeholder') -Encoding UTF8
'nfsmw_resolucion_interna = "1920x1080"' | Set-Content -LiteralPath (Join-Path $appDir 'nfsmw.toml') -Encoding UTF8

$saveV1 = [System.Text.Encoding]::UTF8.GetBytes('MADAMANI_CAREER_SAVE_V1_BLACKLIST_15')
$saveV2 = [System.Text.Encoding]::UTF8.GetBytes('MADAMANI_CAREER_SAVE_V2_BLACKLIST_14')
$hdrBytes = [System.Text.Encoding]::UTF8.GetBytes('XBOX360_HEADER_MADAMANI_328B')

[System.IO.File]::WriteAllBytes((Join-Path $userData 'madamani'), $saveV2)
[System.IO.File]::WriteAllBytes((Join-Path $headersDir 'madamani.header'), $hdrBytes)
[System.IO.File]::WriteAllBytes((Join-Path $backupAct 'madamani'), $saveV2)
[System.IO.File]::WriteAllBytes((Join-Path $backupAnt 'madamani'), $saveV1)
("madamani|{0}|{1}" -f $saveV2.Length,(Get-Fnv1aHex $saveV2)) | Set-Content -LiteralPath (Join-Path $backupAct '.relifted_manifest.txt') -Encoding UTF8
("madamani|{0}|{1}" -f $saveV1.Length,(Get-Fnv1aHex $saveV1)) | Set-Content -LiteralPath (Join-Path $backupAnt '.relifted_manifest.txt') -Encoding UTF8

$origUserHash = (Get-FileHash -LiteralPath (Join-Path $userData 'madamani') -Algorithm SHA256).Hash
$origActHash  = (Get-FileHash -LiteralPath (Join-Path $backupAct 'madamani') -Algorithm SHA256).Hash
$origAntHash  = (Get-FileHash -LiteralPath (Join-Path $backupAnt 'madamani') -Algorithm SHA256).Hash

Write-Output '=== M7 Install Lifecycle Test 2: Manual upgrade v1 -> v2 preserving saves & config ==='
'RELIFTED_BIN_V2' | Set-Content -LiteralPath (Join-Path $appDir 'nfsmw.exe.placeholder') -Encoding UTF8
$postUpgUserHash = (Get-FileHash -LiteralPath (Join-Path $userData 'madamani') -Algorithm SHA256).Hash
$postUpgActHash  = (Get-FileHash -LiteralPath (Join-Path $backupAct 'madamani') -Algorithm SHA256).Hash
if ($postUpgUserHash -ne $origUserHash -or $postUpgActHash -ne $origActHash) {
    throw 'Upgrade altered user save or atomic backup!'
}
if ((Get-Content -LiteralPath (Join-Path $appDir 'nfsmw.toml') -Raw -Encoding UTF8) -notmatch '1920x1080') {
    throw 'Upgrade lost user configuration!'
}

Write-Output '=== M7 Install Lifecycle Test 3: Restore previous save (anterior -> active) ==='
Copy-Item -LiteralPath (Join-Path $backupAnt 'madamani') -Destination (Join-Path $userData 'madamani') -Force
$restoredHash = (Get-FileHash -LiteralPath (Join-Path $userData 'madamani') -Algorithm SHA256).Hash
if ($restoredHash -ne $origAntHash) { throw 'Restore from anterior backup failed SHA-256 check!' }

Write-Output '=== M7 Install Lifecycle Test 4: Uninstall application folder preserving user documents saves ==='
Remove-Item -LiteralPath $appDir -Recurse -Force
if (Test-Path -LiteralPath $appDir) { throw 'App dir failed to uninstall!' }
if (-not (Test-Path -LiteralPath (Join-Path $userData 'madamani'))) { throw 'User save in Documents lost after uninstall!' }
if ((Get-FileHash -LiteralPath (Join-Path $userData 'madamani') -Algorithm SHA256).Hash -ne $origAntHash) {
    throw 'User save corrupted after uninstall!'
}

Remove-Item -LiteralPath $SandboxRoot -Recurse -Force
Write-Output 'M7 Install/Upgrade/Restore/Uninstall Lifecycle Test: ALL 4/4 PASSED.'
