param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$target = Join-Path $game 'scripts\ModelAssemblyProbe.asi'
$before = Join-Path $PSScriptRoot 'artifacts\ModelAssemblyProbe.before-texture-pointer.asi'
$after = Join-Path $PSScriptRoot 'artifacts\ModelAssemblyProbe.asi'
$beforeHash = '8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'
$afterHash = 'C4DBCF7970DC54D16A26B19793FC1F5C18B40B8429AEFB50C921D822EA08CFD8'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'

function Assert-Hash([string] $Path, [string] $Hash) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Hash) { throw "Unexpected SHA-256: $Path $actual" }
}

Assert-Hash (Join-Path $game 'Speed.exe') $exeHash
Assert-Hash $before $beforeHash
Assert-Hash $after $afterHash
$current = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($current -notin @($beforeHash, $afterHash)) { throw "Unexpected installed probe: $current" }
$wanted = if ($Mode -eq 'Rollback') { $beforeHash } else { $afterHash }
if ($Mode -eq 'Check') { "CHECK_OK current=$current pending=$([int]($current -ne $wanted))"; return }
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing its probe.' }
if ($current -eq $wanted) {
    if ($Mode -eq 'Rollback') { "ROLLBACK_OK already=$wanted" } else { "INSTALL_OK already=$wanted" }
    return
}
$inputFile = if ($Mode -eq 'Rollback') { $before } else { $after }
$stage = Join-Path (Split-Path -Parent $target) ('model-assembly-probe-' + [Guid]::NewGuid().ToString('N') + '.stage')
try {
    [IO.File]::Copy($inputFile, $stage)
    Assert-Hash $stage $wanted
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe started during staging.' }
    Assert-Hash $target $current
    [IO.File]::Replace($stage, $target, [NullString]::Value)
    Assert-Hash $target $wanted
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
}
if ($Mode -eq 'Rollback') { "ROLLBACK_OK hash=$wanted" } else { "INSTALL_OK hash=$wanted" }
