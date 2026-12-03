$ErrorActionPreference = 'Stop'
$gameRoot = 'C:\Games\NFSU Graphics Menu Test'
$scriptsPath = Join-Path $gameRoot 'scripts'
$artifact = Join-Path $PSScriptRoot 'artifacts\AIActionSelectionProbe.asi'
$target = Join-Path $scriptsPath 'AIActionSelectionProbe.asi'
$expectedExe = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$expectedArtifact = '2550E6C724A07C41B510CCF32EA678D78EF83E997FD110880E5BF26B70157A5C'

if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before installing.' }
if ((Resolve-Path -LiteralPath $scriptsPath).ProviderPath.TrimEnd('\') -ine $scriptsPath) {
    throw 'Resolved scripts path differs from the authorized test installation.'
}
if ((Get-FileHash -LiteralPath (Join-Path $gameRoot 'Speed.exe') -Algorithm SHA256).Hash -ne $expectedExe) {
    throw 'Target Speed.exe SHA256 differs from validated English 1.4.'
}
if ((Get-FileHash -LiteralPath $artifact -Algorithm SHA256).Hash -ne $expectedArtifact) {
    throw 'Probe artifact SHA256 differs from the reviewed build.'
}
if (Test-Path -LiteralPath $target) {
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $expectedArtifact) {
        throw 'A different selection probe is already installed; refusing to overwrite.'
    }
    Write-Output 'The reviewed selection probe is already installed.'
    return
}

# CreateNew prevents a concurrent install from being overwritten after the check.
$inputStream = [IO.File]::OpenRead($artifact)
try {
    $outputStream = [IO.File]::Open($target, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try { $inputStream.CopyTo($outputStream) } finally { $outputStream.Dispose() }
} finally { $inputStream.Dispose() }
if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $expectedArtifact) {
    throw 'Installed SHA256 mismatch.'
}
Write-Output "INSTALLED $target SHA256=$expectedArtifact"
