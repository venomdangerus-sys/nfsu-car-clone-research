const fs = require('fs');
const sourcePath = __dirname + '\\CarStoreAddonPrototype.customize-trace.cpp';
const exePath = 'C:\\Games\\NFSU Graphics Menu Test\\Speed.exe';
const source = fs.readFileSync(sourcePath, 'utf8');
const exe = fs.readFileSync(exePath);
const checks = [];
const parseBytes = s => [...s.matchAll(/0x([0-9a-f]{1,2})/gi)].map(m => parseInt(m[1], 16));
const constants = new Map([...source.matchAll(/constexpr uintptr_t (\w+) = (0x[0-9a-f]+)/gi)]
  .map(m => [m[1], parseInt(m[2], 16)]));

for (const m of source.matchAll(/bytes_patch\((0x[0-9a-f]+),\s*\{([^}]*)\},\s*\{([^}]*)\}\)/gi))
  checks.push({ address: parseInt(m[1], 16), expected: parseBytes(m[2]), kind: 'bytes_patch' });
for (const m of source.matchAll(/imm32_patch\((0x[0-9a-f]+),\s*\{([^}]*)\},\s*\d+,\s*[^)]+\)/gi))
  checks.push({ address: parseInt(m[1], 16), expected: parseBytes(m[2]), kind: 'imm32_patch' });
for (const m of source.matchAll(/rel_(?:jmp|call)_patch\((\w+),\s*\{([^}]*)\}/gi)) {
  const address = constants.get(m[1]);
  if (address !== undefined) checks.push({ address, expected: parseBytes(m[2]), kind: 'rel_site' });
}

const pe = exe.readUInt32LE(0x3C);
const sectionCount = exe.readUInt16LE(pe + 6);
const optional = pe + 24;
const imageBase = exe.readUInt32LE(optional + 28);
const sectionTable = optional + exe.readUInt16LE(pe + 20);
function vaToRaw(va) {
  const rva = va - imageBase;
  for (let i = 0; i < sectionCount; i++) {
    const s = sectionTable + i * 40;
    const virtualSize = exe.readUInt32LE(s + 8);
    const virtualAddress = exe.readUInt32LE(s + 12);
    const rawSize = exe.readUInt32LE(s + 16);
    const rawPointer = exe.readUInt32LE(s + 20);
    if (rva >= virtualAddress && rva < virtualAddress + Math.max(virtualSize, rawSize))
      return rawPointer + rva - virtualAddress;
  }
  return null;
}
const lines = checks.map(c => {
  const offset = vaToRaw(c.address);
  const actual = offset === null ? [] : [...exe.subarray(offset, offset + c.expected.length)];
  const ok = actual.length === c.expected.length && c.expected.every((b, i) => b === actual[i]);
  return { address: `0x${c.address.toString(16).toUpperCase()}`, kind: c.kind,
    expected: c.expected.map(b => b.toString(16).padStart(2, '0')).join(' '),
    actual: actual.map(b => b.toString(16).padStart(2, '0')).join(' '), ok };
});
console.log(JSON.stringify({ executable: exePath, source: sourcePath,
  checkCount: lines.length, passed: lines.filter(x => x.ok).length,
  failed: lines.filter(x => !x.ok) }, null, 2));
process.exitCode = lines.some(x => !x.ok) ? 1 : 0;

