param(
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string] $Message,
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string[]] $Paths
)

$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath($PSScriptRoot)
$adminGit = Join-Path (Split-Path -Parent $repo) '_nfs_research_git_admin'
if (-not (Test-Path -LiteralPath $adminGit -PathType Container)) { throw "Project Git service not found: $adminGit" }

foreach ($relative in $Paths) {
    if ([IO.Path]::IsPathRooted($relative)) { throw "Use repository-relative paths: $relative" }
    $full = [IO.Path]::GetFullPath((Join-Path $repo $relative))
    if (-not $full.StartsWith($repo + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Path escapes the project: $relative"
    }
}

$index = Join-Path $env:TEMP ('nfs-project-index-' + [Guid]::NewGuid().ToString('N'))
$previousIndex = $env:GIT_INDEX_FILE
$env:GIT_INDEX_FILE = $index
function Invoke-ProjectGit([string[]] $GitArguments) {
    $result = & git -c 'user.name=Codex' -c 'user.email=codex@local' "--git-dir=$adminGit" "--work-tree=$repo" @GitArguments
    if ($LASTEXITCODE -ne 0) { throw "Git command failed ($LASTEXITCODE): git $($GitArguments -join ' ')" }
    return $result
}
try {
    Invoke-ProjectGit @('read-tree', 'HEAD') | Out-Null
    Invoke-ProjectGit (@('add', '--') + $Paths) | Out-Null
    $staged = @(Invoke-ProjectGit @('diff', '--cached', '--name-only'))
    if ($staged.Count -eq 0) { throw 'No changes were staged for the requested paths.' }
    Invoke-ProjectGit @('diff', '--cached', '--check') | Out-Null
    Invoke-ProjectGit (@('commit', '-m', $Message))
} finally {
    if ($previousIndex) { $env:GIT_INDEX_FILE = $previousIndex } else { Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue }
    Remove-Item -LiteralPath $index -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath ($index + '.lock') -Force -ErrorAction SilentlyContinue
}
