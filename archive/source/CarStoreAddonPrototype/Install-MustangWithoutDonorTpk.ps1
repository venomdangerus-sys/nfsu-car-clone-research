param(
    [ValidateSet('Check', 'Install', 'Rollback')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$target = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$before = Join-Path $assets 'TEXTURES.sentra-alias.BIN'
$after = Join-Path $assets 'TEXTURES.no-donor.BIN'
$beforeHash = 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081'
$afterHash = '5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C'
$exeHash = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$geometryHash = '0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC'
$sentraHash = 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090'

function Assert-Hash([string] $Path, [string] $Expected) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Expected) { throw "Unexpected SHA-256: $Path $actual" }
}
Assert-Hash (Join-Path $game 'Speed.exe') $exeHash
Assert-Hash (Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN') $geometryHash
Assert-Hash (Join-Path $game 'CARS\SENTRA\TEXTURES.BIN') $sentraHash
Assert-Hash $before $beforeHash
Assert-Hash $after $afterHash
$current = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($current -notin @($beforeHash, $afterHash)) { throw "Unexpected installed Mustang archive: $current" }
$desired = if ($Mode -eq 'Rollback') { $beforeHash } else { $afterHash }
if ($Mode -eq 'Check') { "CHECK_OK current=$current desired=$desired"; return }
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe is running.' }
if ($current -eq $desired) { "ALREADY_OK $desired"; return }
$source = if ($Mode -eq 'Rollback') { $before } else { $after }
$stage = Join-Path (Split-Path -Parent $target) ('mustang-no-donor-' + [Guid]::NewGuid().ToString('N') + '.stage')
$backup = Join-Path (Split-Path -Parent $target) ('mustang-no-donor-' + [Guid]::NewGuid().ToString('N') + '.bak')
try {
    [IO.File]::WriteAllBytes($stage, [IO.File]::ReadAllBytes($source))
    Assert-Hash $stage $desired
    Assert-Hash $target $current
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe started during preflight.' }
    [IO.File]::Replace($stage, $target, $backup)
    Assert-Hash $target $desired
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
    if (Test-Path -LiteralPath $backup) {
        if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -eq $desired) {
            Remove-Item -LiteralPath $backup -Force
        } else {
            throw "Replacement verification failed; backup retained at $backup"
        }
    }
}
if ($Mode -eq 'Rollback') { "ROLLBACK_OK $desired" } else { "INSTALL_OK $desired" }
