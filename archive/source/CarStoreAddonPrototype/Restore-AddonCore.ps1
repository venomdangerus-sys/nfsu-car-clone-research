param([switch] $WhatIf)

$ErrorActionPreference = 'Stop'
$gameRoot = 'C:\Games\NFSU Graphics Menu Test'
$scripts = Join-Path $gameRoot 'scripts'
$exePath = Join-Path $gameRoot 'Speed.exe'
$expectedExe = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$suffix = '.ai-isolation-off'
$manifestPath = Join-Path $PSScriptRoot 'logs\AI-Isolation-state.json'

$restore = @(
    [pscustomobject]@{ Name='CarStoreAddonPrototype.asi'; Sha256='58355A809DA940BFA15158F1C59C630FEF3A9CCF5670762D3AA3E5F9329B357A' },
    [pscustomobject]@{ Name='RaceCarBridge.asi'; Sha256='5F81F0044D538CEAB76AF7AE6EE720DA187A12DF63DDB3759941698703D1F69A' },
    [pscustomobject]@{ Name='QuickRaceProfileNullGuard.asi'; Sha256='CA53DB92F57CB48247E2477BC5E7B521744EC70A8F3B0FCB361A3316D8DFE359' }
)
$guards = @(
    [pscustomobject]@{ Name='QuickRaceListNullGuard.asi'; Sha256='F8A784FA46103CC801526EC1B8BE187E5FB85E78F3A39902EE07EE67807D6627' },
    [pscustomobject]@{ Name='CoopersFlagTableGuard.asi'; Sha256='EC9094C330764AE9F7922A789F50CC56347E28C7606BC1647D7964F76217B960' }
)

if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) { throw "Speed.exe missing: $exePath" }
if ((Get-FileHash -LiteralPath $exePath -Algorithm SHA256).Hash -ne $expectedExe) { throw 'Speed.exe hash mismatch; refusing to touch modules.' }
$targetProcess = Get-CimInstance -ClassName Win32_Process -Filter "Name = 'Speed.exe'" |
    Where-Object { $_.ExecutablePath -and $_.ExecutablePath.Equals($exePath, [StringComparison]::OrdinalIgnoreCase) }
if ($targetProcess) { throw "Close target Speed.exe first (PID $($targetProcess.ProcessId))." }
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw "Isolation manifest missing: $manifestPath" }

$records = @(Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json)
foreach ($guard in $guards) {
    $path = Join-Path $scripts $guard.Name
    if (-not (Test-Path -LiteralPath $path -PathType Leaf) -or
        (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $guard.Sha256) {
        throw "Required stable guard missing/changed: $($guard.Name)"
    }
}

foreach ($item in $restore) {
    $active = Join-Path $scripts $item.Name
    $disabled = "$active$suffix"
    $record = @($records | Where-Object Name -eq $item.Name)
    if ($record.Count -ne 1 -or $record[0].Sha256 -ne $item.Sha256) { throw "Manifest mismatch for $($item.Name)." }
    if (Test-Path -LiteralPath $active) { throw "Active destination already exists: $active" }
    if (-not (Test-Path -LiteralPath $disabled -PathType Leaf)) { throw "Disabled module missing: $disabled" }
    if ((Get-FileHash -LiteralPath $disabled -Algorithm SHA256).Hash -ne $item.Sha256) { throw "Disabled module hash mismatch: $($item.Name)" }
}

$remaining = @($records | Where-Object { $_.Name -notin $restore.Name })
foreach ($item in $remaining) {
    $active = Join-Path $scripts $item.Name
    $disabled = "$active$suffix"
    if (Test-Path -LiteralPath $active) { throw "Unexpected active diagnostic module: $active" }
    if (-not (Test-Path -LiteralPath $disabled -PathType Leaf)) { throw "Remaining isolated module missing: $disabled" }
    if ((Get-FileHash -LiteralPath $disabled -Algorithm SHA256).Hash -ne $item.Sha256) { throw "Remaining isolated module hash mismatch: $($item.Name)" }
}
$plan = $restore | ForEach-Object { [pscustomobject]@{ Name=$_.Name; Sha256=$_.Sha256; From=(Join-Path $scripts ($_.Name+$suffix)); To=(Join-Path $scripts $_.Name) } }
if ($WhatIf) { $plan | Format-Table Name,Sha256,From,To -AutoSize; Write-Output "Would leave $($remaining.Count) diagnostic modules isolated."; return }

$tempManifest = "$manifestPath.$PID.tmp"
$utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText($tempManifest, (ConvertTo-Json -InputObject @($remaining) -Depth 4), $utf8)
$moved = @()
try {
    foreach ($item in $plan) { Move-Item -LiteralPath $item.From -Destination $item.To; $moved += $item }
    Move-Item -LiteralPath $tempManifest -Destination $manifestPath -Force
} catch {
    for ($i=$moved.Count-1; $i -ge 0; $i--) { Move-Item -LiteralPath $moved[$i].To -Destination $moved[$i].From }
    if (Test-Path -LiteralPath $tempManifest) { Remove-Item -LiteralPath $tempManifest }
    throw
}

foreach ($item in $plan) {
    $installed = (Get-FileHash -LiteralPath $item.To -Algorithm SHA256).Hash
    if ($installed -ne $item.Sha256) { throw "Post-restore hash mismatch: $($item.Name)" }
}
Write-Output 'Restored only the catalog, race bridge, and Quick Race profile guard.'
Write-Output "The remaining $($remaining.Count) diagnostic ASIs stay disabled; the isolation manifest was updated."
