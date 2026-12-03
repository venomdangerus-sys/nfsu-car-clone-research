param([ValidateSet('Check','Install','Rollback')][string] $Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$assets=Join-Path $PSScriptRoot 'artifacts\Mustang'
$target=Join-Path $game 'Global\GlobalB.lzc'
$oldHash='F23AAEE712E3DAF0F14218192906AA431DF9062662254E8F115CC3C696D57276'
$newHash='B76D009F9C721EC6ED5CF80018B2C3C45947AA76B4E04D8AB6BF11F2C61CDE21'
function Sha([string] $p) { if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing: $p" }; return (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash }
function CheckHash([string] $p,[string] $h) { $a=Sha $p; if ($a -ne $h) { throw "Unexpected SHA256 $p : $a" } }
function Closed { if (Get-Process Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing GlobalB.lzc.' } }
CheckHash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
CheckHash (Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN') 'A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10'
CheckHash (Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN') '321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D'
CheckHash (Join-Path $game 'scripts\AddonPresentationFix.asi') '4D9B512813C67E3BA403EB22BE31DB3486D609E4F3869814F78FCC1E124DCC48'
CheckHash (Join-Path $assets 'GlobalB.front-fitment.lzc') $oldHash
CheckHash (Join-Path $assets 'GlobalB.ride-handling.lzc') $newHash
$current=Sha $target
if ($current -notin @($oldHash,$newHash)) { throw "Unknown installed GlobalB: $current" }
$want=if ($Mode -eq 'Rollback') { $oldHash } else { $newHash }
$source=if ($Mode -eq 'Rollback') { Join-Path $assets 'GlobalB.front-fitment.lzc' } else { Join-Path $assets 'GlobalB.ride-handling.lzc' }
if ($Mode -eq 'Check') { "CHECK_OK current=$current pending=$([int]($current -ne $want))"; return }
Closed
if ($current -eq $want) { "VERIFIED MustangRideHandling $want"; if ($Mode -eq 'Rollback') { 'ROLLBACK_OK alreadyApplied=1' } else { 'INSTALL_OK alreadyInstalled=1' }; return }
$parent=Split-Path -Parent $target
$stage=Join-Path $parent ('mustang-ride-handling-' + [Guid]::NewGuid().ToString('N') + '.stage')
$rescue=Join-Path $parent ('mustang-ride-handling-' + [Guid]::NewGuid().ToString('N') + '.rescue')
$replaced=$false
try {
    [IO.File]::Copy($source,$stage,$false)
    CheckHash $stage $want
    CheckHash $target $current
    Closed
    [IO.File]::Replace($stage,$target,$rescue)
    $replaced=$true
    CheckHash $target $want
} catch {
    $failure=$_
    if ($replaced) {
        try { [IO.File]::Replace($rescue,$target,$null); CheckHash $target $current }
        catch { Write-Warning "Rollback failed: $_" }
    }
    throw $failure
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
}
if (Test-Path -LiteralPath $rescue) { Remove-Item -LiteralPath $rescue -Force }
"VERIFIED MustangRideHandling $want"
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK rideAdditionalCm=4 handlingFactor=1.2' }
