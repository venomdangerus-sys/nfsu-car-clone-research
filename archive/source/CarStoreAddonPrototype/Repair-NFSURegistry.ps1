param(
    [ValidateSet('Audit', 'Apply', 'Restore')]
    [string] $Mode = 'Audit'
)

$ErrorActionPreference = 'Stop'
$gameRoot = 'C:\Games\NFSU Graphics Menu Test'
$exe = Join-Path $gameRoot 'Speed.exe'
$expectedExeSha256 = '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$keyName = 'SOFTWARE\EA Games\Need For Speed Underground'
$alternateKeyName = 'SOFTWARE\EA Games\NFS Underground'
$valueName = 'Install Dir'
$manifestPath = Join-Path $PSScriptRoot 'logs\NFSU-Registry-state.json'

if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing game executable: $exe" }
$actualHash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
if ($actualHash -ne $expectedExeSha256) {
    throw "Unexpected Speed.exe SHA-256: $actualHash"
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
    throw 'Close Speed.exe before inspecting or changing its registry key.'
}

$base = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
    [Microsoft.Win32.RegistryHive]::LocalMachine,
    [Microsoft.Win32.RegistryView]::Registry32)
try {
    $key = $base.OpenSubKey($keyName, $false)
    $alternate = $base.OpenSubKey($alternateKeyName, $false)
    try {
        $existing = if ($key) { $key.GetValue($valueName, $null) } else { $null }
        Write-Host "Mode=$Mode Registry=HKLM (32-bit)"
        Write-Host "Key=$keyName Present=$([bool]$key)"
        Write-Host "AlternateKey=$alternateKeyName Present=$([bool]$alternate)"
        Write-Host "InstallDir=$existing"
        Write-Host "ExpectedInstallDir=$gameRoot"
        if ($Mode -eq 'Audit') { return }

        $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
        $principal = [Security.Principal.WindowsPrincipal]::new($identity)
        if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            throw 'Apply/Restore requires an elevated PowerShell window (Run as administrator).'
        }
        if ($Mode -eq 'Apply') {
            if ($key -or $alternate) {
                throw 'An EA Games key already exists; refusing to overwrite it. Audit its values first.'
            }
            if (Test-Path -LiteralPath $manifestPath) {
                throw "Existing repair manifest: $manifestPath"
            }
            $created = $base.CreateSubKey($keyName)
            try {
                $created.SetValue($valueName, $gameRoot, [Microsoft.Win32.RegistryValueKind]::String)
                $created.Flush()
            } finally { $created.Dispose() }
            $verify = $base.OpenSubKey($keyName, $false)
            try {
                if (-not $verify -or $verify.GetValue($valueName, $null) -ne $gameRoot) {
                    throw 'Registry read-back failed.'
                }
            } finally { if ($verify) { $verify.Dispose() } }
            [pscustomobject]@{
                Key = $keyName
                ValueName = $valueName
                Value = $gameRoot
                ExeSha256 = $actualHash
                CreatedBy = 'Repair-NFSURegistry.ps1'
            } | ConvertTo-Json | Set-Content -LiteralPath $manifestPath -Encoding UTF8
            Write-Host 'Created and verified the minimal NFSU install-directory key.'
        } else {
            if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
                throw "No repair manifest: $manifestPath"
            }
            $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
            if ($manifest.Key -ne $keyName -or $manifest.ValueName -ne $valueName -or
                $manifest.Value -ne $gameRoot -or $manifest.ExeSha256 -ne $actualHash -or
                -not $key -or $existing -ne $gameRoot) {
                throw 'Registry state no longer matches the repair manifest; no change made.'
            }
            if ($key.SubKeyCount -ne 0 -or $key.ValueCount -ne 1) {
                throw 'The game or another installer added registry data; no change made.'
            }
            $key.Dispose()
            $key = $null
            $base.DeleteSubKey($keyName, $true)
            Remove-Item -LiteralPath $manifestPath
            Write-Host 'Removed the key created by this script.'
        }
    } finally {
        if ($key) { $key.Dispose() }
        if ($alternate) { $alternate.Dispose() }
    }
} finally { $base.Dispose() }
