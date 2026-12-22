$gameName = 'Most Wanted ReLifted'
$gameSlug = 'MostWanted'

function New-GamePayload {
    param($Root, $Stage, $Version, $RuntimeDir, $Edition)
    $workspace = Split-Path -Parent $Stage
    if (!$RuntimeDir -and (Test-Path -LiteralPath (Join-Path $Root "build\run-pc-$Edition\data\nfsmw.exe"))) {
        $RuntimeDir = Join-Path $Root "build\run-pc-$Edition"
    }
    & (Join-Path $PSScriptRoot 'relifted\build_installer.ps1') -RuntimeDir $RuntimeDir -Edition $Edition `
        -OutputDir $workspace -Version $Version -StageOnly
    $source = Join-Path $workspace "installer-work-$Version\stage"
    Copy-Item -LiteralPath (Join-Path $source "$gameName.exe"), (Join-Path $source 'relifted.game.json') -Destination $Stage
    $data = Join-Path $Stage 'data'
    Copy-Item -Path "$source\data\*" -Destination $data -Recurse
    foreach ($name in 'LICENSE','THIRD_PARTY_NOTICES.md','README.md') {
        Copy-Item -LiteralPath (Join-Path $source $name) -Destination $data
    }
}
