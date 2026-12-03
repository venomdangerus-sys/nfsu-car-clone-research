$ErrorActionPreference = 'Stop'
$project = $PSScriptRoot
$repo = Split-Path -Parent $project
$allowedPaths = @(
    'CarStoreAddonPrototype/ACURA_RENDER_NULL_GUARD_2026-12-02.md',
    'CarStoreAddonPrototype/AcuraRenderNullGuard.cpp',
    'CarStoreAddonPrototype/Install-AcuraRenderNullGuard.ps1',
    'CarStoreAddonPrototype/build-acura-render-null-guard.cmd',
    'CarStoreAddonPrototype/artifacts/AcuraRenderNullGuard.asi',
    'CarStoreAddonPrototype/Finish-AcuraRenderNullGuard.ps1'
)
$artifact = Join-Path $project 'artifacts/AcuraRenderNullGuard.asi'
if ((Get-FileHash -LiteralPath $artifact -Algorithm SHA256).Hash -ne '8E76A7EA8032B23061F9226402BBB4FE37D82369DE69C62EA09DE46485C6FCB6') { throw 'Candidate artifact hash mismatch.' }
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe before installation.' }
$gitArgs = @('-c', ('safe.directory=' + $repo), '-C', $repo)
function Get-GuardStagedPaths {
    $stagedPaths = @(& git @gitArgs diff --cached --name-only --no-renames)
    if ($LASTEXITCODE -ne 0) { throw 'Could not verify staged paths.' }
    $unexpected = @($stagedPaths | Where-Object { $_ -cnotin $allowedPaths })
    if ($unexpected.Count -gt 0) {
        throw ('Git index contains files outside the Acura guard change: ' + ($unexpected -join ', '))
    }
    return $stagedPaths
}

# A previous attempt may already have staged some guard files.
$null = Get-GuardStagedPaths
& git @gitArgs add -- $allowedPaths
if ($LASTEXITCODE -ne 0) { throw 'git add failed.' }
$staged = @(Get-GuardStagedPaths)
if ($staged.Count -gt 0) {
    & git @gitArgs -c user.name=Codex -c user.email=codex@localhost commit -m 'Fix Acura null guard patch site and document model assembly status'
    if ($LASTEXITCODE -ne 0) { throw 'git commit failed.' }
    & git @gitArgs rev-parse --short HEAD
} else {
    'Git files already committed.'
}
& powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File (Join-Path $project 'Install-AcuraRenderNullGuard.ps1') -Mode Install
if ($LASTEXITCODE -ne 0) { throw 'Commit is saved; ASI installation did not complete.' }
