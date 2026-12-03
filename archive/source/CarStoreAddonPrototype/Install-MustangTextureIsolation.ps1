param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check',
    [switch] $Commit
)

$ErrorActionPreference = 'Stop'
if ($Commit -and $Mode -ne 'Install') { throw '-Commit requires -Mode Install.' }

$game = 'C:\Games\NFSU Graphics Menu Test'
$repo = Split-Path -Parent $PSScriptRoot
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$expectedExe = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$files = @(
    [pscustomobject]@{
        Name = 'MustangTextures'
        Target = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
        Before = Join-Path $assets 'TEXTURES.with-headlight.BIN'
        After = Join-Path $assets 'TEXTURES.isolated.BIN'
        BeforeHash = 'F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814'
        AfterHash = '52DE8062B41D0C583E8F1B71CD22B9B9F0F517BB7C20C063486D1A70958013A1'
    },
    [pscustomobject]@{
        Name = 'MustangGeometry'
        Target = Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
        Before = Join-Path $assets 'GEOMETRY.with-wheel-headlight-bumper.BIN'
        After = Join-Path $assets 'GEOMETRY.isolated.BIN'
        BeforeHash = 'DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93'
        AfterHash = '890DE460A69767AED50C0468C3CDC80BBFCAD0C9DBD1AD84C15038209EB9F7CF'
    }
)

function Assert-Hash([string] $Path, [string] $Hash) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "File missing: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Hash) { throw "Unexpected SHA-256: $Path $actual" }
}

function Assert-Closed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
        throw 'Close Speed.exe before changing the test game.'
    }
}

function Replace-Verified([string] $Target, [byte[]] $Bytes, [string] $Expected, [string] $Desired) {
    $stage = Join-Path (Split-Path -Parent $Target) ('mustang-isolation-' + [Guid]::NewGuid().ToString('N') + '.stage')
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

Assert-Hash (Join-Path $game 'Speed.exe') $expectedExe
foreach ($file in $files) {
    Assert-Hash $file.Before $file.BeforeHash
    Assert-Hash $file.After $file.AfterHash
    $file | Add-Member -NotePropertyName CurrentHash -NotePropertyValue (Get-FileHash -LiteralPath $file.Target -Algorithm SHA256).Hash
    if ($file.CurrentHash -notin @($file.BeforeHash, $file.AfterHash)) {
        throw "Unexpected installed $($file.Name) hash: $($file.CurrentHash)"
    }
}

$desiredSide = if ($Mode -eq 'Rollback') { 'Before' } else { 'After' }
$pending = @($files | Where-Object { $_.($desiredSide + 'Hash') -ne $_.CurrentHash })
if ($Mode -eq 'Check') {
    foreach ($file in $files) { "$($file.Name) current=$($file.CurrentHash)" }
    "CHECK_OK pending=$($pending.Count)"
    return
}

Assert-Closed
if ($Commit) {
    $paths = @(
        'NikkiInspect/IsolateMustangTextureBanks.cs',
        'CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.with-headlight.BIN',
        'CarStoreAddonPrototype/artifacts/Mustang/GEOMETRY.with-wheel-headlight-bumper.BIN',
        'CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.isolated.BIN',
        'CarStoreAddonPrototype/artifacts/Mustang/GEOMETRY.isolated.BIN',
        'CarStoreAddonPrototype/Build-MustangTextureIsolation.ps1',
        'CarStoreAddonPrototype/Install-MustangTextureIsolation.ps1',
        'CarStoreAddonPrototype/MUSTANG_TEXTURE_ISOLATION_2026-12-02.md'
    )
    $git = @('-c', ('safe.directory=' + $repo), '-C', $repo)
    & git @git add -- $paths
    if ($LASTEXITCODE -ne 0) { throw 'Git add failed; no game file was changed.' }
    & git @git diff --cached --quiet -- $paths
    if ($LASTEXITCODE -eq 1) {
        & git @git -c user.name=Codex -c user.email=codex@localhost commit --only -m 'Isolate Mustang texture resources from Sentra bank' -- $paths
        if ($LASTEXITCODE -ne 0) { throw 'Git commit failed; no game file was changed.' }
    } elseif ($LASTEXITCODE -ne 0) {
        throw 'Git diff failed; no game file was changed.'
    }
}

$changed = [Collections.Generic.List[object]]::new()
try {
    foreach ($file in $pending) {
        $destinationHash = $file.($desiredSide + 'Hash')
        $bytes = [IO.File]::ReadAllBytes($file.$desiredSide)
        $original = [IO.File]::ReadAllBytes($file.Target)
        Replace-Verified $file.Target $bytes $file.CurrentHash $destinationHash
        $changed.Add([pscustomobject]@{ Target = $file.Target; Original = $original; Hash = $file.CurrentHash; InstalledHash = $destinationHash })
        "VERIFIED $($file.Name) $destinationHash"
    }
} catch {
    $failure = $_
    for ($i = $changed.Count - 1; $i -ge 0; $i--) {
        $file = $changed[$i]
        try { Replace-Verified $file.Target $file.Original $file.InstalledHash $file.Hash }
        catch { Write-Warning "Rollback failed for $($file.Target): $_" }
    }
    throw $failure
}

if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK' }
