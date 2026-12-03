param(
    [ValidateSet('Check','Install')]
    [string] $Mode = 'Check'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$game = 'C:\Games\NFSU Graphics Menu Test'
$oldHash = 'DD0D845E57C9C8757748859E351ED6BDACBED245EC2237725B553DAD3984FC07'
$newHash = 'B4C7FFCBAC79D6EF031A3949085B6BAD5EC15FF19231C9BB203C02144664B862'
$probeHash = '8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'
$baseline = Join-Path $PSScriptRoot 'artifacts\Mustang\GEOMETRY.installed-DD0D845E.BIN'
$geometryRelative = 'CarStoreAddonPrototype/artifacts/Mustang/GEOMETRY.BIN'
$probe = Join-Path $PSScriptRoot 'artifacts\ModelAssemblyProbe.asi'
$probeTarget = Join-Path $game 'scripts\ModelAssemblyProbe.asi'

function Invoke-ProjectGit {
    param([string[]] $Arguments)
    $previousPreference = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $result = & git -C $root -c "safe.directory=$root" -c "core.excludesFile=$root\.gitignore" -c "user.name=Codex" -c "user.email=codex@localhost" @Arguments 2>&1
        $gitCode = $LASTEXITCODE
    } finally { $ErrorActionPreference = $previousPreference }
    if ($gitCode -ne 0) { throw "Git failed ($gitCode): $($result -join [Environment]::NewLine)" }
    @($result | ForEach-Object { $_.ToString() })
}
function Assert-Hash([string] $Path, [string] $Expected) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Expected) { throw "Unexpected SHA-256: $Path" }
}
function Assert-Closed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before installation.' }
}

Assert-Closed
Assert-Hash $baseline $oldHash
Assert-Hash $probe $probeHash
Assert-Hash (Join-Path $PSScriptRoot 'artifacts\Mustang\GEOMETRY.BIN') $newHash
if ((Test-Path -LiteralPath $probeTarget) -and (Get-FileHash -LiteralPath $probeTarget).Hash -ne $probeHash) {
    throw 'Unexpected existing ModelAssemblyProbe.asi; it has not been overwritten.'
}
$staged = @(Invoke-ProjectGit -Arguments @('diff','--cached','--name-only'))
if ($staged.Count) { throw 'The Git index contains other staged work. Commit or unstage it before running this script.' }
$null = Invoke-ProjectGit -Arguments @('var','GIT_AUTHOR_IDENT')
$null = Invoke-ProjectGit -Arguments @('var','GIT_COMMITTER_IDENT')
& (Join-Path $PSScriptRoot 'Deploy-TwoCarCandidate.ps1') -Mode Check
if ($Mode -eq 'Check') {
    'CHECK_OK. No game files or Git objects were changed.'
    return
}

# Retain the exact previously installed binary in Git before replacing it.
$tracked = @(Invoke-ProjectGit -Arguments @('ls-files','--',$geometryRelative))
if (-not $tracked.Count) {
    $object = @(Invoke-ProjectGit -Arguments @('hash-object','-w','--',$baseline))
    if ($object.Count -ne 1 -or $object[0] -notmatch '^[a-f0-9]{40}$') { throw 'Invalid baseline Git object.' }
    $null = Invoke-ProjectGit -Arguments @('update-index','--add','--cacheinfo',"100644,$($object[0]),$geometryRelative")
    $null = Invoke-ProjectGit -Arguments @('add','--','CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.BIN')
    Invoke-ProjectGit -Arguments @('commit','-m','Preserve installed Mustang visuals before removing donor solids')
}

Assert-Closed
& (Join-Path $PSScriptRoot 'Deploy-TwoCarCandidate.ps1') -Mode Install
Assert-Closed
Copy-Item -LiteralPath $probe -Destination $probeTarget
Assert-Hash (Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN') $newHash
Assert-Hash $probeTarget $probeHash
& (Join-Path $PSScriptRoot 'Deploy-TwoCarCandidate.ps1') -Mode Check

$files = @(
    'CarStoreAddonPrototype/Deploy-TwoCarCandidate.ps1',
    'CarStoreAddonPrototype/Restore-SpecialCarPresets.ps1',
    'CarStoreAddonPrototype/Finish-MustangVisualCandidate.ps1',
    'CarStoreAddonPrototype/ModelAssemblyProbe.cpp',
    'CarStoreAddonPrototype/build-model-assembly-probe.cmd',
    'CarStoreAddonPrototype/MUSTANG_VISUAL_CANDIDATE_STATUS.md',
    'CarStoreAddonPrototype/artifacts/ModelAssemblyProbe.asi',
    'CarStoreAddonPrototype/artifacts/Mustang/GEOMETRY.BIN',
    'CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.BIN',
    'NikkiInspect/BuildMustangGeometry.cs',
    'NikkiInspect/Build-MustangGeometry.ps1',
    'NFSU1_Addon_Garage_Investigation.md'
)
$null = Invoke-ProjectGit -Arguments (@('add','--') + $files)
$changes = @(Invoke-ProjectGit -Arguments @('diff','--cached','--name-only'))
if (@($changes | Where-Object { $_ -notin $files }).Count) { throw 'Unexpected staged path; commit has not been made.' }
if ($changes.Count) {
    $bodyPath = Join-Path $PSScriptRoot 'mustang-commit-message.tmp'
    try {
        @'
Remove Sentra body overlays and observe native Mustang assembly

Package the author's 25 original solids instead of 25 plus 323 donor solids.
Rebind 21 source texture references 11D467B1 (SENTRA_SKIN1) to 425AD463
(MUSTANG_SKIN1). Geometry SHA-256 B4C7FFCBAC79D6EF031A3949085B6BAD5EC15FF19231C9BB203C02144664B862.
Preserve original vertices, sorted solid tables and 128-byte alignment.

Add read-only ModelAssemblyProbe at constructor CALLs 005699CA/0056A0A7.
Preserve all arguments and RET 0xC. Log part LOD hashes, resolved solids,
texture/material pointers, enabled/draw flags and starter Acura resource
7343F8/7343FC, selector metadata, variant 69 unlock byte and XMOD_PRESET key.
The diagnostic changes no part selections or saves. Runtime results pending.

Restore resource 34A08 through a signature-checked reversible script, and
initialize PackageWork after param() for Windows PowerShell 5.1 compatibility.
Retain existing race, catalog and AI modules. Record limits and precise hashes
in the investigation and candidate protocol. Offline checks passed; no claim
of completed wheel/glass, starter-preset or customization runtime validation.
'@ | Set-Content -LiteralPath $bodyPath -Encoding UTF8
        Invoke-ProjectGit -Arguments @('commit','--file',$bodyPath)
    } finally {
        if (Test-Path -LiteralPath $bodyPath) { Remove-Item -LiteralPath $bodyPath -Force }
    }
}
$revision = @(Invoke-ProjectGit -Arguments @('rev-parse','--short','HEAD'))
"INSTALL_OK. Git $revision. Next log: $game\scripts\ModelAssemblyProbe.log"
