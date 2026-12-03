param(
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode = 'Check',
    [switch] $Commit
)
$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$target = Join-Path $game 'scripts\CarStoreAddonPrototype.asi'
$old = Join-Path $PSScriptRoot 'artifacts\CarStoreAddonPrototype.asi'
$new = Join-Path $PSScriptRoot 'artifacts\CarStoreAddonPrototype.two-cars.asi'
$oldHash = '25F8612E61C4FC8725A0C091AA28E6EF77AC0528A40399ADB49FF3D06B085D54'
$previousTwoCarHash = 'B0A55FD229B331D68480C9FB4188A0368B777B283D53DAE9DF0B916480429565'
$newHash = 'E4D89F91670475D84E3E1475E83738A507551301A87D3498ED8BAE1405E45876'

function Assert-Hash([string] $Path, [string] $Hash) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf) -or
        (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash) {
        throw "Unexpected SHA-256 or missing file: $Path"
    }
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before changing the catalog.' }
Assert-Hash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
Assert-Hash (Join-Path $game 'Global\GlobalB.lzc') '6166C8EB6019C61444126D5D8DBD75D56AF9B9BE550003070ADBBC0DB8604952'
Assert-Hash (Join-Path $game 'scripts\RaceCarBridge.asi') 'E5EAE3ADA8ADEBBD2EE9F4EC718BA7602D929179217FFC2BAD99F55E3DFEA2B9'
Assert-Hash (Join-Path $game 'scripts\QuickRaceProfileNullGuard.asi') 'C9807C464A67E07E59DEE0F3E9EF4838B68205B88198987D07CFFCB60B1BB0F5'
Assert-Hash $old $oldHash
Assert-Hash $new $newHash
$current = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($current -notin @($oldHash, $previousTwoCarHash, $newHash)) { throw "Unexpected installed catalog ASI: $current" }
$desired = if ($Mode -eq 'Rollback') { $oldHash } else { $newHash }
if ($Mode -eq 'Check') { "CHECK_OK current=$current desired=$desired"; return }
if ($Commit) {
    if ($Mode -ne 'Install') { throw '-Commit requires -Mode Install.' }
    $repo = Split-Path -Parent $PSScriptRoot
    $gitArgs = @('-c', ('safe.directory=' + $repo), '-C', $repo)
    $paths = @(
        'CarStoreAddonPrototype/CarStoreAddonPrototype.two-cars.cpp',
        'CarStoreAddonPrototype/artifacts/CarStoreAddonPrototype.two-cars.asi',
        'CarStoreAddonPrototype/Install-TwoCarCatalog.ps1',
        'CarStoreAddonPrototype/TWO_CAR_CATALOG_RECOVERY_2026-12-02.md'
    )
    & git @gitArgs diff --quiet HEAD -- $paths
    if ($LASTEXITCODE -eq 1) {
        & git @gitArgs -c user.name=Codex -c user.email=codex@localhost commit --only -m 'Preserve special car selector key in the profile resolver' -- $paths
        if ($LASTEXITCODE -ne 0) { throw 'Catalog commit failed.' }
    } elseif ($LASTEXITCODE -ne 0) {
        throw 'Could not check catalog changes in Git.'
    }
}
if ($current -eq $desired) { "ALREADY_INSTALLED $desired"; return }
$source = if ($Mode -eq 'Rollback') { $old } else { $new }
$stage = Join-Path (Split-Path -Parent $target) ("CarStoreAddonPrototype.$PID.stage")
try {
    [IO.File]::Copy($source, $stage)
    Assert-Hash $stage $desired
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe started during staging.' }
    Assert-Hash $target $current
    [IO.File]::Replace($stage, $target, [NullString]::Value)
    Assert-Hash $target $desired
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
}
"INSTALL_OK catalogHash=$desired"
