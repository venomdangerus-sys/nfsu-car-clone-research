param(
    [string] $Game = 'C:\Games\NFSU Graphics Menu Test',
    [string] $PackageWork = ''
)
$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($PackageWork)) {
    $PackageWork = Join-Path $PSScriptRoot '..\..\2026-11-26\new-chat\work'
}
$root = Split-Path -Parent $PSScriptRoot
$dotnetRoot = Join-Path $root 'dotnet-x86'
$dotnet = Join-Path $dotnetRoot 'dotnet.exe'
$lib = Join-Path $PSScriptRoot 'car_audit_out'
$compiler = Join-Path $dotnetRoot 'sdk\3.1.426\Roslyn\bincore\csc.dll'
$outputDir = Join-Path $root 'CarStoreAddonPrototype\artifacts\Mustang'
$runDir = Join-Path ([IO.Path]::GetTempPath()) ('nfsu-mustang-pack-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runDir | Out-Null
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null
$refs = @(Get-ChildItem -LiteralPath (Join-Path $dotnetRoot 'packs\Microsoft.NETCore.App.Ref\3.1.0\ref\netcoreapp3.1') -Filter '*.dll' |
    ForEach-Object { '/r:' + $_.FullName })
foreach ($name in 'Nikki.dll','CoreExtensions.dll') {
    $file = Join-Path $lib $name
    Copy-Item -LiteralPath $file -Destination $runDir
    $refs += '/r:' + $file
}
$program = Join-Path $runDir 'BuildMustangGeometry.dll'
Copy-Item -LiteralPath (Join-Path $lib 'CarAudit.runtimeconfig.json') -Destination (Join-Path $runDir 'BuildMustangGeometry.runtimeconfig.json')
& $dotnet $compiler -nologo -platform:x86 -target:exe "-out:$program" @refs (Join-Path $PSScriptRoot 'BuildMustangGeometry.cs')
if ($LASTEXITCODE) { throw 'Failed to build the geometry packer.' }
$geometry = Join-Path $outputDir 'GEOMETRY.BIN'
& $dotnet $program (Join-Path $Game 'Global\GlobalB.lzc') (Join-Path $PackageWork 'mustang\GEOMETRY.BIN') (Join-Path $Game 'CARS\SENTRA\GEOMETRY.BIN') $geometry
if ($LASTEXITCODE) { throw 'Failed to build and verify Mustang geometry.' }
$textures = Join-Path $PackageWork 'verify_final_package\FILE\CARS\MUSTANG\TEXTURES.BIN'
if ((Get-FileHash -LiteralPath $textures).Hash -ne 'E45EAAC04C2CABE8CF51D3D7E6008999D2D45932A878F59A67557F2EE215A33E') {
    throw 'Mustang texture pack does not match the verified archive.'
}
Copy-Item -LiteralPath $textures -Destination (Join-Path $outputDir 'TEXTURES.BIN')
Get-FileHash -LiteralPath $geometry,(Join-Path $outputDir 'TEXTURES.BIN') | Format-List Hash,Path
