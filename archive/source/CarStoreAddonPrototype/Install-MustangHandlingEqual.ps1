param([ValidateSet('Check','Install','Rollback')][string]$Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$assets=Join-Path $PSScriptRoot 'artifacts\Mustang'
$target=Join-Path $game 'Global\GlobalB.lzc'
$baseline='B76D009F9C721EC6ED5CF80018B2C3C45947AA76B4E04D8AB6BF11F2C61CDE21'
$candidate='4791AC9D3001CAA6BB8E74E9013D6FD1575F7AA349F0D9903712AAF16BA7B53B'
function Sha([string]$path) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing file: $path" }
    return (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
}
function Match([string]$path,[string]$expected) {
    $actual=Sha $path
    if ($actual -ne $expected) { throw "Unexpected SHA256 for $path : $actual" }
}
Match (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
Match (Join-Path $assets 'GlobalB.ride-handling.lzc') $baseline
Match (Join-Path $assets 'GlobalB.handling-equal.lzc') $candidate
Match (Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN') 'A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10'
Match (Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN') '321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D'
Match (Join-Path $game 'scripts\AddonPresentationFix.asi') '4D9B512813C67E3BA403EB22BE31DB3486D609E4F3869814F78FCC1E124DCC48'
$legacyModule=Join-Path $game 'scripts\MustangBaseRating.asi'
if (Test-Path -LiteralPath $legacyModule) { throw 'Retired MustangBaseRating.asi is still installed. Remove it before continuing.' }
$current=Sha $target
if ($current -notin @($baseline,$candidate)) { throw "Unknown GlobalB; refusing to overwrite: $current" }
$want=if ($Mode -eq 'Rollback') { $baseline } else { $candidate }
$source=if ($Mode -eq 'Rollback') { Join-Path $assets 'GlobalB.ride-handling.lzc' } else { Join-Path $assets 'GlobalB.handling-equal.lzc' }
if ($Mode -eq 'Check') {
    "CHECK_OK current=$current pending=$([int]($current -ne $want)) candidate=$candidate"
    return
}
if (Get-Process Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe is running; GlobalB was not changed.' }
if ($current -eq $want) {
    "VERIFIED GlobalB $want"
    if ($Mode -eq 'Rollback') { 'ROLLBACK_OK already restored' } else { 'INSTALL_OK already installed' }
    return
}
$parent=Split-Path -Parent $target
$stage=Join-Path $parent ('mustang-handling-' + [Guid]::NewGuid().ToString('N') + '.stage')
$rescue=Join-Path $parent ('mustang-handling-' + [Guid]::NewGuid().ToString('N') + '.rescue')
$replaced=$false
try {
    [IO.File]::Copy($source,$stage,$false)
    Match $stage $want
    Match $target $current
    if (Get-Process Speed -ErrorAction SilentlyContinue) { throw 'Speed.exe started while staging; GlobalB was not changed.' }
    [IO.File]::Replace($stage,$target,$rescue)
    $replaced=$true
    Match $target $want
} catch {
    $failure=$_
    if ($replaced) {
        try { [IO.File]::Replace($rescue,$target,$null); Match $target $current }
        catch { Write-Warning "Automatic restore failed: $_" }
    }
    throw $failure
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
}
if (Test-Path -LiteralPath $rescue) { Remove-Item -LiteralPath $rescue -Force }
"VERIFIED GlobalB $want"
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK only=GlobalB.lzc handlingEqualsAcceleration=1'}
