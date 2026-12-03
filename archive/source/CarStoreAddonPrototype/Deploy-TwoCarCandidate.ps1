param(
    [Parameter(Mandatory)]
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode,
    [string] $PackageWork = ''
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($PackageWork)) {
    $PackageWork = Join-Path $PSScriptRoot '..\..\2026-11-26\new-chat\work'
}
$game = 'C:\Games\NFSU Graphics Menu Test'
$files = @(
    [pscustomobject]@{
        RelativePath = 'scripts\CarStoreAddonPrototype.asi'
        Old = '58355A809DA940BFA15158F1C59C630FEF3A9CCF5670762D3AA3E5F9329B357A'
        New = 'F443F167F5975C6965FE75F87E22537094E54179FAFED892EDD104AEAE0A28A2'
        Baseline = "$PSScriptRoot\deployment-backup-22cars\CarStoreAddonPrototype.asi"
        Candidate = "$PSScriptRoot\artifacts\CarStoreAddonPrototype.two-cars.asi"
    },
    [pscustomobject]@{
        RelativePath = 'scripts\RaceCarBridge.asi'
        Old = '5F81F0044D538CEAB76AF7AE6EE720DA187A12DF63DDB3759941698703D1F69A'
        New = 'E5EAE3ADA8ADEBBD2EE9F4EC718BA7602D929179217FFC2BAD99F55E3DFEA2B9'
        Baseline = "$PSScriptRoot\deployment-backup-22cars\RaceCarBridge.asi"
        Candidate = "$PSScriptRoot\artifacts\RaceCarBridgeMulti.asi"
    },
    [pscustomobject]@{
        RelativePath = 'scripts\QuickRaceProfileNullGuard.asi'
        Old = 'CA53DB92F57CB48247E2477BC5E7B521744EC70A8F3B0FCB361A3316D8DFE359'
        New = 'C9807C464A67E07E59DEE0F3E9EF4838B68205B88198987D07CFFCB60B1BB0F5'
        Baseline = "$PSScriptRoot\deployment-backup-22cars\QuickRaceProfileNullGuard.asi"
        Candidate = "$PSScriptRoot\artifacts\QuickRaceProfileNullGuardMulti.asi"
    },
    [pscustomobject]@{
        RelativePath = 'CARS\MUSTANG\GEOMETRY.BIN'
        Old = '65BF6FA5B4ADDDFD3AC957B2F3D4E00D30EA025EE66212A4F52814413DACCD8A'
        Previous = @('35BE1B58902CC5B27FD9EABA262146BCA784534730C635A062A5DA1CBD676C32',
            'DD0D845E57C9C8757748859E351ED6BDACBED245EC2237725B553DAD3984FC07')
        New = 'B4C7FFCBAC79D6EF031A3949085B6BAD5EC15FF19231C9BB203C02144664B862'
        Baseline = "$PackageWork\mustang\GEOMETRY.BIN"
        Candidate = "$PSScriptRoot\artifacts\Mustang\GEOMETRY.BIN"
    },
    [pscustomobject]@{
        RelativePath = 'CARS\MUSTANG\TEXTURES.BIN'
        Old = 'E68087C7F7F9E75546C237DC6A86B4379683AC409E85108D5AE4921D6ABA833C'
        New = 'E45EAAC04C2CABE8CF51D3D7E6008999D2D45932A878F59A67557F2EE215A33E'
        Baseline = "$PackageWork\mustang\TEXTURES.BIN"
        Candidate = "$PSScriptRoot\artifacts\Mustang\TEXTURES.BIN"
    }
)

function Assert-Hash([string] $Path, [string] $Expected) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Expected) {
        throw "Unexpected SHA-256: $Path"
    }
}

function Assert-GameClosed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
        throw 'Close Speed.exe before changing the Mustang installation.'
    }
}

Assert-GameClosed
Assert-Hash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
$globalHash = (Get-FileHash -LiteralPath (Join-Path $game 'Global\GlobalB.lzc')).Hash
if ($globalHash -notin 'C813D22ACC0A2597F98D9B3D9A29FE791C204BD1D5E0DC991470B001B3C30EE5',
    '6B1C06FBC048296C1D3FFE6345B14EC24CA878DC6FA2745AD597A4B10D09F895') {
    throw 'Unexpected GlobalB.lzc revision.'
}
Assert-Hash (Join-Path $game 'scripts\AIRaceTuningRestore.asi') '2BDF9750C4CF5F43E9EB15C4316D610524E435902F0D087583BE74DD5C256A67'
Assert-Hash (Join-Path $game 'CARS\MUSTANG\VINYLS.BIN') '090946F068A08B8BFD62AE34A6A4BAED44D8C53C84158C061A81F9803BF2BC49'

$rollback = $Mode -eq 'Rollback'
$desired = if ($rollback) { 'Old' } else { 'New' }
$planned = foreach ($file in $files) {
    Assert-Hash $file.Baseline $file.Old
    Assert-Hash $file.Candidate $file.New
    $target = Join-Path $game $file.RelativePath
    $current = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
    if ($current -notin (@($file.Old,$file.New) + @($file.Previous))) { throw "Unrecognized installed file: $target" }
    if ($current -eq $file.$desired) { continue }
    [pscustomobject]@{
        Target = $target
        OriginalHash = $current
        DesiredHash = $file.$desired
        Source = if ($rollback) { $file.Baseline } else { $file.Candidate }
        Recovery = [IO.File]::ReadAllBytes($target)
        Stage = "$target.$PID.mustang-stage"
    }
}

if ($Mode -eq 'Check') {
    "Preflight passed. Files to install: $(@($planned).Count)."
    return
}

$replaced = @()
$staged = @()
try {
    foreach ($item in $planned) {
        if (Test-Path -LiteralPath $item.Stage) { throw "Stage file already exists: $($item.Stage)" }
        $staged += $item.Stage
        [IO.File]::Copy($item.Source, $item.Stage)
        Assert-Hash $item.Stage $item.DesiredHash
    }
    Assert-GameClosed
    foreach ($item in $planned) {
        Assert-Hash $item.Target $item.OriginalHash
        [IO.File]::Replace($item.Stage, $item.Target, [NullString]::Value)
        $replaced += $item
    }
    foreach ($file in $files) { Assert-Hash (Join-Path $game $file.RelativePath) $file.$desired }
} catch {
    foreach ($item in $replaced) {
        [IO.File]::WriteAllBytes($item.Stage, $item.Recovery)
        Assert-Hash $item.Stage $item.OriginalHash
        [IO.File]::Replace($item.Stage, $item.Target, [NullString]::Value)
    }
    throw
} finally {
    foreach ($path in $staged) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }
}
if ($rollback) {
    'Verified the restored 21-car configuration.'
} else {
    'Verified the installed 22-car Mustang configuration.'
}
