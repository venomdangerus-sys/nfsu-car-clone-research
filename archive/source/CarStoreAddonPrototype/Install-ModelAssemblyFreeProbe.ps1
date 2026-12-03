param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$repo = Split-Path -Parent $PSScriptRoot
$artifacts = Join-Path $PSScriptRoot 'artifacts'
$target = Join-Path $game 'scripts\ModelAssemblyProbe.asi'
$exe = Join-Path $game 'Speed.exe'
$baseline = Join-Path $artifacts 'ModelAssemblyProbe.before-free-probe.asi'
$candidate = Join-Path $artifacts 'ModelAssemblyProbe.asi'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$baselineHash = 'C4DBCF7970DC54D16A26B19793FC1F5C18B40B8429AEFB50C921D822EA08CFD8'
$candidateHash = 'CFB643CFAF64E5A03242630189B452CD283AED995FFF80EEEE16053C3714F41D'

function Get-Sha256([string] $Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "File missing: $Path" }
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}
function Assert-Hash([string] $Path, [string] $Expected) {
    $actual = Get-Sha256 $Path
    if ($actual -ne $Expected) { throw "Unexpected SHA-256 for $Path : $actual" }
}
function Assert-GameClosed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing the probe.' }
}
function Replace-Atomically([string] $Source, [string] $ExpectedCurrent, [string] $Desired) {
    Assert-GameClosed
    Assert-Hash $target $ExpectedCurrent
    Assert-Hash $Source $Desired
    $dir = Split-Path -Parent $target
    $stage = Join-Path $dir ('probe-' + [Guid]::NewGuid().ToString('N') + '.stage')
    $rescue = Join-Path $dir ('probe-' + [Guid]::NewGuid().ToString('N') + '.rescue')
    try {
        [IO.File]::Copy($Source, $stage, $false)
        Assert-Hash $stage $Desired
        [IO.File]::Replace($stage, $target, $rescue)
        Assert-Hash $target $Desired
        Remove-Item -LiteralPath $rescue -Force
    } catch {
        if (Test-Path -LiteralPath $rescue -PathType Leaf) {
            [IO.File]::Copy($rescue, $target, $true)
            Assert-Hash $target $ExpectedCurrent
        }
        throw
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
        if (Test-Path -LiteralPath $rescue) { Remove-Item -LiteralPath $rescue -Force }
    }
}

Assert-Hash $exe $exeHash
Assert-Hash $baseline $baselineHash
Assert-Hash $candidate $candidateHash
$current = Get-Sha256 $target
if ($current -notin @($baselineHash, $candidateHash)) { throw "Unexpected installed ModelAssemblyProbe.asi: $current" }

if ($Mode -eq 'Check') {
    "ModelAssemblyProbe current=$current"
    "CHECK_OK mode=$Mode"
    return
}
Assert-GameClosed
if ($Mode -eq 'Install') {
    if ($current -eq $candidateHash) { 'ALREADY_INSTALLED'; return }
    Replace-Atomically $candidate $baselineHash $candidateHash
    "INSTALL_OK ModelAssemblyProbe=$candidateHash"
} else {
    if ($current -eq $baselineHash) { 'ALREADY_ROLLED_BACK'; return }
    Replace-Atomically $baseline $candidateHash $baselineHash
    "ROLLBACK_OK ModelAssemblyProbe=$baselineHash"
}
