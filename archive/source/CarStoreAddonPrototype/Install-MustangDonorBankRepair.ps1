param(
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode = 'Check'
)
$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$expectedSentraTexture = 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090'
$expectedSentraGeometry = '8C8995CF28BFE75DAD0F5B00B271ABB6AD506970F6D27DFBE99D20C6FDDF5CD4'
$files = @(
    [pscustomobject]@{
        Name = 'MustangTextures'
        Target = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
        Before = Join-Path $assets 'TEXTURES.no-donor.BIN'
        After = Join-Path $assets 'TEXTURES.donor-bank-repair.BIN'
        BeforeHash = '5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C'
        AfterHash = 'A11AFCC878E3505B7F4EFEB2D099FECF690996577C60AE3F6EBB6AB003ACCE00'
    },
    [pscustomobject]@{
        Name = 'MustangGeometry'
        Target = Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
        Before = Join-Path $assets 'GEOMETRY.mesh-isolated.BIN'
        After = Join-Path $assets 'GEOMETRY.donor-bank-repair.BIN'
        BeforeHash = '0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC'
        AfterHash = '76A55F411E64BD34C68FCBE63AB660B7A0E30BF053CC6976F113AAF3A81C5085'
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
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before changing Mustang files.' }
}
Assert-Hash (Join-Path $game 'Speed.exe') $exeHash
Assert-Hash (Join-Path $game 'CARS\SENTRA\TEXTURES.BIN') $expectedSentraTexture
Assert-Hash (Join-Path $game 'CARS\SENTRA\GEOMETRY.BIN') $expectedSentraGeometry
foreach ($file in $files) {
    Assert-Hash $file.Before $file.BeforeHash
    Assert-Hash $file.After $file.AfterHash
    $file | Add-Member -NotePropertyName CurrentHash -NotePropertyValue (Get-Sha256 $file.Target)
    if ($file.CurrentHash -notin @($file.BeforeHash, $file.AfterHash)) {
        throw "Unexpected installed $($file.Name) hash: $($file.CurrentHash)"
    }
}
$desiredSide = if ($Mode -eq 'Rollback') { 'Before' } else { 'After' }
$pending = @($files | Where-Object { $_.CurrentHash -ne $_.($desiredSide + 'Hash') })
if ($Mode -eq 'Check') {
    foreach ($file in $files) { "$($file.Name) current=$($file.CurrentHash)" }
    "CHECK_OK pending=$($pending.Count) mode=$Mode"
    return
}
Assert-GameClosed
$changed = [Collections.Generic.List[object]]::new()
try {
    foreach ($file in $pending) {
        Assert-GameClosed
        $source = $file.$desiredSide
        $desiredHash = $file.($desiredSide + 'Hash')
        $stage = Join-Path (Split-Path -Parent $file.Target) ('mustang-repair-' + [Guid]::NewGuid().ToString('N') + '.stage')
        $rescue = Join-Path (Split-Path -Parent $file.Target) ('mustang-repair-' + [Guid]::NewGuid().ToString('N') + '.rescue')
        try {
            [IO.File]::Copy($source, $stage, $false)
            Assert-Hash $stage $desiredHash
            Assert-Hash $file.Target $file.CurrentHash
            Assert-GameClosed
            [IO.File]::Replace($stage, $file.Target, $rescue)
            $changed.Add([pscustomobject]@{ Target=$file.Target; Rescue=$rescue; OldHash=$file.CurrentHash; NewHash=$desiredHash })
            Assert-Hash $file.Target $desiredHash
            "VERIFIED $($file.Name) $desiredHash"
        } finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
        }
    }
} catch {
    $failure = $_
    for ($i = $changed.Count - 1; $i -ge 0; $i--) {
        $entry = $changed[$i]
        try {
            $discard = Join-Path (Split-Path -Parent $entry.Target) ('mustang-repair-rollback-' + [Guid]::NewGuid().ToString('N') + '.discard')
            [IO.File]::Replace($entry.Rescue, $entry.Target, $discard)
            Assert-Hash $entry.Target $entry.OldHash
            if (Test-Path -LiteralPath $discard) { Remove-Item -LiteralPath $discard -Force }
        } catch { Write-Warning "Automatic rollback failed for $($entry.Target): $_" }
    }
    throw $failure
}
foreach ($entry in $changed) {
    if (Test-Path -LiteralPath $entry.Rescue) { Remove-Item -LiteralPath $entry.Rescue -Force }
}
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK' }
