# Resolve the exact launcher release at build time. Players never need GitHub credentials.
function Copy-ReLiftedLauncher {
    param([string]$RepoRoot, [string]$Destination, [switch]$Installer)
    if ($Installer) {
        $name = 'ReLifted-Launcher-0.1.2-win-x64-Setup.exe'
        $hash = '0e3c980a824890a83577d26565a8c1f1916a7f17d8fbc1047b4a7c642dfa2473'
        $output = 'ReLiftedLauncherSetup.exe'
    } else {
        $name = 'ReLiftedLauncher.exe'
        $hash = '907d835579fbf3f0696c06412ee591e76ede081f8aac547f8d80393332f65b4a'
        $output = $name
    }
    $artifacts = $env:RELIFTED_LAUNCHER_DIR
    if (!$artifacts) { $artifacts = Join-Path (Split-Path -Parent $RepoRoot) 'ReLifted Launcher\artifacts' }
    $source = Join-Path $artifacts $name
    if (!$Installer -and !(Test-Path -LiteralPath $source)) {
        $source = Join-Path $artifacts "portable-win-x64\$name"
    }
    if (!(Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Missing $name. Set RELIFTED_LAUNCHER_DIR to the v0.1.2 release assets directory."
    }
    if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $hash) {
        throw "Invalid SHA-256 for $source. Use the original ReLifted Launcher v0.1.2 release."
    }
    Copy-Item -LiteralPath $source -Destination (Join-Path $Destination $output) -Force
}

function Add-MostWantedLauncher {
    param([string]$RepoRoot, [string]$Destination, [string]$Version, [string]$Edition, [switch]$Installer)
    $data = Join-Path $Destination 'data'
    Copy-ReLiftedLauncher -RepoRoot $RepoRoot -Destination $data -Installer:$Installer
    foreach ($asset in 'arte\logo-mw.png', 'nfsmw.ico') {
        Copy-Item -LiteralPath (Join-Path $RepoRoot "app\resources\$asset") -Destination $data -Force
    }
    $manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'most-wanted.manifest.json') -Raw | ConvertFrom-Json
    $manifest.packageVersion = $Version
    $manifest.editionId = if ($Edition -eq 'usa') { 'ntsc-u' } else { "pal-$Edition" }
    [IO.File]::WriteAllText((Join-Path $Destination 'relifted.game.json'), ($manifest | ConvertTo-Json -Depth 10))
}
