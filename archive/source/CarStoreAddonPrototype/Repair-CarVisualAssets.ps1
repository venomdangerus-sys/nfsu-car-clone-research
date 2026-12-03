param(
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode = 'Check',
    [switch] $Commit
)
$ErrorActionPreference = 'Stop'
if ($Commit -and $Mode -ne 'Install') { throw '-Commit requires -Mode Install.' }
$game = 'C:\Games\NFSU Graphics Menu Test'

function Get-BytesHash([byte[]] $Bytes) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-', '') }
    finally { $sha.Dispose() }
}

function Set-Key([byte[]] $Bytes, [int] $Offset, [uint32] $Key) {
    [BitConverter]::GetBytes($Key).CopyTo($Bytes, $Offset)
}

function Set-TextureName([byte[]] $Bytes, [int] $Offset, [string] $Name) {
    $nameBytes = [Text.Encoding]::ASCII.GetBytes($Name)
    if ($nameBytes.Length -ge 24) { throw 'Texture name exceeds its field.' }
    [Array]::Clear($Bytes, $Offset, 24)
    $nameBytes.CopyTo($Bytes, $Offset)
}

function Assert-Closed {
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before changing game files.' }
}

function Replace-Asset($File, [byte[]] $Bytes, [string] $Before, [string] $After) {
    $stage = Join-Path (Split-Path -Parent $File.Path) ('car-asset-' + [Guid]::NewGuid().ToString('N') + '.stage')
    try {
        [IO.File]::WriteAllBytes($stage, $Bytes)
        if ((Get-FileHash -LiteralPath $stage).Hash -ne $After) { throw "Staged file failed verification: $stage" }
        Assert-Closed
        if ((Get-FileHash -LiteralPath $File.Path).Hash -ne $Before) { throw "Target changed before replacement: $($File.Path)" }
        [IO.File]::Replace($stage, $File.Path, [NullString]::Value)
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
    }
}

$miniGeometry = Join-Path $game 'CARS\COOPERS\GEOMETRY.BIN'
if ((Get-FileHash -LiteralPath $miniGeometry).Hash -ne 'AFC68D289C7F0045D1A80CC4D6E7138A31916155F2EDA56ECFBB16C8ACD295BD') {
    throw 'Unexpected MINI geometry. The LOD keys must match the verified archive.'
}

$files = @(
    [pscustomobject]@{ Name='MustangTextures'; Path=(Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN')
        Old='D95AE01E75DFF2ADBC27B55A50A37587F02456655E5D51ED38EDA4BE19546757'
        New='F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814' }
    [pscustomobject]@{ Name='MustangGeometry'; Path=(Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN')
        Old='ED0A3B80C592F1037A78931FA7FEBCECF7AEAB8BC8DCBFF80B4372C422254C6A'
        New='DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93' }
    [pscustomobject]@{ Name='MiniParts'; Path=(Join-Path $game 'Global\GlobalB.lzc')
        Old='6166C8EB6019C61444126D5D8DBD75D56AF9B9BE550003070ADBBC0DB8604952'
        New='9F18A3E2C24FF86866A4D9CC49133C56744DA1FDD1243EE3939D31959D4D8CAD' }
)

# Keep each new texture key between its original neighbors in the TPK index.
$textures = @(
    @{ OldName='SENTRA_ENGINE'; NewName='GT500_ENGINE_0B14N6D'; Old=737035393; New=641387170
        NameOffset=0x8BC; BankOffsets=@(0x124,0x27C,0x8D4); GeometryOffsets=@(0x269448,0x2722C8) }
    @{ OldName='SENTRA_LOGO'; NewName='GT500_RIM_0B14N6D'; Old=1830924700; New=1690551156
        NameOffset=0xAAC; BankOffsets=@(0x144,0x2CC,0xAC4); GeometryOffsets=@(0x2CB448) }
    @{ OldName='SENTRA_TIRE'; NewName='GT500_TIRE_01G66V8'; Old=1831206015; New=2524758787
        NameOffset=0xBA4; BankOffsets=@(0x154,0x2F4,0xBBC); GeometryOffsets=@(0x2CB450) }
)
$miniLods = @(
    @{ Offset=0x255F3C; Old=1879719970; New=2604531957 }
    @{ Offset=0x255F40; Old=1879719971; New=2604531958 }
    @{ Offset=0x255FCC; Old=0; New=1430166767 }
    @{ Offset=0x255FD0; Old=0; New=1430166768 }
    @{ Offset=0x255FD4; Old=0; New=1430166769 }
)
$direction = if ($Mode -eq 'Rollback') { 'Old' } else { 'New' }
$pending = @(
    foreach ($file in $files) {
        $original = [IO.File]::ReadAllBytes($file.Path)
        $current = Get-BytesHash $original
        if ($current -notin @($file.Old,$file.New)) { throw "Unexpected file hash: $($file.Path) $current" }
        $desired = $file.$direction
        if ($current -eq $desired) { continue }
        $candidate = [byte[]]($original.Clone())
        if ($file.Name -eq 'MiniParts') {
            foreach ($lod in $miniLods) { Set-Key $candidate $lod.Offset $lod[$direction] }
        } else {
            foreach ($texture in $textures) {
                if ($file.Name -eq 'MustangTextures') {
                    Set-TextureName $candidate $texture.NameOffset $texture[$direction+'Name']
                    foreach ($offset in $texture.BankOffsets) { Set-Key $candidate $offset $texture[$direction] }
                } else {
                    foreach ($offset in $texture.GeometryOffsets) { Set-Key $candidate $offset $texture[$direction] }
                }
            }
        }
        if ((Get-BytesHash $candidate) -ne $desired) { throw "Candidate hash mismatch: $($file.Path)" }
        [pscustomobject]@{ Path=$file.Path; Current=$current; Desired=$desired; Original=$original; Candidate=$candidate }
    }
)
if ($Mode -eq 'Check') { "CHECK_OK pending=$($pending.Count)"; return }
Assert-Closed

if ($Commit) {
    $repo = Split-Path -Parent $PSScriptRoot
    $gitArgs = @('-c', ('safe.directory=' + $repo), '-C', $repo)
    $paths = @('CarStoreAddonPrototype/Repair-CarVisualAssets.ps1','CarStoreAddonPrototype/MUSTANG_PRESENTATION_FIX_STATUS.md')
    & git @gitArgs add -- $paths
    if ($LASTEXITCODE -ne 0) { throw 'Could not stage the visual asset repair.' }
    & git @gitArgs diff --quiet HEAD -- $paths
    if ($LASTEXITCODE -eq 1) {
        & git @gitArgs -c user.name=Codex -c user.email=codex@localhost commit --only -m 'Repair Mustang texture ownership and MINI body LODs' -- $paths
        if ($LASTEXITCODE -ne 0) { throw 'Visual asset repair commit failed.' }
    } elseif ($LASTEXITCODE -ne 0) { throw 'Could not check visual asset repair changes.' }
}

$changed = [Collections.Generic.List[object]]::new()
try {
    foreach ($file in $pending) {
        Replace-Asset $file $file.Candidate $file.Current $file.Desired
        $changed.Add($file)
        if ((Get-FileHash -LiteralPath $file.Path).Hash -ne $file.Desired) { throw "Installed file failed verification: $($file.Path)" }
        "VERIFIED $($file.Path) $($file.Desired)"
    }
} catch {
    $failure = $_
    for ($i = $changed.Count - 1; $i -ge 0; $i--) {
        $file = $changed[$i]
        try { Replace-Asset $file $file.Original $file.Desired $file.Current }
        catch { Write-Warning "Rollback failed for $($file.Path): $_" }
    }
    throw $failure
}
if ($Mode -eq 'Rollback') { 'ROLLBACK_OK' } else { 'INSTALL_OK' }
