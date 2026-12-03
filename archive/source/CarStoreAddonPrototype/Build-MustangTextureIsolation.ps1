param(
    [ValidateSet('Check', 'Build')]
    [string] $Mode = 'Check'
)
$ErrorActionPreference = 'Stop'

$game = 'C:\Games\NFSU Graphics Menu Test'
$repo = Split-Path -Parent $PSScriptRoot
$dotnetRoot = Join-Path $repo 'dotnet-x86'
$dotnet = Join-Path $dotnetRoot 'dotnet.exe'
$compiler = Join-Path $dotnetRoot 'sdk\3.1.426\Roslyn\bincore\csc.dll'
$refDir = Join-Path $dotnetRoot 'packs\Microsoft.NETCore.App.Ref\3.1.0\ref\netcoreapp3.1'
$libDir = Join-Path $repo 'NikkiInspect\car_audit_out'
$source = Join-Path $repo 'NikkiInspect\IsolateMustangTextureBanks.cs'
$assets = Join-Path $PSScriptRoot 'artifacts\Mustang'
$runDir = Join-Path ([IO.Path]::GetTempPath()) ('mustang-isolation-' + [Guid]::NewGuid().ToString('N'))

$oldTex = Join-Path $game 'CARS\MUSTANG\TEXTURES.BIN'
$oldGeo = Join-Path $game 'CARS\MUSTANG\GEOMETRY.BIN'
$sentraTex = Join-Path $game 'CARS\SENTRA\TEXTURES.BIN'
$expectedTex = '52DE8062B41D0C583E8F1B71CD22B9B9F0F517BB7C20C063486D1A70958013A1'
$expectedGeo = '890DE460A69767AED50C0468C3CDC80BBFCAD0C9DBD1AD84C15038209EB9F7CF'

try {
    New-Item -ItemType Directory -Path $runDir | Out-Null
    foreach ($name in 'Nikki.dll', 'CoreExtensions.dll') {
        Copy-Item -LiteralPath (Join-Path $libDir $name) -Destination $runDir
    }
    Copy-Item -LiteralPath (Join-Path $repo 'NikkiInspect\logo_build_out\LZCompressLib.dll') -Destination $runDir
    Copy-Item -LiteralPath (Join-Path $libDir 'CarAudit.runtimeconfig.json') -Destination (Join-Path $runDir 'IsolateMustangTextureBanks.runtimeconfig.json')

    $refs = @(Get-ChildItem -LiteralPath $refDir -Filter '*.dll' | ForEach-Object { '/r:' + $_.FullName })
    $refs += '/r:' + (Join-Path $libDir 'Nikki.dll')
    $refs += '/r:' + (Join-Path $libDir 'CoreExtensions.dll')
    $program = Join-Path $runDir 'IsolateMustangTextureBanks.dll'
    & $dotnet $compiler -nologo -platform:x86 -target:exe ('-out:' + $program) @refs $source
    if ($LASTEXITCODE -ne 0) { throw 'Mustang texture generator failed to compile.' }

    $candidateTex = Join-Path $runDir 'TEXTURES.isolated.BIN'
    $candidateGeo = Join-Path $runDir 'GEOMETRY.isolated.BIN'
    & $dotnet $program $oldTex $oldGeo $sentraTex $candidateTex $candidateGeo
    if ($LASTEXITCODE -ne 0) { throw 'Mustang texture generator failed.' }
    if ((Get-FileHash -LiteralPath $candidateTex -Algorithm SHA256).Hash -ne $expectedTex) {
        throw 'Generated texture hash differs from the verified candidate.'
    }
    if ((Get-FileHash -LiteralPath $candidateGeo -Algorithm SHA256).Hash -ne $expectedGeo) {
        throw 'Generated geometry hash differs from the verified candidate.'
    }

    foreach ($pair in @(
        @{ Candidate = $candidateTex; Artifact = (Join-Path $assets 'TEXTURES.isolated.BIN'); Hash = $expectedTex },
        @{ Candidate = $candidateGeo; Artifact = (Join-Path $assets 'GEOMETRY.isolated.BIN'); Hash = $expectedGeo }
    )) {
        if ($Mode -eq 'Build') {
            Copy-Item -LiteralPath $pair.Candidate -Destination $pair.Artifact -Force
        } elseif ((Get-FileHash -LiteralPath $pair.Artifact -Algorithm SHA256).Hash -ne $pair.Hash) {
            throw "Artifact differs from rebuilt candidate: $($pair.Artifact)"
        }
    }
    if ($Mode -eq 'Build') { 'BUILD_OK' } else { 'CHECK_OK' }
} finally {
    $fullTemp = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    $fullRun = [IO.Path]::GetFullPath($runDir)
    if ($fullRun.StartsWith($fullTemp, [StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $fullRun)) {
        Remove-Item -LiteralPath $fullRun -Recurse -Force
    }
}
