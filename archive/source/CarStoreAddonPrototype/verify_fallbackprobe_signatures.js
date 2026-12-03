const fs = require('fs');

const sourcePath = __dirname + '\\CarStoreAddonPrototype.fallbackprobe.cpp';
const exePath = 'C:\\Games\\NFSU Graphics Menu Test\\Speed.exe';
const source = fs.readFileSync(sourcePath, 'utf8');
const exe = fs.readFileSync(exePath);

const checks = [];
const parseBytes = (s) => [...s.matchAll(/0x([0-9a-f]{1,2})/gi)].map(m => parseInt(m[1], 16));

for (const m of source.matchAll(/bytes_patch\((0x[0-9a-f]+),\s*\{([^}]*)\},\s*\{([^}]*)\}\)/gi)) {
  checks.push({ address: parseInt(m[1], 16), expected: parseBytes(m[2]), kind: 'bytes_patch' });
}
for (const m of source.matchAll(/imm32_patch\((0x[0-9a-f]+),\s*\{([^}]*)\},\s*\d+,\s*[^)]+\)/gi)) {
  checks.push({ address: parseInt(m[1], 16), expected: parseBytes(m[2]), kind: 'imm32_patch' });
}
for (const m of source.matchAll(/rel_jmp_patch\(kVehicleProbeSite,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0056A367, expected: parseBytes(m[1]), kind: 'vehicle_probe_site' });
}
for (const m of source.matchAll(/rel_call_patch\(kStyleFormatCall,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0057DD50, expected: parseBytes(m[1]), kind: 'style_format_probe_site' });
}
for (const m of source.matchAll(/rel_call_patch\(kStyleLookupCall,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0057DDAB, expected: parseBytes(m[1]), kind: 'style_lookup_probe_site' });
}for (const m of source.matchAll(/rel_jmp_patch\(kStyleResolverEntry,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0057D860, expected: parseBytes(m[1]), kind: 'style_resolver_entry_probe_site' });
}
for (const m of source.matchAll(/rel_jmp_patch\(kStyleGateSite,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0057DC9D, expected: parseBytes(m[1]), kind: 'style_gate_probe_site' });
}
for (const m of source.matchAll(/rel_jmp_patch\(kStyleSelectSite,\s*\{([^}]*)\}/gi)) {
  checks.push({ address: 0x0057DE4E, expected: parseBytes(m[1]), kind: 'style_select_probe_site' });
}
checks.push({ address: 0x0041CFA9, expected: [0xE8, 0xB2, 0xF4, 0x08, 0x00], kind: 'init_call' });

const lines = checks.map(c => {
  // Speed.exe PE .text section: VA 0x401000, raw file offset 0x1000.
  const offset = c.address - 0x401000 + 0x1000;
  const actual = [...exe.subarray(offset, offset + c.expected.length)];
  const ok = actual.length === c.expected.length && c.expected.every((b, i) => b === actual[i]);
  return { address: `0x${c.address.toString(16).toUpperCase()}`, kind: c.kind,
    expected: c.expected.map(b => b.toString(16).padStart(2, '0')).join(' '),
    actual: actual.map(b => b.toString(16).padStart(2, '0')).join(' '), ok };
});

console.log(JSON.stringify({ executable: exePath, checkCount: lines.length,
  passed: lines.filter(x => x.ok).length, failed: lines.filter(x => !x.ok) }, null, 2));
process.exitCode = lines.some(x => !x.ok) ? 1 : 0;
