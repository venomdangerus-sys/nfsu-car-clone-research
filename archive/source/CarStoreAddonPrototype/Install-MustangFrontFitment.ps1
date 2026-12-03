param(
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode = 'Check'
)
$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$files = @(
    [pscustomobject]@{
        Name='MustangFrontGeometry'; Target=Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
        Before=Join-Path $assets 'GEOMETRY.unified-bank.BIN'; After=Join-Path $assets 'GEOMETRY.front-fitment.BIN'
        BeforeHash='B050D94435C08067BFCD2279B050B9062139652FA466FB950FBCA780B29D9C45'
        AfterHash='A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10'
    },
    [pscustomobject]@{
        Name='MustangWheelHeight'; Target=Join-Path $game 'Global\GlobalB.lzc'
        Before=Join-Path $assets 'GlobalB.mesh-isolated.lzc'; After=Join-Path $assets 'GlobalB.front-fitment.lzc'
        BeforeHash='C96F8724C6A3C1CF75E2D09757494A28406CC4369DB46A7538B5893B8F4558A4'
        AfterHash='F23AAEE712E3DAF0F14218192906AA431DF9062662254E8F115CC3C696D57276'
    }
)
function Get-Sha256([string] $Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}
function Assert-Hash([string] $Path, [string] $Expected) {
    $actual = Get-Sha256 $Path
    if ($actual -ne $Expected) { throw "Unexpected SHA-256 for $Path : $actual" }
}
function Assert-GameClosed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing Mustang files.' }
}
Assert-Hash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$textureHash = Get-Sha256 (Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN')
if ($textureHash -notin @('90A6C79FAD808965AA7882C91E06456A8180F6ABE59316BDA4963D225064000A','321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D')) { throw "Unknown Mustang texture hash: $textureHash" }
Assert-Hash (Join-Path $game 'scripts\AddonPresentationFix.asi') '4D9B512813C67E3BA403EB22BE31DB3486D609E4F3869814F78FCC1E124DCC48'
Assert-Hash (Join-Path $game 'CARS\SENTRA\TEXTURES.BIN') 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090'
Assert-Hash (Join-Path $game 'CARS\SENTRA\GEOMETRY.BIN') '8C8995CF28BFE75DAD0F5B00B271ABB6AD506970F6D27DFBE99D20C6FDDF5CD4'
foreach ($file in $files) {
    Assert-Hash $file.Before $file.BeforeHash
    Assert-Hash $file.After $file.AfterHash
    $current = Get-Sha256 $file.Target
    if ($current -notin @($file.BeforeHash,$file.AfterHash)) { throw "Unknown installed $($file.Name) hash: $current" }
    $file | Add-Member -NotePropertyName CurrentHash -NotePropertyValue $current
}
$side = if ($Mode -eq 'Rollback') { 'Before' } else { 'After' }
$pending = @($files | Where-Object { $_.CurrentHash -ne $_.($side + 'Hash') })
if ($Mode -eq 'Check') {
    foreach ($file in $files) { "$($file.Name) current=$($file.CurrentHash)" }
    "CHECK_OK pending=$($pending.Count)"
    return
}
Assert-GameClosed
$changed = [Collections.Generic.List[object]]::new()
try {
    foreach ($file in $pending) {
        Assert-GameClosed
        $source = $file.$side
        $wanted = $file.($side + 'Hash')
        $parent = Split-Path -Parent $file.Target
        $stage = Join-Path $parent ('mustang-fitment-' + [Guid]::NewGuid().ToString('N') + '.stage')
        $rescue = Join-Path $parent ('mustang-fitment-' + [Guid]::NewGuid().ToString('N') + '.rescue')
        try {
            [IO.File]::Copy($source,$stage,$false)
            Assert-Hash $stage $wanted
            Assert-Hash $file.Target $file.CurrentHash
            Assert-GameClosed
            [IO.File]::Replace($stage,$file.Target,$rescue)
            $changed.Add([pscustomobject]@{Target=$file.Target; Rescue=$rescue; OldHash=$file.CurrentHash})
            Assert-Hash $file.Target $wanted
            "VERIFIED $($file.Name) $wanted"
        } finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
        }
    }
} catch {
    $failure = $_
    for ($i = $changed.Count - 1; $i -ge 0; $i--) {
        $entry = $changed[$i]
        try {
            $discard = Join-Path (Split-Path -Parent $entry.Target) ('mustang-fitment-rollback-' + [Guid]::NewGuid().ToString('N') + '.discard')
            [IO.File]::Replace($entry.Rescue,$entry.Target,$discard)
            Assert-Hash $entry.Target $entry.OldHash
            if (Test-Path -LiteralPath $discard) { Remove-Item -LiteralPath $discard -Force }
        } catch { Write-Warning "Rollback failed for $($entry.Target): $_" }
    }
    throw $failure
}
foreach ($entry in $changed) {
    if (Test-Path -LiteralPath $entry.Rescue) { Remove-Item -LiteralPath $entry.Rescue -Force }
}
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK frontFitment=1' }
