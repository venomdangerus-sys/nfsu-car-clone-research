param()
$ErrorActionPreference='Stop'
$project=Join-Path $PSScriptRoot 'UnifiedBankValidation'
$dotnetRoot=Join-Path (Split-Path $PSScriptRoot -Parent) 'dotnet-x86'
$dotnet=Join-Path $dotnetRoot 'dotnet.exe'
$sdk=Join-Path $dotnetRoot 'sdk\3.1.426\Roslyn\bincore\csc.dll'
$ref=Join-Path $dotnetRoot 'packs\Microsoft.NETCore.App.Ref\3.1.0\ref\netcoreapp3.1'
$out=Join-Path $project 'out'
$lib='C:\Games\NFS Addon\Binary\Binary_v2.8.3'
[IO.Directory]::CreateDirectory($out) | Out-Null
$arguments=@('-nostdlib+','-target:exe','-platform:x86',('-out:"'+(Join-Path $out 'UnifiedBankValidation.dll')+'"'))
$arguments+=@(Get-ChildItem -LiteralPath $ref -Filter '*.dll' | ForEach-Object { '-r:"'+$_.FullName+'"' })
$arguments+=@('Nikki.dll','CoreExtensions.dll') | ForEach-Object { '-r:"'+(Join-Path $lib $_)+'"' }
$arguments+='"'+(Join-Path $project 'Program.cs')+'"'
$rsp=Join-Path $project 'compile.rsp'
[IO.File]::WriteAllLines($rsp,$arguments)
& $dotnet $sdk ('@'+$rsp)
if($LASTEXITCODE){throw 'Validator compile failed'}
foreach($name in @('Nikki.dll','CoreExtensions.dll','LZCompressLib.dll')){Copy-Item -LiteralPath (Join-Path $lib $name) -Destination (Join-Path $out $name) -Force}
[IO.File]::WriteAllText((Join-Path $out 'UnifiedBankValidation.runtimeconfig.json'),'{"runtimeOptions":{"tfm":"netcoreapp3.1","framework":{"name":"Microsoft.NETCore.App","version":"3.1.32"}}}')
& $dotnet (Join-Path $out 'UnifiedBankValidation.dll') (Join-Path $PSScriptRoot 'artifacts\Mustang\TEXTURES.donor-bank-repair.BIN') (Join-Path $PSScriptRoot 'artifacts\Mustang\TEXTURES.unified-bank.BIN') (Join-Path $PSScriptRoot 'artifacts\Mustang\MUSTANG.unified-textures.tsv')
if($LASTEXITCODE){throw 'Nikki texture validation failed'}
