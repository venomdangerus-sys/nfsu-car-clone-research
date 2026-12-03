param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$sentraHash = 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090'
$files = @(
    [pscustomobject]@{
        Target = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
        Before = Join-Path $assets 'TEXTURES.sentra-alias.BIN'
        After = Join-Path $assets 'TEXTURES.badging-alias.BIN'
        BeforeHash = 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081'
        AfterHash = '3E4C36F42E569C40CC69E1084A3800544E5312B75ED471BD77448062DA040278'
    },
    [pscustomobject]@{
        Target = Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
        Before = Join-Path $assets 'GEOMETRY.mesh-isolated.BIN'
        After = Join-Path $assets 'GEOMETRY.badging-alias.BIN'
        BeforeHash = '0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC'
        AfterHash = '449AD1C6FE30942AB7711387A29833FA137FBFD1E7807DDBF8E694BD47BB1348'
    }
)

function Assert-Hash([string] $Path, [string] $Hash) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Hash) { throw "Unexpected SHA-256: $Path $actual" }
}
function Assert-Closed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing Mustang assets.' }
}
function Replace-Verified([string] $Target, [byte[]] $Bytes, [string] $Expected, [string] $Desired) {
    $stage = Join-Path (Split-Path -Parent $Target) ('mustang-badging-' + [Guid]::NewGuid().ToString('N') + '.stage')
    try {
        [IO.File]::WriteAllBytes($stage, $Bytes)
        Assert-Hash $stage $Desired
        Assert-Closed
        Assert-Hash $Target $Expected
        [IO.File]::Replace($stage, $Target, [NullString]::Value)
        Assert-Hash $Target $Desired
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
    }
}

Assert-Hash (Join-Path $game 'Speed.exe') $exeHash
Assert-Hash (Join-Path $game 'CARS\SENTRA\TEXTURES.BIN') $sentraHash
foreach ($file in $files) {
    Assert-Hash $file.Before $file.BeforeHash
    Assert-Hash $file.After $file.AfterHash
    $file | Add-Member -NotePropertyName CurrentHash -NotePropertyValue (Get-FileHash -LiteralPath $file.Target -Algorithm SHA256).Hash
    if ($file.CurrentHash -notin @($file.BeforeHash, $file.AfterHash)) {
        throw "Unexpected installed Mustang asset: $($file.Target) $($file.CurrentHash)"
    }
}
$desiredSide = if ($Mode -eq 'Rollback') { 'Before' } else { 'After' }
$pending = @($files | Where-Object { $_.($desiredSide + 'Hash') -ne $_.CurrentHash })
if ($Mode -eq 'Check') {
    foreach ($file in $files) { "CURRENT $($file.Target) $($file.CurrentHash)" }
    "CHECK_OK pending=$($pending.Count)"
    return
}
Assert-Closed
$changed = [Collections.Generic.List[object]]::new()
try {
    foreach ($file in $pending) {
        $original = [IO.File]::ReadAllBytes($file.Target)
        $newHash = $file.($desiredSide + 'Hash')
        Replace-Verified $file.Target ([IO.File]::ReadAllBytes($file.$desiredSide)) $file.CurrentHash $newHash
        $changed.Add([pscustomobject]@{ Target = $file.Target; Original = $original; OldHash = $file.CurrentHash; NewHash = $newHash })
        "VERIFIED $($file.Target) $newHash"
    }
} catch {
    $failure = $_
    for ($i = $changed.Count - 1; $i -ge 0; $i--) {
        $file = $changed[$i]
        try { Replace-Verified $file.Target $file.Original $file.NewHash $file.OldHash }
        catch { Write-Warning "Rollback failed for $($file.Target): $_" }
    }
    throw $failure
}
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK' }
