param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$target = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
$before = Join-Path $assets 'TEXTURES.tire-offset.BIN'
$after = Join-Path $assets 'TEXTURES.sentra-alias.BIN'
$beforeHash = '864EA5D60755F63710263517E7D0DFE75CDA6605A1779ECB8E45CFDC33F3639F'
$afterHash = 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$sentraHash = 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090'

function Assert-Hash([string] $Path, [string] $Hash) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Hash) { throw "Unexpected SHA-256: $Path $actual" }
}

Assert-Hash (Join-Path $game 'Speed.exe') $exeHash
Assert-Hash (Join-Path $game 'CARS\SENTRA\TEXTURES.BIN') $sentraHash
Assert-Hash $before $beforeHash
Assert-Hash $after $afterHash
$current = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($current -notin @($beforeHash, $afterHash)) { throw "Unexpected installed Mustang texture: $current" }
$wanted = if ($Mode -eq 'Rollback') { $beforeHash } else { $afterHash }
if ($Mode -eq 'Check') {
    "CHECK_OK current=$current pending=$([int]($current -ne $wanted))"
    return
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing its textures.' }
if ($current -eq $wanted) {
    if ($Mode -eq 'Rollback') { "ROLLBACK_OK already=$wanted" } else { "INSTALL_OK already=$wanted" }
    return
}
$inputFile = if ($Mode -eq 'Rollback') { $before } else { $after }
$stage = Join-Path (Split-Path -Parent $target) ('mustang-sentra-alias-' + [Guid]::NewGuid().ToString('N') + '.stage')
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
