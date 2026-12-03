param([ValidateSet('Check','Install')][string] $Mode='Check')
$ErrorActionPreference='Stop'
$game='C:\Games\NFSU Graphics Menu Test'
$target=Join-Path $game 'scripts\ModelAssemblyProbe.asi'
$source=Join-Path $PSScriptRoot 'artifacts\ModelAssemblyProbe.v1-restore.asi'
$bad='96000B5A0C22C91354DDB93C1BE824E0F82B19EF86B03FA815D184DF3AB86420'
$good='8FC1DC9359CEE07B4A8B7FE571D878C2ACFAC4DD773ABA3D558B8C93B507BF37'
if(Get-Process -Name Speed -ErrorAction SilentlyContinue){throw 'Close Speed.exe first.'}
if((Get-FileHash -LiteralPath (Join-Path $game 'Speed.exe') -Algorithm SHA256).Hash -ne '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F'){throw 'Unexpected Speed.exe'}
if((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $good){throw 'Unexpected Git recovery asset'}
$current=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
if($current -notin @($good,$bad)){throw "Unexpected installed probe $current"}
if($Mode -eq 'Check'){"CHECK_OK current=$current";return}
if($current -eq $good){'RESTORE_OK already installed';return}
$stage=$target+'.'+$PID+'.restore-stage'
try{
 [IO.File]::Copy($source,$stage)
 if((Get-FileHash -LiteralPath $stage -Algorithm SHA256).Hash -ne $good){throw 'Stage mismatch'}
 if(Get-Process -Name Speed -ErrorAction SilentlyContinue){throw 'Game started during restore'}
 if((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $bad){throw 'Target changed'}
 [IO.File]::Replace($stage,$target,[NullString]::Value)
 if((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $good){throw 'Restore verification failed'}
 'RESTORE_OK ModelAssemblyProbe v1'
}finally{if(Test-Path -LiteralPath $stage){[IO.File]::Delete($stage)}}
