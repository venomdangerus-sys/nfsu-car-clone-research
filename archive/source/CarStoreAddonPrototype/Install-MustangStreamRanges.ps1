param([ValidateSet('Check','Install','Rollback')][string] $Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$assets=Join-Path $PSScriptRoot 'artifacts\Mustang'
$target=Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
$oldHash='90A6C79FAD808965AA7882C91E06456A8180F6ABE59316BDA4963D225064000A'
$newHash='321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D'
function Sha([string] $p) { if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing: $p" }; return (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash }
function CheckHash([string] $p,[string] $h) { $a=Sha $p; if ($a -ne $h) { throw "Unexpected SHA256 $p : $a" } }
function Closed { if (Get-Process Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before replacing the Mustang texture bank.' } }
CheckHash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
CheckHash (Join-Path $game 'scripts\AddonPresentationFix.asi') '4D9B512813C67E3BA403EB22BE31DB3486D609E4F3869814F78FCC1E124DCC48'
CheckHash (Join-Path $assets 'TEXTURES.unified-bank.BIN') $oldHash
CheckHash (Join-Path $assets 'TEXTURES.stream-ranges.BIN') $newHash
$g=Sha (Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN')
if ($g -notin @('B050D94435C08067BFCD2279B050B9062139652FA466FB950FBCA780B29D9C45','A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10')) { throw "Unknown geometry: $g" }
$current=Sha $target
if ($current -notin @($oldHash,$newHash)) { throw "Unknown installed texture bank: $current" }
$want=if ($Mode -eq 'Rollback') { $oldHash } else { $newHash }
$source=if ($Mode -eq 'Rollback') { Join-Path $assets 'TEXTURES.unified-bank.BIN' } else { Join-Path $assets 'TEXTURES.stream-ranges.BIN' }
if ($Mode -eq 'Check') { "CHECK_OK current=$current pending=$([int]($current -ne $want))"; return }
Closed
if ($current -eq $want) { "VERIFIED MustangStreamRanges $want"; 'INSTALL_OK alreadyInstalled=1'; return }
$parent=Split-Path -Parent $target
$stage=Join-Path $parent ('mustang-stream-' + [Guid]::NewGuid().ToString('N') + '.stage')
$rescue=Join-Path $parent ('mustang-stream-' + [Guid]::NewGuid().ToString('N') + '.rescue')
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
"VERIFIED MustangStreamRanges $want"
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK streamRanges=1' }
