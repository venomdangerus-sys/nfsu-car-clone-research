param([ValidateSet('Check','Install','Rollback')][string]$Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$target=Join-Path $game 'scripts\MustangBaseRating.asi'
$legacyHash='5E54ED1EA8A00DE6B23AD4D3C207AA4C09DDFEEB9B24AEDD246F557E0934D146'
if ($Mode -eq 'Install') { throw 'Retired: do not install MustangBaseRating.asi. The rating is now corrected in GlobalB by Install-MustangHandlingEqual.ps1.' }
if ($Mode -eq 'Check') {
    if (Test-Path -LiteralPath $target) {
        $actual=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
        "LEGACY_MODULE_PRESENT hash=$actual"
    } else { 'RETIRED_OK active=0' }
    return
}
if (-not (Test-Path -LiteralPath $target)) { 'ROLLBACK_OK already absent'; return }
if (Get-Process Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before removing the retired module.' }
$actual=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($actual -ne $legacyHash) { throw "Unknown MustangBaseRating.asi hash; refusing to remove it: $actual" }
Remove-Item -LiteralPath $target -Force
'ROLLBACK_OK retiredModuleRemoved=1'
