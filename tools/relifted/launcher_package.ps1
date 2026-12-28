. (Join-Path $PSScriptRoot '..\launcher_release.ps1')

function Add-MostWantedLauncher {
    param([string]$RepoRoot, [string]$Destination, [string]$Version, [string]$Edition, [switch]$Installer, [switch]$Portable)
    $data = Join-Path $Destination 'data'
    if ($Installer -and $Portable) { throw 'Choose either installer or portable packaging.' }
    if ($Installer -or $Portable) {
        Copy-ReLiftedLauncher -Destination $data -Installer:$Installer
    }
    foreach ($asset in 'arte\logo-mw.png', 'nfsmw.ico') {
        Copy-Item -LiteralPath (Join-Path $RepoRoot "app\resources\$asset") -Destination $data -Force
    }
    $manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'most-wanted.manifest.json') -Raw | ConvertFrom-Json
    $manifest.packageVersion = $Version
    $manifest.editionId = if ($Edition -eq 'usa') { 'ntsc-u' } elseif ($Edition -eq 'jpn') { 'ntsc-j' } else { "pal-$Edition" }
    [IO.File]::WriteAllText((Join-Path $Destination 'relifted.game.json'), ($manifest | ConvertTo-Json -Depth 10))
}
