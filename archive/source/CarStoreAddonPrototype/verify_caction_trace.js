const fs = require('fs');
const exePath = 'C:\\Games\\NFSU Graphics Menu Test\\Speed.exe';
const exe = fs.readFileSync(exePath);
const imageBase = exe.readUInt32LE(exe.readUInt32LE(0x3c) + 24 + 28);
const pe = exe.readUInt32LE(0x3c);
const sectionCount = exe.readUInt16LE(pe + 6);
const opt = pe + 24;
const sectionTable = opt + exe.readUInt16LE(pe + 20);
function vaToRaw(va) {
  const rva = va - imageBase;
  for (let i = 0; i < sectionCount; i++) {
    const s = sectionTable + i * 40;
    const vs = exe.readUInt32LE(s + 8), va0 = exe.readUInt32LE(s + 12);
    const rs = exe.readUInt32LE(s + 16), rp = exe.readUInt32LE(s + 20);
    if (rva >= va0 && rva < va0 + Math.max(vs, rs)) return rp + rva - va0;
  }
  return null;
}
const sites = [
  [0x004bd1f2, [0xe8,0x39,0x51,0xff,0xff]],
  [0x004bd1fe, [0xe8,0x2d,0x43,0xff,0xff]],
  [0x004bd203, [0x8b,0x0d,0x3c,0xad,0x73,0x00]],
  [0x004bd2c6, [0xe8,0xa5,0x96,0x00,0x00]],
];
const rows = sites.map(([va, expected]) => {
  const off = vaToRaw(va);
  const got = off === null ? [] : [...exe.subarray(off, off + expected.length)];
  const ok = got.length === expected.length && expected.every((b, i) => got[i] === b);
  return { va: `0x${va.toString(16).toUpperCase()}`, expected: expected.map(x=>x.toString(16).padStart(2,'0')).join(' '),
    actual: got.map(x=>x.toString(16).padStart(2,'0')).join(' '), ok };
});
console.log(JSON.stringify({ executable: exePath, imageBase: `0x${imageBase.toString(16)}`,
  checkCount: rows.length, passed: rows.filter(x=>x.ok).length, sites: rows }, null, 2));
if (rows.some(x => !x.ok)) process.exitCode = 1;
