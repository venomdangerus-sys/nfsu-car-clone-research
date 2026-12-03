param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('Baseline', 'Restore')]
    [string] $Mode,
    [switch] $WhatIf
)

$ErrorActionPreference = 'Stop'
$scripts = 'C:\Games\NFSU Graphics Menu Test\scripts'
$resolved = (Resolve-Path -LiteralPath $scripts).ProviderPath.TrimEnd('\')
if ($resolved -ine $scripts.TrimEnd('\')) {
    throw "Unexpected scripts directory: $resolved"
}
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) {
    throw 'Close Speed.exe before switching ASI modules.'
}

# Only these seven research modules are switched. Both null/resource guards
# remain active: QuickRaceListNullGuard prevents the 0x004BC378 FE null read,
# and CoopersFlagTableGuard supplies the GLOBALB-backed table needed at
# 0x004368A7 when the game's global table pointer is null. Disabling the latter
# made the previous baseline unsafe even for Honda.
# NFSUGraphicsMenu, WidescreenFix, ReShade, data, saves and the read-only copy
# also stay in place.
$stableGuards = @(
    [pscustomobject]@{
        Name = 'QuickRaceListNullGuard.asi'
        Sha256 = 'F8A784FA46103CC801526EC1B8BE187E5FB85E78F3A39902EE07EE67807D6627'
    },
    [pscustomobject]@{
        Name = 'CoopersFlagTableGuard.asi'
        Sha256 = 'EC9094C330764AE9F7922A789F50CC56347E28C7606BC1647D7964F76217B960'
    }
)
foreach ($guard in $stableGuards) {
    $guardPath = Join-Path $resolved $guard.Name
    if (-not (Test-Path -LiteralPath $guardPath -PathType Leaf) -or
        (Get-FileHash -LiteralPath $guardPath -Algorithm SHA256).Hash -ne $guard.Sha256) {
        throw "Expected $($guard.Name) is missing or changed; Honda baseline would not be comparable."
    }
}
$modules = @(
    'CarStoreAddonPrototype.asi',
    'CarStoreReadOnlyProbe.asi',
    'RaceCarBridge.asi',
    'QuickRaceProfileNullGuard.asi',
    'RaceHangObserver.asi',
    'CActionTrace.asi',
    'CActionTrace.unsafe-first-build.asi'
)
$suffix = '.ai-isolation-off'
$manifestPath = Join-Path $PSScriptRoot 'logs\AI-Isolation-state.json'
$plan = foreach ($name in $modules) {
    $active = Join-Path $resolved $name
    $disabled = "$active$suffix"
    if (-not $active.StartsWith("$resolved\", [StringComparison]::OrdinalIgnoreCase) -or
        -not $disabled.StartsWith("$resolved\", [StringComparison]::OrdinalIgnoreCase)) {
        throw "Path escaped scripts directory: $name"
    }
    [pscustomobject]@{ Name = $name; Active = $active; Disabled = $disabled }
}

if ($Mode -eq 'Baseline') {
    if (Test-Path -LiteralPath $manifestPath) { throw "Existing isolation manifest: $manifestPath" }
    foreach ($item in $plan) {
        if (-not (Test-Path -LiteralPath $item.Active -PathType Leaf)) { throw "Missing ASI: $($item.Active)" }
        if (Test-Path -LiteralPath $item.Disabled) { throw "Destination exists: $($item.Disabled)" }
    }
    $records = @($plan | ForEach-Object {
        [pscustomobject]@{
            Name = $_.Name
            Sha256 = (Get-FileHash -LiteralPath $_.Active -Algorithm SHA256).Hash
        }
    })
    if ($WhatIf) {
        $records | Format-Table -AutoSize
        Write-Host 'WhatIf: no ASI was changed.'
        return
    }
    $moved = @()
    try {
        foreach ($item in $plan) {
            Move-Item -LiteralPath $item.Active -Destination $item.Disabled
            $moved += $item
        }
        $records | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
    } catch {
        for ($i = $moved.Count - 1; $i -ge 0; $i--) {
            $item = $moved[$i]
            Move-Item -LiteralPath $item.Disabled -Destination $item.Active
        }
        throw
    }
    Write-Host 'Honda baseline ready: seven research ASIs disabled; Quick Race and global resource guards remain active. MINI addon is temporarily unavailable.'
} else {
    if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
        throw "No isolation manifest: $manifestPath"
    }
    $records = @(Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json)
    if ($records.Count -ne $plan.Count) { throw 'Manifest module count mismatch.' }
    foreach ($item in $plan) {
        $record = $records | Where-Object Name -eq $item.Name | Select-Object -First 1
        if (-not $record) { throw "Module absent from manifest: $($item.Name)" }
        if (-not (Test-Path -LiteralPath $item.Disabled -PathType Leaf)) { throw "Missing disabled ASI: $($item.Disabled)" }
        if (Test-Path -LiteralPath $item.Active) { throw "Active destination exists: $($item.Active)" }
        $hash = (Get-FileHash -LiteralPath $item.Disabled -Algorithm SHA256).Hash
        if ($hash -ne $record.Sha256) { throw "ASI changed during isolation: $($item.Name)" }
    }
    if ($WhatIf) {
        $records | Format-Table -AutoSize
        Write-Host 'WhatIf: no ASI was changed.'
        return
    }
    $moved = @()
    try {
        foreach ($item in $plan) {
            Move-Item -LiteralPath $item.Disabled -Destination $item.Active
            $moved += $item
        }
        Remove-Item -LiteralPath $manifestPath
    } catch {
        for ($i = $moved.Count - 1; $i -ge 0; $i--) {
            $item = $moved[$i]
            Move-Item -LiteralPath $item.Active -Destination $item.Disabled
        }
        throw
    }
    Write-Host 'Research ASIs restored byte-for-byte.'
}
