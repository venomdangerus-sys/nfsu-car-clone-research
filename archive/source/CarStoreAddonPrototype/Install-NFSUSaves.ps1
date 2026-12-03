param(
    [ValidateSet('Plan', 'Install', 'Verify')]
    [string] $Mode = 'Plan'
)

$ErrorActionPreference = 'Stop'
$oldRoot = 'D:\ProgramData\NFS Underground'
$localRoot = 'C:\Games\NFSU Graphics Menu Test\save\NFS Underground'
$commonData = [Environment]::GetFolderPath([Environment+SpecialFolder]::CommonApplicationData)
$targetRoot = Join-Path $commonData 'NFS Underground'
$manifestPath = Join-Path $PSScriptRoot 'logs\NFSU-SaveMigration.json'
$recordSize = 32

if ($commonData -ine 'C:\ProgramData' -or $targetRoot -ine 'C:\ProgramData\NFS Underground') {
    throw "Unexpected CommonApplicationData path: $targetRoot"
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
    throw 'Close Speed.exe before moving or checking game saves.'
}

function Read-Index([string] $path) {
    $bytes = [IO.File]::ReadAllBytes($path)
    if ($bytes.Length -lt 4) { throw "Short profile index: $path" }
    $count = [BitConverter]::ToInt32($bytes, 0)
    if ($count -lt 0 -or $count -gt 20 -or $bytes.Length -ne 4 + $count * $recordSize) {
        throw "Invalid profile index count/size: $path"
    }
    $records = for ($i = 0; $i -lt $count; $i++) {
        $raw = New-Object byte[] $recordSize
        [Array]::Copy($bytes, 4 + $i * $recordSize, $raw, 0, $recordSize)
        $name = [Text.Encoding]::ASCII.GetString($raw).Split([char]0)[0]
        if (-not $name -or $name -notmatch '^[A-Za-z0-9_-]{1,20}$') {
            throw "Invalid profile name in ${path}: $name"
        }
        [pscustomobject]@{ Name = $name; Bytes = $raw }
    }
    return @($records)
}

$oldIndex = @(Read-Index (Join-Path $oldRoot 'Profiles.usr'))
$localIndex = @(Read-Index (Join-Path $localRoot 'Profiles.usr'))
if ($oldIndex.Count -ne 1 -or $oldIndex[0].Name -cne '1' -or
    $localIndex.Count -ne 2 -or $localIndex[0].Name -cne 'PUBLIC_PROFILE' -or
    $localIndex[1].Name -cne 'TEST') {
    throw 'Source profile indexes changed; review before migrating.'
}

$records = New-Object System.Collections.ArrayList
[void] $records.Add($oldIndex[0])
foreach ($name in @('11', '12')) {
    $raw = New-Object byte[] $recordSize
    $nameBytes = [Text.Encoding]::ASCII.GetBytes($name)
    [Array]::Copy($nameBytes, 0, $raw, 0, $nameBytes.Length)
    [void] $records.Add([pscustomobject]@{ Name = $name; Bytes = $raw })
}
foreach ($record in $localIndex) { [void] $records.Add($record) }

$sources = @()
foreach ($name in @('1', '11', '12')) {
    foreach ($suffix in @('_autosave.ugd', '.cfg', '.opt')) {
        $sources += [pscustomobject]@{ Name = "$name$suffix"; Path = (Join-Path $oldRoot "$name$suffix") }
    }
}
foreach ($name in @('PUBLIC_PROFILE', 'TEST')) {
    foreach ($suffix in @('_autosave.ugd', '0.ugd', '.cfg', '.opt')) {
        $sources += [pscustomobject]@{ Name = "$name$suffix"; Path = (Join-Path $localRoot "$name$suffix") }
    }
}
if (($sources.Name | Sort-Object -Unique).Count -ne $sources.Count) {
    throw 'Duplicate destination save filename.'
}
$entries = foreach ($source in $sources) {
    $file = Get-Item -LiteralPath $source.Path -ErrorAction Stop
    if ($file.Length -le 0) { throw "Empty save file: $($source.Path)" }
    if ($source.Name.EndsWith('.ugd') -and $file.Length -ne 63123) {
        throw "Unexpected UGD size: $($source.Path)"
    }
    [pscustomobject]@{
        Name = $source.Name
        Source = $source.Path
        Bytes = $file.Length
        Sha256 = (Get-FileHash -LiteralPath $source.Path -Algorithm SHA256).Hash
    }
}

$indexBytes = New-Object byte[] (4 + $records.Count * $recordSize)
[Array]::Copy([BitConverter]::GetBytes([int]$records.Count), 0, $indexBytes, 0, 4)
for ($i = 0; $i -lt $records.Count; $i++) {
    [Array]::Copy($records[$i].Bytes, 0, $indexBytes, 4 + $i * $recordSize, $recordSize)
}
$hashAlgorithm = [Security.Cryptography.SHA256]::Create()
try {
    $indexHash = [BitConverter]::ToString($hashAlgorithm.ComputeHash($indexBytes)).Replace('-', '')
} finally { $hashAlgorithm.Dispose() }

if ($Mode -eq 'Plan') {
    Write-Host "Destination: $targetRoot"
    Write-Host "Profiles: $(($records.Name) -join ', ')"
    Write-Host "Files to copy: $($entries.Count); merged Profiles.usr bytes: $($indexBytes.Length)"
    $entries | Select-Object Name,Bytes,Source | Format-Table -AutoSize
    return
}

if ($Mode -eq 'Install') {
    if (Test-Path -LiteralPath $manifestPath) { throw "Migration manifest already exists: $manifestPath" }
    if (Test-Path -LiteralPath $targetRoot) {
        $target = Get-Item -LiteralPath $targetRoot
        if ($target.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Destination is a reparse point.' }
        if (@(Get-ChildItem -LiteralPath $targetRoot -Force).Count -ne 0) {
            throw "Destination is not empty: $targetRoot"
        }
    } else {
        New-Item -ItemType Directory -Path $targetRoot -ErrorAction Stop | Out-Null
    }
    foreach ($entry in $entries) {
        $destination = Join-Path $targetRoot $entry.Name
        if (Test-Path -LiteralPath $destination) { throw "Destination exists: $destination" }
        Copy-Item -LiteralPath $entry.Source -Destination $destination -ErrorAction Stop
        if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $entry.Sha256) {
            throw "Copy verification failed: $destination"
        }
    }
    [IO.File]::WriteAllBytes((Join-Path $targetRoot 'Profiles.usr'), $indexBytes)
    if ((Get-FileHash -LiteralPath (Join-Path $targetRoot 'Profiles.usr') -Algorithm SHA256).Hash -ne $indexHash) {
        throw 'Merged profile index verification failed.'
    }
    [pscustomobject]@{
        Target = $targetRoot
        Profiles = @($records.Name)
        IndexSha256 = $indexHash
        Files = @($entries)
    } | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
    Write-Host 'Installed and verified all five profile groups. Source files were not changed.'
}

if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw "Migration manifest missing: $manifestPath"
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.Target -ine $targetRoot -or
    (($manifest.Profiles -join ',') -cne (($records.Name) -join ',')) -or
    $manifest.IndexSha256 -ne $indexHash -or $manifest.Files.Count -ne $entries.Count) {
    throw 'Manifest does not match the current migration plan.'
}
foreach ($entry in $entries) {
    $destination = Join-Path $targetRoot $entry.Name
    if (-not (Test-Path -LiteralPath $destination -PathType Leaf) -or
        (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $entry.Sha256) {
        throw "Installed save differs from source: $destination"
    }
}
if ((Get-FileHash -LiteralPath (Join-Path $targetRoot 'Profiles.usr') -Algorithm SHA256).Hash -ne $indexHash) {
    throw 'Installed profile index differs from merged plan.'
}
Write-Host "Verified $($entries.Count) saves and Profiles.usr at $targetRoot"
