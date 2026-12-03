param(
    [Parameter(Mandatory)]
    [ValidateSet('Check','Install','Rollback')]
    [string] $Mode
)
$ErrorActionPreference = 'Stop'
$directory = 'C:\Games\NFSU Graphics Menu Test\Global'
$target = Join-Path $directory 'GlobalB.lzc'
$baseHash = 'C813D22ACC0A2597F98D9B3D9A29FE791C204BD1D5E0DC991470B001B3C30EE5'
$restoredHash = '6B1C06FBC048296C1D3FFE6345B14EC24CA878DC6FA2745AD597A4B10D09F895'

function Get-BytesHash([byte[]] $Data) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($Data)).Replace('-', '') }
    finally { $sha.Dispose() }
}

$installed = [IO.File]::ReadAllBytes($target)
$installedHash = Get-BytesHash $installed
if ($installedHash -notin $baseHash,$restoredHash) { throw 'Unexpected GlobalB.lzc revision.' }
if ($Mode -eq 'Check') {
    "Preset table installed: $($installedHash -eq $restoredHash)"
    return
}

$desiredHash = if ($Mode -eq 'Install') { $restoredHash } else { $baseHash }
if ($installedHash -eq $desiredHash) { return }
if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe first.' }

if ($Mode -eq 'Install') {
    $stock = [IO.File]::ReadAllBytes((Join-Path $directory 'GLOBALB.BUN'))
    $chunk = [byte[]]::new(0xE50)
    [Array]::Copy($stock, 0x215480, $chunk, 0, $chunk.Length)
    if ((Get-BytesHash $chunk) -ne 'DF06C0D129D06012574419FAE16E75FFA7CF055112A9F7FCC9DC09E09AE10EFA') {
        throw 'Stock preset chunk does not match the verified resource.'
    }

    # Append a padding chunk and the stock preset data at a 128-byte boundary.
    $padding = 0x2B9580 - $installed.Length
    $buffer = [IO.MemoryStream]::new()
    $writer = [IO.BinaryWriter]::new($buffer)
    try {
        $writer.Write($installed)
        $writer.Write(0)
        $writer.Write([int]($padding - 8))
        $writer.Write([byte[]]::new($padding - 8))
        $writer.Write($chunk)
        $candidate = $buffer.ToArray()
    } finally {
        $writer.Dispose()
    }
} else {
    # The exact base remains the prefix, so rollback needs no backup file.
    $candidate = [byte[]]::new(0x2B9528)
    [Array]::Copy($installed, $candidate, $candidate.Length)
}

if ((Get-BytesHash $candidate) -ne $desiredHash) { throw 'Candidate hash mismatch.' }
$stage = Join-Path $directory ('GlobalB.preset-' + [Guid]::NewGuid().ToString('N') + '.tmp')
try {
    [IO.File]::WriteAllBytes($stage, $candidate)
    if (Get-Process -Name Speed -ErrorAction SilentlyContinue) { throw 'Close Speed.exe first.' }
    if ((Get-FileHash -LiteralPath $target).Hash -ne $installedHash) { throw 'GlobalB.lzc changed during preparation.' }
    [IO.File]::Replace($stage, $target, [NullString]::Value)
    if ((Get-FileHash -LiteralPath $target).Hash -ne $desiredHash) { throw 'Installed file verification failed.' }
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force }
}
"Verified GlobalB.lzc SHA-256 $desiredHash"
