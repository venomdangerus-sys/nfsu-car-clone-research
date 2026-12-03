[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$toolRoot = $PSScriptRoot
$projectRoot = Split-Path -Parent $toolRoot
$bin = Join-Path $toolRoot 'bin'
$dotnet = Join-Path $projectRoot 'dotnet-x86\dotnet.exe'
$csc = Join-Path $projectRoot 'dotnet-x86\sdk\3.1.426\Roslyn\bincore\csc.dll'
$rsp = Join-Path $bin 'AuditBackend.rsp'
foreach ($p in @($dotnet, $csc, $rsp, (Join-Path $bin 'Nikki.dll'), (Join-Path $bin 'CoreExtensions.dll'))) {
    if (-not (Test-Path -LiteralPath $p)) { throw ('Missing build input: ' + $p) }
}
$text = Get-Content -LiteralPath $rsp -Raw
$text = $text.Replace('C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research', $projectRoot)
$text = $text.Replace('"C:\Games\NFS Addon\Binary\Binary_v2.8.3\Nikki.dll"', ('"' + (Join-Path $bin 'Nikki.dll') + '"'))
$text = $text.Replace('"C:\Games\NFS Addon\Binary\Binary_v2.8.3\CoreExtensions.dll"', ('"' + (Join-Path $bin 'CoreExtensions.dll') + '"'))
$tmpRsp = Join-Path $env:TEMP ('CarModWorkshop.AuditBackend.' + [Guid]::NewGuid().ToString('N') + '.rsp')
try {
    Set-Content -LiteralPath $tmpRsp -Value $text -Encoding UTF8
    & $dotnet exec $csc ('@' + $tmpRsp)
    if ($LASTEXITCODE -ne 0) { throw ('Roslyn exited with code ' + $LASTEXITCODE) }
    $lockNames = @('AuditBackend.dll','AuditBackend.runtimeconfig.json','AuditBackend.rsp','Nikki.dll','CoreExtensions.dll','LZCompressLib.dll','DevIL.dll','ILU.dll','ILWrapper.dll','System.Drawing.Common.dll')
    $lockFiles = @()
    foreach ($name in $lockNames) { $path = Join-Path $bin $name; if (-not (Test-Path -LiteralPath $path)) { throw ('Missing runtime file: ' + $path) }; $item = Get-Item -LiteralPath $path; $lockFiles += [pscustomobject]@{ path = $name; length = $item.Length; sha256 = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToUpperInvariant() } }
    $lock = [ordered]@{ schema = 'CarModWorkshop.BackendLock.v1'; targetFramework = 'netcoreapp3.1'; platform = 'x86'; generated = (Get-Date).ToString('o'); files = $lockFiles }
    $lockPath = Join-Path $bin 'backend-lock.json'
    $lock | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $lockPath -Encoding UTF8
    Write-Output ('BUILD_OK AuditBackend.dll SHA256=' + (Get-FileHash -LiteralPath (Join-Path $bin 'AuditBackend.dll') -Algorithm SHA256).Hash.ToUpperInvariant())
    Write-Output ('LOCK_OK ' + $lockPath)
}
finally {
    Remove-Item -LiteralPath $tmpRsp -Force -ErrorAction SilentlyContinue
}
