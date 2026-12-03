$ErrorActionPreference = 'Stop'

$gameRoot = 'C:\Games\NFSU Graphics Menu Test'
$exePath = Join-Path $gameRoot 'Speed.exe'
$target = Join-Path $gameRoot 'scripts\AIOpponentControlProbe.asi'
$source = Join-Path $PSScriptRoot 'artifacts\AIOpponentControlProbe.asi'
$expectedExe = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$expectedProbe = '5C12AF899F8EA9758A24F37E74823AA56F99FD9918DE3DBBF9A42FCB3EB7B59C'
$previousProbe = 'E8A0B06EC42507AA88015707C45353BB7F1D8BF62667E4B0563E54251DAA3733'

if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) { throw "Game executable not found: $exePath" }
if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Committed probe artifact not found: $source" }

$actualExe = (Get-FileHash -LiteralPath $exePath -Algorithm SHA256).Hash
if ($actualExe -ne $expectedExe) { throw "Refusing: target Speed.exe hash mismatch: $actualExe" }
$actualProbe = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
if ($actualProbe -ne $expectedProbe) { throw "Refusing: artifact hash mismatch: $actualProbe" }

$targetProcess = Get-CimInstance -ClassName Win32_Process -Filter "Name = 'Speed.exe'" |
    Where-Object { $_.ExecutablePath -and $_.ExecutablePath.Equals($exePath, [StringComparison]::OrdinalIgnoreCase) }
if ($targetProcess) { throw "Refusing to modify scripts while target Speed.exe is running (PID $($targetProcess.ProcessId))." }

if (-not (Test-Path -LiteralPath (Split-Path -Parent $target) -PathType Container)) {
    throw "Target scripts folder not found: $(Split-Path -Parent $target)"
}
if (Test-Path -LiteralPath $target -PathType Leaf) {
    $existing = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
    if ($existing -eq $expectedProbe) {
        Write-Output "Already installed and verified: $target"
    } elseif ($existing -eq $previousProbe) {
        Copy-Item -LiteralPath $source -Destination $target -Force
        Write-Output "Updated the previously verified control probe: $target"
    } else {
        throw "Refusing to overwrite an unexpected file at $target (SHA-256 $existing)."
    }
} else {
    Copy-Item -LiteralPath $source -Destination $target
}
$installed = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if ($installed -ne $expectedProbe) { throw "Installed hash mismatch: $installed" }
Write-Output "Installed and verified: $target"
Write-Output "Probe SHA-256: $expectedProbe"
Write-Output 'This probe writes AIOpponentStateGateProbe.log; prior AIOpponentControlProbe.log is left intact.'
Write-Output 'Only this ASI was copied. No game data or other ASI files were changed.'
