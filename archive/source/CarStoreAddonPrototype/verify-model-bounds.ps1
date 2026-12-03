param(
    [string]$Exe = 'C:\Games\NFSU Graphics Menu Test\Speed.exe'
)

$ErrorActionPreference = 'Stop'
$sites = @(
    @{ Va = 0x0057C8F3; Back = 2; Name = 'LoaderCarInfo'; Bytes = '83-FE-23' },
    @{ Va = 0x0057CED4; Back = 2; Name = 'model helper'; Bytes = '83-F9-23' },
    @{ Va = 0x0057CF8D; Back = 2; Name = 'GetCarTypeInfo'; Bytes = '83-F8-23' },
    @{ Va = 0x0057CFA3; Back = 3; Name = 'GetCarTypeInfo scan'; Bytes = '83-7A-08-23' },
    @{ Va = 0x0057CFF0; Back = 3; Name = 'GetCarTypeInfo scan'; Bytes = '83-7A-08-23' },
    @{ Va = 0x0057D4BE; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D52A; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D59A; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D60A; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D67A; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D6EA; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-FE-23' },
    @{ Va = 0x0057D747; Back = 2; Name = 'RideInfo::SetStockParts'; Bytes = '83-F9-23' },
    @{ Va = 0x0057EDAD; Back = 2; Name = 'RideInfo::UpdatePartsEnabled'; Bytes = '83-FD-23' },
    @{ Va = 0x0057EE17; Back = 2; Name = 'RideInfo::UpdatePartsEnabled'; Bytes = '83-FD-23' },
    @{ Va = 0x0057EE85; Back = 2; Name = 'RideInfo::UpdatePartsEnabled'; Bytes = '83-FD-23' },
    @{ Va = 0x0057EEF4; Back = 2; Name = 'RideInfo::UpdatePartsEnabled'; Bytes = '83-FD-23' }
)

$bytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Exe))
$u16 = { param([int]$Offset) [BitConverter]::ToUInt16($bytes, $Offset) }
$u32 = { param([int]$Offset) [BitConverter]::ToUInt32($bytes, $Offset) }
$pe = [int](& $u32 0x3C)
if ([Text.Encoding]::ASCII.GetString($bytes, $pe, 4) -ne "PE`0`0") { throw 'Not a PE executable' }
$sectionCount = & $u16 ($pe + 6)
$optionalSize = & $u16 ($pe + 20)
$optional = $pe + 24
$imageBase = & $u32 ($optional + 28)
$sectionTable = $optional + $optionalSize
$sections = @()
for ($i = 0; $i -lt $sectionCount; $i++) {
    $s = $sectionTable + 40 * $i
    $sections += [pscustomobject]@{
        Name = [Text.Encoding]::ASCII.GetString($bytes, $s, 8).Trim([char]0)
        VirtualSize = & $u32 ($s + 8)
        VirtualAddress = & $u32 ($s + 12)
        RawSize = & $u32 ($s + 16)
        RawPointer = & $u32 ($s + 20)
    }
}

"ImageBase=0x{0:X8}; file={1}" -f $imageBase, $Exe
$bad = 0
foreach ($site in $sites) {
    # The site is the immediate byte; use the per-opcode instruction start offset.
    $instructionVa = [uint32]$site.Va - [uint32]$site.Back
    $rva = $instructionVa - [uint32]$imageBase
    $section = $sections | Where-Object {
        $rva -ge $_.VirtualAddress -and $rva -lt ($_.VirtualAddress + [Math]::Max($_.VirtualSize, $_.RawSize))
    } | Select-Object -First 1
    if (-not $section) { throw ('VA 0x{0:X8} is not in a PE section' -f $site.Va) }
    $offset = [int]($section.RawPointer + $rva - $section.VirtualAddress)
    $expected = [byte[]](($site.Bytes -split '-') | ForEach-Object { [Convert]::ToByte($_, 16) })
    $actual = $bytes[$offset..($offset + $expected.Length - 1)]
    $ok = $true
    for ($j = 0; $j -lt $expected.Length; $j++) {
        if ($actual[$j] -ne $expected[$j]) { $ok = $false; break }
    }
    if (-not $ok) { $bad++ }
    '{0} CMP@0x{1:X8} immediate@0x{2:X8} file+0x{3:X} [{4}] expected={5} actual={6}' -f $(if ($ok) {'OK  '} else {'BAD '}), $instructionVa, $site.Va, $offset, $site.Name, $site.Bytes, (($actual | ForEach-Object { $_.ToString('X2') }) -join '-')
}
if ($bad) { throw "$bad model-bound signatures did not match; do not patch this executable." }
"All $($sites.Count) candidate model bounds match. A patch would change only each CMP immediate 0x23 (35) to 0x2D (45). This script is read-only."
