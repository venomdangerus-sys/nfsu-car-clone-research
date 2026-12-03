param([ValidateSet('Check','Install')][string] $Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$geo=Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
$front=Join-Path $game 'FRONTEND\FrontB.lzc'
$fix=Join-Path $game 'scripts\AddonPresentationFix.asi'
$probe=Join-Path $game 'scripts\ModelAssemblyProbe.asi'
$geoSource=Join-Path $PSScriptRoot 'artifacts\Mustang\GEOMETRY.v1-restore.BIN'
$oldGeo='B4C7FFCBAC79D6EF031A3949085B6BAD5EC15FF19231C9BB203C02144664B862'
$newGeo='574D53185932CB744F48CFB0A3599643399447C33B247BEAD09E547DE0851A7C'
$oldFront='F530E2D2AE161A44BB1728A5232444FEED477E2A4C61F75571AEF4208D8BD72A'
$newFront='B5C0EEC6F52E59D0DD4C4B3FCFDC3E3699B3F533B374D5B975C80C58E430D03D'
$fixHash='81FB7CBED117905C8D1E3956D414E8E51130188DFD202E3C43768F7812C8F72D'
function Hash([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
if(Get-Process -Name Speed -ErrorAction SilentlyContinue){throw 'Close Speed.exe.'}
if((Hash (Join-Path $game 'Speed.exe')) -ne '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'){throw 'Unexpected Speed.exe'}
if((Hash (Join-Path $game 'Global\GlobalB.lzc')) -ne '6B1C06FBC048296C1D3FFE6345B14EC24CA878DC6FA2745AD597A4B10D09F895'){throw 'Unexpected GlobalB; no change made'}
if((Hash $geoSource) -ne $oldGeo){throw 'Git recovery geometry mismatch'}
if((Hash $probe) -ne '8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'){throw 'Probe v1 was not restored'}
$geoHash=Hash $geo;$frontHash=Hash $front
if($geoHash -notin @($oldGeo,$newGeo) -or $frontHash -notin @($oldFront,$newFront)){throw 'Unknown installed Mustang/FrontB revision'}
if((Test-Path -LiteralPath $fix) -and (Hash $fix) -ne $fixHash){throw 'Unknown presentation ASI'}
if($Mode -eq 'Check'){"CHECK_OK geometry=$geoHash frontend=$frontHash";return}
if($geoHash -eq $oldGeo -and $frontHash -eq $oldFront -and -not (Test-Path -LiteralPath $fix)){'RESTORE_OK already at baseline';return}
$changed=New-Object System.Collections.ArrayList
$stages=New-Object System.Collections.ArrayList
$fixBytes=if(Test-Path -LiteralPath $fix){[IO.File]::ReadAllBytes($fix)}else{$null}
try{
 if($geoHash -ne $oldGeo){$stage=$geo+'.'+$PID+'.baseline-stage';[void]$stages.Add($stage);[IO.File]::Copy($geoSource,$stage);if((Hash $stage) -ne $oldGeo){throw 'Geometry stage mismatch'}}
 if($frontHash -ne $oldFront){
  $stage=$front+'.'+$PID+'.baseline-stage';[void]$stages.Add($stage)
  $bytes=[IO.File]::ReadAllBytes($front)
  $prefix=New-Object byte[] 31570728
  [Array]::Copy($bytes,0,$prefix,0,$prefix.Length)
  [IO.File]::WriteAllBytes($stage,$prefix)
  if((Hash $stage) -ne $oldFront){throw 'FrontB prefix mismatch'}
 }
 if(Get-Process -Name Speed -ErrorAction SilentlyContinue){throw 'Game started during rollback'}
 if($geoHash -ne $oldGeo){$recovery=[IO.File]::ReadAllBytes($geo);[IO.File]::Replace($geo+'.'+$PID+'.baseline-stage',$geo,[NullString]::Value);[void]$changed.Add([pscustomobject]@{Target=$geo;Bytes=$recovery;Hash=$geoHash})}
 if($frontHash -ne $oldFront){$recovery=[IO.File]::ReadAllBytes($front);[IO.File]::Replace($front+'.'+$PID+'.baseline-stage',$front,[NullString]::Value);[void]$changed.Add([pscustomobject]@{Target=$front;Bytes=$recovery;Hash=$frontHash})}
 if($fixBytes){[IO.File]::Delete($fix)}
 if((Hash $geo) -ne $oldGeo -or (Hash $front) -ne $oldFront -or (Test-Path -LiteralPath $fix)){throw 'Baseline verification failed'}
 'RESTORE_OK baseline 29042cc geometry/FrontB; presentation ASI removed; probe v1 retained'
}catch{
 $errorRecord=$_
 if($fixBytes -and -not (Test-Path -LiteralPath $fix)){[IO.File]::WriteAllBytes($fix,$fixBytes)}
 for($i=$changed.Count-1;$i -ge 0;$i--){$item=$changed[$i];$r=$item.Target+'.'+$PID+'.rollback-recovery';[IO.File]::WriteAllBytes($r,$item.Bytes);if((Hash $r) -ne $item.Hash){throw 'Recovery stage mismatch'};[IO.File]::Replace($r,$item.Target,[NullString]::Value)}
 throw $errorRecord
}finally{foreach($p in $stages){if(Test-Path -LiteralPath $p){[IO.File]::Delete($p)}}}
