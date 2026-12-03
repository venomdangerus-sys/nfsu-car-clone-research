param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('Disable', 'Restore')]
    [string] $Mode
)

$ErrorActionPreference = 'Stop'
$scripts = 'C:\Games\NFSU Graphics Menu Test\scripts'
$expectedExe = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$expectedProbe = '5C12AF899F8EA9758A24F37E74823AA56F99FD9918DE3DBBF9A42FCB3EB7B59C'
$name = 'AIOpponentControlProbe.asi'
$offName = "$name.ai-control-probe-off"

$resolved = (Resolve-Path -LiteralPath $scripts).ProviderPath.TrimEnd('\')
if ($resolved -ine $scripts.TrimEnd('\')) {
    throw "Unexpected scripts directory: $resolved"
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
    throw 'Close Speed.exe before switching the diagnostic hook.'
}

$exePath = 'C:\Games\NFSU Graphics Menu Test\Speed.exe'
if ((Get-FileHash -LiteralPath $exePath -Algorithm SHA256).Hash -ne $expectedExe) {
    throw 'Speed.exe hash differs from the validated English 1.4 executable.'
}

$active = Join-Path $resolved $name
$disabled = Join-Path $resolved $offName
if (-not $active.StartsWith("$resolved\", [StringComparison]::OrdinalIgnoreCase) -or
    -not $disabled.StartsWith("$resolved\", [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Probe path escaped the target scripts directory.'
}

if ($Mode -eq 'Disable') {
    if (-not (Test-Path -LiteralPath $active -PathType Leaf)) { throw "Missing probe: $active" }
    if (Test-Path -LiteralPath $disabled) { throw "Disabled destination already exists: $disabled" }
    $hash = (Get-FileHash -LiteralPath $active -Algorithm SHA256).Hash
    if ($hash -ne $expectedProbe) { throw "Probe hash mismatch: $hash" }
    Move-Item -LiteralPath $active -Destination $disabled
    Write-Host 'AIOpponentControlProbe disabled by reversible rename; AIOpponentTelemetry remains active.'
} else {
    if (Test-Path -LiteralPath $active) { throw "Active destination already exists: $active" }
    if (-not (Test-Path -LiteralPath $disabled -PathType Leaf)) { throw "Disabled probe not found: $disabled" }
    $hash = (Get-FileHash -LiteralPath $disabled -Algorithm SHA256).Hash
    if ($hash -ne $expectedProbe) { throw "Disabled probe hash mismatch: $hash" }
    Move-Item -LiteralPath $disabled -Destination $active
    Write-Host 'AIOpponentControlProbe restored byte-for-byte.'
}
