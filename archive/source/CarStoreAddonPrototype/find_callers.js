const fs = require('fs');
const path = 'C:\\Games\\NFSU Graphics Menu Test\\Speed.exe';
const b = fs.readFileSync(path);
const rawStart = 0x1000;
const vaStart = 0x401000;
const textLen = Math.min(0x2f7000, b.length - rawStart);
const target = process.argv[2] ? Number.parseInt(process.argv[2], 16) : 0x0056a130;
const hits = [];
for (let i = 0; i < textLen - 5; i++) {
  if (b[rawStart + i] !== 0xe8) continue;
  const rel = b.readInt32LE(rawStart + i + 1);
  const callSite = vaStart + i;
  if (callSite + 5 + rel === target) hits.push(callSite);
}
console.log(`direct CALL references to ${target.toString(16)}: ${hits.length}`);
for (const address of hits) console.log(`0x${address.toString(16).toUpperCase()}`);
