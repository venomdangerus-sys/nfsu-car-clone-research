param(
    [ValidateSet('Check', 'Install', 'Revert')]
    [string] $Mode = 'Check'
)

$ErrorActionPreference = 'Stop'
$config = 'C:\Games\NFSU Graphics Menu Test\scripts\NFSUnderground.WidescreenFix.ini'
$originalHash = 'D0B776EDA84DB54E1A46FD54E4143A486D8A15B7D8A9065D78AF40A10F4769EF'
$oldLine = 'WindowedMode = 0                         ; Enables windowed mode.'
$newLine = 'WindowedMode = 4                         ; Enables windowed mode.'

if ((Get-Process -Name Speed -ErrorAction SilentlyContinue)) {
    throw 'Close Speed.exe before changing the display mode.'
}
if (!(Test-Path -LiteralPath $config -PathType Leaf)) {
    throw "Missing config: $config"
}
$bytes = [System.IO.File]::ReadAllBytes($config)
$text = [System.Text.Encoding]::ASCII.GetString($bytes)
if ($text.Contains($oldLine) -eq $text.Contains($newLine)) {
    throw 'Unexpected or duplicate WindowedMode setting.'
}
$hash = (Get-FileHash -LiteralPath $config -Algorithm SHA256).Hash
if ($text.Contains($oldLine)) {
    if ($hash -ne $originalHash) { throw "Original config hash mismatch: $hash" }
    $state = 'original'
    $candidate = $text.Replace($oldLine, $newLine)
} else {
    $state = 'windowed'
    $candidate = $text.Replace($newLine, $oldLine)
    $candidateHash = [System.Security.Cryptography.SHA256]::Create()
    try {
        $candidateBytes = [System.Text.Encoding]::ASCII.GetBytes($candidate)
        $revertHash = [BitConverter]::ToString($candidateHash.ComputeHash($candidateBytes)).Replace('-', '')
    } finally { $candidateHash.Dispose() }
    if ($revertHash -ne $originalHash) { throw 'Modified config cannot be reversed to the exact original bytes.' }
}

if ($Mode -eq 'Check') {
    Write-Output "CHECK_OK state=$state hash=$hash"
    exit 0
}
if ($Mode -eq 'Install' -and $state -eq 'original') {
    [System.IO.File]::WriteAllBytes($config, [System.Text.Encoding]::ASCII.GetBytes($candidate))
} elseif ($Mode -eq 'Revert' -and $state -eq 'windowed') {
    [System.IO.File]::WriteAllBytes($config, [System.Text.Encoding]::ASCII.GetBytes($candidate))
}
$after = (Get-FileHash -LiteralPath $config -Algorithm SHA256).Hash
Write-Output "$($Mode.ToUpperInvariant())_OK state=$state resultHash=$after"
