[CmdletBinding()]
param(
    [string]$GameRoot = 'C:\Games\NFSU Graphics Menu Test',
    [string]$ArchivePath,
    [string]$NewCar,
    [string]$Donor,
    [string]$Manufacturer,
    [string]$WorkspaceRoot
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2
$toolRoot=$PSScriptRoot
$projectRoot=Split-Path -Parent $toolRoot
$backend=Join-Path $toolRoot 'bin\AuditBackend.dll'
$dotnet=Join-Path $projectRoot 'dotnet-x86\dotnet.exe'

function Hash-File([string]$p) { (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToUpperInvariant() }
function Ask([string]$v,[string]$prompt) { if (-not [string]::IsNullOrWhiteSpace($v)) { return $v.Trim() }; return (Read-Host $prompt).Trim() }
function Read-Chunks([byte[]]$b,[int]$start,[int]$end) {
    $list=New-Object System.Collections.Generic.List[object]; $o=$start
    while ($o -lt $end) {
        if (($end-$o) -lt 8) { throw ('Truncated GEOMETRY chunk at 0x{0:X}' -f $o) }
        $n=[long][BitConverter]::ToUInt32($b,$o+4)
        if ($n -gt [int]::MaxValue -or $n+8 -gt ($end-$o)) { throw ('Invalid GEOMETRY chunk size at 0x{0:X}' -f $o) }
        $list.Add([pscustomobject]@{Id=[BitConverter]::ToUInt32($b,$o);Offset=$o;Size=[int]$n}); $o+=8+[int]$n
    }
    return $list.ToArray()
}
function Read-MeshKeys([string]$p) {
    $b=[IO.File]::ReadAllBytes($p)
    if ($b.Length -lt 8 -or ('{0:X8}' -f [BitConverter]::ToUInt32($b,0)) -ne '80134000') { throw 'Unknown GEOMETRY.BIN container signature.' }
    $len=[long][BitConverter]::ToUInt32($b,4)
    if ($len+8 -gt $b.Length) { throw 'GEOMETRY container length exceeds file.' }
    $top=@(Read-Chunks $b 8 (8+[int]$len))
    $t=@($top | Where-Object {('{0:X8}' -f $_.Id) -eq '80134001'})
    if ($t.Count -ne 1) { throw ('Expected one mesh table; found {0}.' -f $t.Count) }
    $children=@(Read-Chunks $b ($t[0].Offset+8) ($t[0].Offset+8+$t[0].Size))
    $h=@($children | Where-Object {('{0:X8}' -f $_.Id) -eq '00134002'})
    $k=@($children | Where-Object {('{0:X8}' -f $_.Id) -eq '00134003'})
    if ($h.Count -ne 1 -or $k.Count -ne 1) { throw 'Missing or duplicated GEOMETRY header/hash chunk.' }
    $count=[long][BitConverter]::ToUInt32($b,$h[0].Offset+20)
    if ($count -gt 100000 -or $k[0].Size -ne 8*$count) { throw 'GEOMETRY mesh count and hash table size differ.' }
    $set=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    for ($i=0;$i -lt $count;$i++) { [void]$set.Add(('{0:X8}' -f [BitConverter]::ToUInt32($b,$k[0].Offset+8+8*$i))) }
    return [pscustomobject]@{Count=[int]$count;Unique=$set.Count;Keys=$set}
}
function Lod-Key([object]$v) {
    $s=([string]$v).Trim()
    if ($s -match '^(?i:0x)?([0-9a-f]{1,8})$') {
        $k=$matches[1].ToUpperInvariant().PadLeft(8,'0')
        if ($k -ne '00000000') { return $k }
    }
    return $null
}
function Expected-MipBytes([int]$w,[int]$h,[string]$compression,[int]$levels) {
    if ($w -lt 1 -or $h -lt 1 -or $levels -lt 1 -or $levels -gt 16) { return -1 }
    if ($compression -notmatch 'DXTC[135]|DXT[135]') { return -1 }
    $block=16; if ($compression -match 'DXTC1|DXT1') { $block=8 }; $total=[long]0
    for ($n=0;$n -lt $levels;$n++) { $total += [long][Math]::Ceiling($w/4.0)*[long][Math]::Ceiling($h/4.0)*$block; $w=[Math]::Max(1,($w -shr 1)); $h=[Math]::Max(1,($h -shr 1)) }
    return $total
}
Write-Host 'CarModWorkshop: read-only game audit + isolated candidate staging.'
Write-Host 'The script never installs into the game and never runs files from the mod.'
$GameRoot=Ask $GameRoot 'Game folder'
$ArchivePath=Ask $ArchivePath 'ZIP file or extracted folder with one car'
$NewCar=(Ask $NewCar 'New internal car name').ToUpperInvariant()
$Donor=(Ask $Donor 'Donor car name from GlobalB').ToUpperInvariant()
if ([string]::IsNullOrWhiteSpace($Manufacturer)) {$Manufacturer=Read-Host 'Manufacturer (optional)'}
if ([string]::IsNullOrWhiteSpace($WorkspaceRoot)) {$WorkspaceRoot=Join-Path $env:LOCALAPPDATA 'CarModWorkshop\sessions'}
if ($NewCar -notmatch '^[A-Z0-9_]{2,32}$' -or $Donor -notmatch '^[A-Z0-9_]{2,32}$') {throw 'Names must contain only A-Z, 0-9, underscore; length 2-32.'}

$GameRoot=[IO.Path]::GetFullPath($GameRoot); $ArchivePath=[IO.Path]::GetFullPath($ArchivePath); $WorkspaceRoot=[IO.Path]::GetFullPath($WorkspaceRoot)
$global=Join-Path $GameRoot 'Global\GlobalB.lzc'; $cars=Join-Path $GameRoot 'CARS'; $donorDir=Join-Path $cars $Donor
foreach($p in @($global,$donorDir,$backend,$dotnet,$ArchivePath)){if(-not(Test-Path -LiteralPath $p)){throw ('Required path not found: '+$p)}}
$lockPath=Join-Path $toolRoot 'bin\backend-lock.json'
if(-not(Test-Path -LiteralPath $lockPath)){throw 'Backend lock is missing. Rebuild with build-audit-backend.cmd.'}
$lock=Get-Content -LiteralPath $lockPath -Raw | ConvertFrom-Json
foreach($item in @($lock.files)){$path=Join-Path (Join-Path $toolRoot 'bin') ([string]$item.path);if(-not(Test-Path -LiteralPath $path)){throw ('Backend dependency missing: '+$item.path)};$actual=Hash-File $path;if($actual -ne [string]$item.sha256){throw ('Backend hash mismatch: '+$item.path)}}
$gameExe=[IO.Path]::GetFullPath((Join-Path $GameRoot 'Speed.exe'))
$runningGame=@(Get-Process -Name Speed -ErrorAction SilentlyContinue | Where-Object { try { if([string]::IsNullOrWhiteSpace($_.Path)){$true}else{[IO.Path]::GetFullPath($_.Path) -ieq $gameExe} } catch {$true} })
if($runningGame.Count){throw 'Close Speed.exe from the selected game folder so the snapshot stays stable.'}
foreach($f in @('GEOMETRY.BIN','TEXTURES.BIN')){if(-not(Test-Path (Join-Path $donorDir $f) -PathType Leaf)){throw ('Donor is missing '+$f)}}

$sid='{0}-{1}' -f $NewCar,(Get-Date -Format 'yyyyMMdd-HHmmss-fff')
$session=Join-Path $WorkspaceRoot $sid; $candidate=Join-Path $session 'candidate'
New-Item -ItemType Directory -Path $candidate -Force | Out-Null
$geom=Join-Path $candidate 'GEOMETRY.BIN'; $tex=Join-Path $candidate 'TEXTURES.BIN'
$source=''; $exeEntries=@()

if(Test-Path -LiteralPath $ArchivePath -PathType Container){
    $gf=@(Get-ChildItem -LiteralPath $ArchivePath -Filter GEOMETRY.BIN -File -Recurse)
    $tf=@(Get-ChildItem -LiteralPath $ArchivePath -Filter TEXTURES.BIN -File -Recurse)
    if($gf.Count -ne 1 -or $tf.Count -ne 1){throw ('Expected one GEOMETRY/TEXTURES pair; found {0}/{1}. Pass the exact car folder.' -f $gf.Count,$tf.Count)}
    if($gf[0].DirectoryName -ne $tf[0].DirectoryName){throw 'GEOMETRY.BIN and TEXTURES.BIN are in different folders.'}
    if($gf[0].Length -gt 536870912 -or $tf[0].Length -gt 536870912){throw 'A BIN file exceeds the 512 MiB safety limit.'}
    Copy-Item -LiteralPath $gf[0].FullName -Destination $geom; Copy-Item -LiteralPath $tf[0].FullName -Destination $tex
    $source=$gf[0].DirectoryName
    $exeEntries=@(Get-ChildItem -LiteralPath $ArchivePath -Filter *.exe -File -Recurse | ForEach-Object {$_.FullName})
}
elseif([IO.Path]::GetExtension($ArchivePath) -ieq '.zip'){
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $z=[IO.Compression.ZipFile]::OpenRead($ArchivePath)
    try{
        $entries=@($z.Entries | Where-Object {-not [string]::IsNullOrEmpty($_.Name)})
        $ge=@($entries | Where-Object {$_.Name -ieq 'GEOMETRY.BIN'}); $te=@($entries | Where-Object {$_.Name -ieq 'TEXTURES.BIN'})
        if($ge.Count -ne 1 -or $te.Count -ne 1){throw ('Expected one BIN pair in ZIP; found {0}/{1}. Pass one model per archive.' -f $ge.Count,$te.Count)}
        $gp=[IO.Path]::GetDirectoryName(($ge[0].FullName -replace '/','\')); $tp=[IO.Path]::GetDirectoryName(($te[0].FullName -replace '/','\'))
        if($gp -ne $tp){throw 'BIN files in ZIP are in different folders.'}
        if($ge[0].Length -gt 536870912 -or $te[0].Length -gt 536870912){throw 'A BIN file exceeds the 512 MiB safety limit.'}
        foreach($pair in @(@($ge[0],$geom),@($te[0],$tex))){
            $src=$pair[0].Open(); try{$dst=[IO.File]::Open($pair[1],[IO.FileMode]::CreateNew);try{$src.CopyTo($dst)}finally{$dst.Dispose()}}finally{$src.Dispose()}
        }
        $source=$ArchivePath+'!/'+$ge[0].FullName
        $exeEntries=@($entries | Where-Object {[IO.Path]::GetExtension($_.Name) -ieq '.exe'} | ForEach-Object {$_.FullName})
    }finally{$z.Dispose()}
}else{throw 'Only ZIP and extracted folders are supported. Extract RAR manually; the workshop does not run third-party extractors.'}

$backendJson=Join-Path $session 'audit-backend.json'
$out=& $dotnet $backend $global $tex $NewCar $Donor $backendJson 2>&1
$exitCode=$LASTEXITCODE
if($out){$out | ForEach-Object {Write-Host $_}}
if($exitCode -ne 0 -or -not(Test-Path $backendJson)){throw ('Nikki backend failed (code {0}); staged files are in {1}. Game files remain untouched.' -f $exitCode,$session)}
$audit=Get-Content -LiteralPath $backendJson -Raw | ConvertFrom-Json
$names=@($audit.cars | ForEach-Object {[string]$_.name})
if($names -notcontains $Donor){throw ('Donor absent from GlobalB: '+$Donor)}
if($names -contains $NewCar){throw ('CarTypeInfo name already exists: '+$NewCar)}
if([string]$audit.partsOwner -ne $Donor){throw ('Backend returned parts for '+$audit.partsOwner+', expected '+$Donor)}
if(Test-Path (Join-Path $cars $NewCar)){throw ('CARS folder already exists: '+$NewCar)}

$mesh=Read-MeshKeys $geom
$coverage=New-Object System.Collections.Generic.List[object]; $expected=0; $present=0
foreach($part in @($audit.parts)){
    $refs=New-Object System.Collections.Generic.List[string]
    foreach($field in @('lodA','lodB','lodC','lodD')){$key=Lod-Key $part.$field;if($key -and -not $refs.Contains($key)){$refs.Add($key)}}
    $missing=New-Object System.Collections.Generic.List[string]
    foreach($key in $refs){$expected++;if($mesh.Keys.Contains($key)){$present++}else{$missing.Add($key)}}
    $coverage.Add([pscustomobject]@{partName=$part.partName;debugName=$part.debugName;group=$part.group;expectedKeys=$refs.ToArray();present=($refs.Count-$missing.Count);total=$refs.Count;missingKeys=$missing.ToArray()})
}
$shared=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach($x in @($audit.sharedTextures)){if($x.key){[void]$shared.Add(([string]$x.key).ToUpperInvariant())}}
$collisions=@($audit.textures | Where-Object {$shared.Contains(([string]$_.key).ToUpperInvariant())})
$duplicates=@($audit.textures | Group-Object key | Where-Object {$_.Count -gt 1})
$mipIssues=New-Object System.Collections.Generic.List[object]
foreach($t in @($audit.textures)){ $expectedBytes=Expected-MipBytes ([int]$t.width) ([int]$t.height) ([string]$t.compression) ([int]$t.mipmaps); if($expectedBytes -ge 0 -and $expectedBytes -ne [long]$t.dataBytes){$mipIssues.Add([pscustomobject]@{key=$t.key;name=$t.name;width=$t.width;height=$t.height;compression=$t.compression;declaredMipmaps=$t.mipmaps;expectedBytes=$expectedBytes;actualBytes=$t.dataBytes})} }
$blockers=New-Object System.Collections.Generic.List[string]
if(@($audit.parts).Count -eq 0){$blockers.Add('Donor has no DBModelParts rows.')}
if($mesh.Unique -eq 0){$blockers.Add('Candidate GEOMETRY contains no mesh keys.')}
if(@($audit.textures).Count -eq 0){$blockers.Add('Candidate TEXTURES contains no readable textures.')}
if($expected -eq 0){$blockers.Add('Donor has no nonzero geometry LOD references.')}
$state='READY_FOR_REVIEW';if($blockers.Count){$state='BLOCKED'}
$warnings=New-Object System.Collections.Generic.List[string]
if($expected -gt $present){$warnings.Add(('Missing donor LOD mesh references: {0}/{1}' -f ($expected-$present),$expected))}
if($collisions.Count){$warnings.Add(('Texture keys intersect shared GlobalB catalog: '+$collisions.Count))}
if($duplicates.Count){$warnings.Add(('Duplicate texture-key groups: '+$duplicates.Count))}
if($mipIssues.Count){$warnings.Add(('Mip-chain length mismatches: '+$mipIssues.Count))}
if($exeEntries.Count){$warnings.Add(('Archive contains EXE files; not extracted or run: '+$exeEntries.Count))}
$warnings.Add('New-slot GlobalB registration and FE CarStore profile are not generated by this audit.')

$archiveHash=$null
if(Test-Path -LiteralPath $ArchivePath -PathType Leaf){$archiveHash=Hash-File $ArchivePath}
$snapshot=[ordered]@{
    schema='CarModWorkshop.Session.v1'; createdLocal=(Get-Date).ToString('o'); state=$state
    installPerformed=$false; gameRoot=$GameRoot; source=$source; archivePath=$ArchivePath; archiveSha256=$archiveHash
    newCar=$NewCar; donor=$Donor; manufacturer=$Manufacturer; nextGate='FE_CATALOG_ADAPTER_REQUIRED'
    inputSnapshot=[ordered]@{
        globalB=[ordered]@{sha256=(Hash-File $global);length=(Get-Item $global).Length}
        donorGeometry=[ordered]@{sha256=(Hash-File (Join-Path $donorDir 'GEOMETRY.BIN'))}
        donorTextures=[ordered]@{sha256=(Hash-File (Join-Path $donorDir 'TEXTURES.BIN'))}
    }
    candidate=[ordered]@{
        geometry=[ordered]@{sha256=(Hash-File $geom);length=(Get-Item $geom).Length;meshEntries=$mesh.Count;uniqueMeshKeys=$mesh.Unique}
        textures=[ordered]@{sha256=(Hash-File $tex);length=(Get-Item $tex).Length;count=@($audit.textures).Count;sharedKeyIntersections=$collisions.Count;duplicateKeyGroups=$duplicates.Count;mipIssues=$mipIssues.Count}
    }
    coverage=[ordered]@{owner=$audit.partsOwner;parts=$coverage.Count;expectedLodKeys=$expected;presentLodKeys=$present;missingLodKeys=($expected-$present);details=$coverage.ToArray()}
    blockers=$blockers.ToArray(); warnings=$warnings.ToArray(); archiveExecutables=$exeEntries
}
$snapshot | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $session 'session.json') -Encoding UTF8
$mipJson=ConvertTo-Json -InputObject ([object[]]$mipIssues.ToArray()) -Depth 4
Set-Content -LiteralPath (Join-Path $session 'texture-mip-issues.json') -Value $mipJson -Encoding UTF8
$blockerText=if($blockers.Count){($blockers | ForEach-Object {'- '+$_}) -join [Environment]::NewLine}else{'- None'}
$check=@"
# CarModWorkshop — $NewCar

State: $state
Game files modified: no
Candidate folder: $candidate

## Automatic checks
- GEOMETRY entries: $($mesh.Count); unique keys: $($mesh.Unique)
- Donor parts: $($coverage.Count)
- Donor LOD mesh keys: $present / $expected present
- Candidate textures: $(@($audit.textures).Count)
- Shared-key intersections: $($collisions.Count)
- Duplicate-key groups: $($duplicates.Count)
- Mip chain mismatches: $($mipIssues.Count)

## Structural blockers
$blockerText

## Warnings
$(($warnings | ForEach-Object {'- '+$_}) -join [Environment]::NewLine)

## Manual checklist
1. Confirm the stock body, wheel meshes, front/rear lights, engine, windows and bumpers in the intended model.
2. Map each missing LOD key to a part and decide if the option is required; compare the actual mesh/material/texture references.
3. Resolve texture collisions, duplicate keys and mip issues using names, dimensions and data hashes in audit-backend.json.
4. Confirm unique CarTypeInfo and DBModelParts entries and car-owned mesh/texture keys.
5. Add a build-specific FE CarStore profile; this workshop marks the gate FE_CATALOG_ADAPTER_REQUIRED.
6. Install only with a separate SHA-256-guarded package on a test copy, then check garage, tuning, Quick Race, AI and switching between cars.

This tool only stages GEOMETRY.BIN/TEXTURES.BIN and records the audit. It does not edit GlobalB, Speed.exe or game files.
"@
Set-Content -LiteralPath (Join-Path $session 'CHECKLIST_RU.md') -Value $check -Encoding UTF8
Write-Host ''
Write-Host ('Audit state: {0}; LOD coverage {1}/{2}; shared texture keys {3}; mip issues {4}.' -f $state,$present,$expected,$collisions.Count,$mipIssues.Count)
Write-Host ('Session report: '+(Join-Path $session 'CHECKLIST_RU.md'))
Write-Host 'No game files were installed or modified.'
if($state -eq 'BLOCKED'){exit 2}
