# Vendored from ReLifted Launcher alongside the reviewed launcher-release.json.
function Resolve-ReLiftedAsset {
    param([ValidateSet('setup','launcher')][string]$Kind)
    $release = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'launcher-release.json') -Raw | ConvertFrom-Json
    $folder = "ReLifted-Launcher-$($release.version)-$($release.runtime)"
    $asset = $release.$Kind
    $directory = $env:RELIFTED_LAUNCHER_DIR
    if (!$directory) {
        $parent = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
        $directory = Join-Path $parent "ReLifted Launcher\artifacts\$folder"
        if (!(Test-Path -LiteralPath $directory -PathType Container)) {
            $directory = Join-Path (Split-Path -Parent $parent) "ReLifted Launcher\artifacts\$folder"
        }
    }
    $source = Join-Path $directory $asset.file
    if (!(Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Missing $($asset.file). Set RELIFTED_LAUNCHER_DIR to the verified $folder release directory."
    }
    if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $asset.sha256) {
        throw "Unexpected SHA-256 for $source. Use the reviewed $folder release."
    }
    return $source
}

function Copy-ReLiftedLauncher {
    param([string]$Destination, [switch]$Installer)
    $marker = Join-Path $Destination 'relifted.portable'
    if ($Installer) {
        if ((Test-Path -LiteralPath $marker) -or (Test-Path -LiteralPath (Join-Path $Destination 'ReLiftedLauncher.exe'))) {
            throw 'An installed game cannot ship a private launcher. Use a clean staging directory.'
        }
        $source = Resolve-ReLiftedAsset setup
        $name = 'ReLiftedLauncherSetup.exe'
    } else {
        if (Test-Path -LiteralPath (Join-Path $Destination 'ReLiftedLauncherSetup.exe')) {
            throw 'A portable game cannot ship launcher setup. Use a clean staging directory.'
        }
        $source = Resolve-ReLiftedAsset launcher
        $name = 'ReLiftedLauncher.exe'
    }
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    Copy-Item -LiteralPath $source -Destination (Join-Path $Destination $name) -Force
    if (!$Installer) { New-Item -ItemType File -Path $marker -Force | Out-Null }
}

function Register-ReLiftedGame {
    param([string]$Manifest)
    $manifestPath = (Resolve-Path -LiteralPath $Manifest -ErrorAction Stop).Path
    $installed = Join-Path $env:LOCALAPPDATA 'ReLifted\Launcher\ReLiftedLauncher.exe'
    $release = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'launcher-release.json') -Raw | ConvertFrom-Json
    $installer = $null
    if (Test-Path -LiteralPath $installed -PathType Leaf) {
        $current = [version](Get-Item -LiteralPath $installed).VersionInfo.FileVersion
        $pinned = [version]"$($release.version).0"
        if ($current -eq $pinned -and (Get-FileHash -LiteralPath $installed).Hash -ne $release.launcher.sha256) {
            throw "Conflicting ReLifted Launcher $current. Install a newer official release to repair it."
        }
        if ($current -ge $pinned) { $installer = $installed }
    }
    if (!$installer) { $installer = Resolve-ReLiftedAsset setup }
    $result = Start-Process -FilePath $installer -ArgumentList @('--install-game', """$manifestPath""") -WindowStyle Hidden -Wait -PassThru
    if ($result.ExitCode -ne 0) { throw "Launcher registration failed (exit $($result.ExitCode)). Repair ReLifted Launcher and retry." }
}

function New-ReLiftedStarter {
    param([string]$Destination, [string]$Icon)
    $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    & $csc /nologo /target:winexe /platform:x64 /optimize+ "/out:$Destination" "/win32icon:$Icon" `
        /reference:System.Windows.Forms.dll (Join-Path $PSScriptRoot 'GameStarter.cs')
    if ($LASTEXITCODE -ne 0) { throw 'Game starter compilation failed.' }
}
