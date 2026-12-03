param(
    [Parameter(Mandatory)]
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode
)
$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$scripts = Join-Path $game 'scripts'
$target = Join-Path $scripts 'AcuraRenderNullGuard.asi'
$candidate = Join-Path $PSScriptRoot 'artifacts\AcuraRenderNullGuard.asi'
$hash = '8E76A7EA8032B23061F9226402BBB4FE37D82369DE69C62EA09DE46485C6FCB6'
$previousHash = 'C1FB6C4AF579EF42DB5B6A28708D68514D80ABF90571E7D76FE34FD10376F3EA'

function Assert-Hash([string] $Path, [string] $Expected) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf) -or
        (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Expected) {
        throw "Unexpected file or SHA-256: $Path"
    }
}
function Assert-Game {
    Assert-Hash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
    Assert-Hash (Join-Path $scripts 'CarStoreAddonPrototype.asi') 'B0A55FD229B331D68480C9FB4188A0368B777B283D53DAE9DF0B916480429565'
    Assert-Hash (Join-Path $scripts 'AddonPresentationFix.asi') 'C15181A0A790B2386B8132B7ACA50E321050C509BBC1F14200727E3AC65CDC77'
    Assert-Hash $candidate $hash
}
Assert-Game
$current = if (Test-Path -LiteralPath $target -PathType Leaf) { (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash } else { 'ABSENT' }
if ($current -notin @('ABSENT', $previousHash, $hash)) { throw "Unexpected installed guard: $current" }
if ($Mode -eq 'Check') { "CHECK_OK installed=$($current -eq $hash) current=$current candidate=$hash"; return }
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before changing scripts.' }
if ($Mode -eq 'Install') {
    if ($current -eq $hash) { "ALREADY_INSTALLED $hash"; return }
    $stage = Join-Path $scripts ("AcuraRenderNullGuard.$PID.stage")
    try {
        [IO.File]::Copy($candidate, $stage)
        Assert-Hash $stage $hash
        if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe started during staging.' }
        if ($current -eq 'ABSENT') {
            if (Test-Path -LiteralPath $target) { throw 'Target appeared during installation.' }
            [IO.File]::Move($stage, $target)
        } else {
            Assert-Hash $target $previousHash
            [IO.File]::Replace($stage, $target, [NullString]::Value)
        }
        Assert-Hash $target $hash
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
    }
    "INSTALL_OK guardHash=$hash"
} else {
    if ($current -eq 'ABSENT') { 'ALREADY_ROLLED_BACK'; return }
    if ($current -notin @($previousHash, $hash)) { throw "Unexpected installed guard: $current" }
    Remove-Item -LiteralPath $target -Force
    if (Test-Path -LiteralPath $target) { throw 'Rollback verification failed.' }
    'ROLLBACK_OK'
}
