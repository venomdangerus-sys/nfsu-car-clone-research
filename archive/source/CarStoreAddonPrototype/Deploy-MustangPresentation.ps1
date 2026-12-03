param(
    [ValidateSet('Check','Install')]
    [string] $Mode = 'Check'
)
$ErrorActionPreference = 'Stop'
$game = 'C:\Games\NFSU Graphics Menu Test'
$project = $PSScriptRoot
$root = Split-Path -Parent $project
$source = Join-Path $project 'artifacts'

function Assert-Hash([string] $Path, [string] $Expected) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing file: $Path" }
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    if ($actual -ne $Expected) { throw "Unexpected SHA-256: $Path ($actual)" }
}
function Assert-Closed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before installation.' }
}
function Invoke-ProjectGit([string[]] $Arguments) {
    $old = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $result = & git -C $root -c "safe.directory=$root" -c "core.excludesFile=$root\.gitignore" -c 'user.name=Codex' -c 'user.email=codex@localhost' @Arguments 2>&1
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $old }
    if ($code -ne 0) { throw "Git failed ($code): $($result -join [Environment]::NewLine)" }
    @($result | ForEach-Object { $_.ToString() } | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
}

$items = @(
    [pscustomobject]@{ Relative='CARS\MUSTANG\GEOMETRY.BIN'; Old='B4C7FFCBAC79D6EF031A3949085B6BAD5EC15FF19231C9BB203C02144664B862'; New='574D53185932CB744F48CFB0A3599643399447C33B247BEAD09E547DE0851A7C'; Source=(Join-Path $source 'Mustang\GEOMETRY.BIN'); Kind='Copy' },
    [pscustomobject]@{ Relative='FRONTEND\FrontB.lzc'; Old='F530E2D2AE161A44BB1728A5232444FEED477E2A4C61F75571AEF4208D8BD72A'; New='B5C0EEC6F52E59D0DD4C4B3FCFDC3E3699B3F533B374D5B975C80C58E430D03D'; Source=(Join-Path $source 'Mustang\LOGO.TPK'); Kind='AppendLogo' },
    [pscustomobject]@{ Relative='scripts\ModelAssemblyProbe.asi'; Old='8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'; New='8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'; Source=(Join-Path $source 'ModelAssemblyProbe.asi'); Kind='Copy' },
    [pscustomobject]@{ Relative='scripts\AddonPresentationFix.asi'; Old=''; Previous='B823F61E97C943617173DDA1B56D51689094164F90EA3E5D8D07A368A00A9196'; New='1721946C4675D9EC173187D93A3807196B36C86091A5CB5E06BB4ABB13F74239'; Source=(Join-Path $source 'AddonPresentationFix.asi'); Kind='Copy' }
)

Assert-Closed
Assert-Hash (Join-Path $game 'Speed.exe') '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'
Assert-Hash (Join-Path $game 'Global\GlobalB.lzc') '6B1C06FBC048296C1D3FFE6345B14EC24CA878DC6FA2745AD597A4B10D09F895'
Assert-Hash (Join-Path $game 'scripts\AIRaceTuningRestore.asi') '2BDF9750C4CF5F43E9EB15C4316D610524E435902F0D087583BE74DD5C256A67'
Assert-Hash (Join-Path $game 'scripts\CarStoreAddonPrototype.asi') 'F443F167F5975C6965FE75F87E22537094E54179FAFED892EDD104AEAE0A28A2'
Assert-Hash (Join-Path $game 'scripts\RaceCarBridge.asi') 'E5EAE3ADA8ADEBBD2EE9F4EC718BA7602D929179217FFC2BAD99F55E3DFEA2B9'
Assert-Hash (Join-Path $game 'scripts\QuickRaceProfileNullGuard.asi') 'C9807C464A67E07E59DEE0F3E9EF4838B68205B88198987D07CFFCB60B1BB0F5'
Assert-Hash (Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN') 'E45EAAC04C2CABE8CF51D3D7E6008999D2D45932A878F59A67557F2EE215A33E'
Assert-Hash (Join-Path $game 'CARS\MUSTANG\VINYLS.BIN') '090946F068A08B8BFD62AE34A6A4BAED44D8C53C84158C061A81F9803BF2BC49'
Assert-Hash (Join-Path $source 'Mustang\LOGO.TPK') 'CC075787F657C6C41B96F19AAC6307141D8FA61EDA23FE0DE77D8B850668DE5F'
Assert-Hash (Join-Path $source 'Mustang\SECONDARY_LOGO_MUSTANG.dds') '5A3E6C670C4210787D2CF24C009C2F4A17C2D7A79E4C240A2370CB053B8CB2E8'
Assert-Hash (Join-Path $project 'assets\MustangLabel.png') '10398F008E88A0567C89968741BAEC70F64D17E277C3DB7595B8423384D8E17B'
foreach ($item in $items) {
    if ($item.Kind -eq 'Copy') { Assert-Hash $item.Source $item.New }
    $item | Add-Member -NotePropertyName Target -NotePropertyValue (Join-Path $game $item.Relative)
    $current = if (Test-Path -LiteralPath $item.Target -PathType Leaf) { (Get-FileHash -LiteralPath $item.Target -Algorithm SHA256).Hash } else { '' }
    if ($current -notin @($item.Old,$item.New,$item.Previous)) { throw "Unrecognized installed file: $($item.Target) ($current)" }
    $item | Add-Member -NotePropertyName Current -NotePropertyValue $current
}
$pending = @($items | Where-Object { $_.Current -ne $_.New })
$initialIndex = @(Invoke-ProjectGit -Arguments @('diff','--cached','--name-only'))
if ($initialIndex.Count) { throw 'Git index already contains staged work. Unstage it before installation.' }
if ($Mode -eq 'Check') { "CHECK_OK. Pending files: $($pending.Count)."; return }
$stagedNames = New-Object System.Collections.ArrayList
$done = New-Object System.Collections.ArrayList
try {
    foreach ($item in $pending) {
        $stage = $item.Target + '.' + $PID + '.mustang-stage'
        if (Test-Path -LiteralPath $stage) { throw "Stage already exists: $stage" }
        $item | Add-Member -NotePropertyName Stage -NotePropertyValue $stage
        [void]$stagedNames.Add($stage)
        if ($item.Kind -eq 'Copy') {
            [IO.File]::Copy($item.Source,$stage)
        } else {
            $base = [IO.File]::ReadAllBytes($item.Target)
            $logo = [IO.File]::ReadAllBytes($item.Source)
            $gap = (128 - ($base.Length % 128)) % 128
            if ($gap -lt 8) { $gap += 128 }
            $padding = New-Object byte[] $gap
            $encodedGap = [BitConverter]::GetBytes([int]($gap-8))
            [Array]::Copy($encodedGap,0,$padding,4,4)
            $out = New-Object byte[] ($base.Length + $gap + $logo.Length)
            [Array]::Copy($base,0,$out,0,$base.Length)
            [Array]::Copy($padding,0,$out,$base.Length,$gap)
            [Array]::Copy($logo,0,$out,$base.Length+$gap,$logo.Length)
            [IO.File]::WriteAllBytes($stage,$out)
        }
        Assert-Hash $stage $item.New
    }
    Assert-Closed
    foreach ($item in $pending) {
        if ($item.Current) { Assert-Hash $item.Target $item.Current }
        elseif (Test-Path -LiteralPath $item.Target) { throw "New target appeared: $($item.Target)" }
        $recovery = if ($item.Current) { [IO.File]::ReadAllBytes($item.Target) } else { $null }
        $item | Add-Member -NotePropertyName Recovery -NotePropertyValue $recovery
        if ($item.Current) { [IO.File]::Replace($item.Stage,$item.Target,[NullString]::Value) }
        else { [IO.File]::Move($item.Stage,$item.Target) }
        [void]$done.Add($item)
    }
    foreach ($item in $items) { Assert-Hash $item.Target $item.New }
} catch {
    $originalError = $_
    for ($i=$done.Count-1; $i -ge 0; $i--) {
        $item = $done[$i]
        if ($item.Current) {
            $recoveryStage = $item.Target + '.' + $PID + '.mustang-recovery'
            [IO.File]::WriteAllBytes($recoveryStage,$item.Recovery)
            Assert-Hash $recoveryStage $item.Current
            [IO.File]::Replace($recoveryStage,$item.Target,[NullString]::Value)
        } elseif ((Get-FileHash -LiteralPath $item.Target -Algorithm SHA256).Hash -eq $item.New) {
            [IO.File]::Delete($item.Target)
        }
    }
    throw $originalError
} finally {
    foreach ($stage in $stagedNames) { if (Test-Path -LiteralPath $stage) { [IO.File]::Delete($stage) } }
}

$paths = @(
 'CarStoreAddonPrototype/AddonPresentationFix.cpp',
 'CarStoreAddonPrototype/ModelAssemblyProbe.cpp',
 'CarStoreAddonPrototype/build-addon-presentation-fix.cmd',
 'CarStoreAddonPrototype/build-model-assembly-probe.cmd',
 'CarStoreAddonPrototype/Deploy-MustangPresentation.ps1',
 'CarStoreAddonPrototype/Fix-StartupD3D.ps1',
 'CarStoreAddonPrototype/MUSTANG_VISUAL_CANDIDATE_STATUS.md',
 'CarStoreAddonPrototype/MUSTANG_PRESENTATION_FIX_STATUS.md',
 'CarStoreAddonPrototype/assets/MustangLabel.png',
 'CarStoreAddonPrototype/artifacts/AddonPresentationFix.asi',
 'CarStoreAddonPrototype/artifacts/ModelAssemblyProbe.asi',
 'CarStoreAddonPrototype/artifacts/Mustang/GEOMETRY.BIN',
 'CarStoreAddonPrototype/artifacts/Mustang/LOGO.TPK',
 'CarStoreAddonPrototype/artifacts/Mustang/SECONDARY_LOGO_MUSTANG.dds',
 'NikkiInspect/BuildMustangGeometry.cs',
 'NikkiInspect/BuildMustangLogo.cs',
 'NikkiInspect/Convert-MustangLogo.mjs',
 'NFSU1_Addon_Garage_Investigation.md'
)
$staged = @(Invoke-ProjectGit -Arguments @('diff','--cached','--name-only'))
if ($staged.Count) { throw 'Game files installed, but Git index already contains staged work. Commit the exact paths manually.' }
$null = Invoke-ProjectGit -Arguments (@('add','--')+$paths)
$staged = @(Invoke-ProjectGit -Arguments @('diff','--cached','--name-only'))
if (@($staged | Where-Object { $_ -notin $paths }).Count) { throw 'Unexpected staged Git path; no commit made.' }
if ($staged.Count) {
    $messagePath = Join-Path $project 'mustang-presentation-commit.tmp'
    $message = @'
Repair the restored Acura preset before render construction

Use only two Sentra ENGINE solids, 6FF1FF08/6FF1FF09, in the 27-solid
Mustang geometry 574D53185932CB744F48CFB0A3599643399447C33B247BEAD09E547DE0851A7C.
Attach DBModelParts key 5043B088 to RideInfo slot 12 only when carIndex 40
and the slot is empty; preserve existing customization.

Append isolated SECONDARY_LOGO_MUSTANG (A19A3895) as 256x64 alpha
texture to FrontB without changing its original prefix. Override the
Quick Race and career availability tests only for verified INTEGRA
XMOD_PRESET resource variant 69, preset E3685AA9 and selector 30C5850D.
No profile save or global unlock byte is written.

The expanded ModelAssemblyProbe remains replaced by the proven v1 probe.
The XMOD preset reached CarRenderInfo with index 0 (GOLF model hash
00163087), RideInfo+490=0 and a valid INTEGRA stock wheel part. At
0056A370 Speed.exe read wheel+14 and faulted. For this verified selector
and only when index=0 and the wheel slot is empty, set RideInfo index=14
and attach INTEGRA wheel part 4CB0A5C4 from DBModelParts before the
original constructor resumes. No profile or on-disk asset is changed.

The unrelated startup failure was D3DERR_INVALIDCALL for exclusive
fullscreen 1536x960, followed by a null device dereference at 004082C7.
Fix-StartupD3D.ps1 switches the WidescreenFix INI to borderless fullscreen
with exact SHA-256 preflight and a byte-exact revert mode. User confirmed
the game reached vehicle selection after this setting changed.

All hooks check Speed.exe SHA-256 and original bytes. In-game Acura
selection with this candidate remains to be verified. Mustang wheels
remain unresolved. Other AI, catalog and bridge ASIs are unchanged.
'@
    [IO.File]::WriteAllText($messagePath,$message,(New-Object System.Text.UTF8Encoding $false))
    try { $null = Invoke-ProjectGit -Arguments @('commit','--file',$messagePath) }
    finally { if (Test-Path -LiteralPath $messagePath) { [IO.File]::Delete($messagePath) } }
}
$revision = @(Invoke-ProjectGit -Arguments @('rev-parse','--short','HEAD'))
"INSTALL_OK. Git $revision. Logs: $game\scripts\AddonPresentationFix.log ; $game\scripts\ModelAssemblyProbe.log"
