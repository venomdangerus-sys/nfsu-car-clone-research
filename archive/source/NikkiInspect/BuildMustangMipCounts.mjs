// Correct eight self-contradictory mip counts in Mustang's first TPK bank.
// Preserve every compressed pixel byte, texture key, and mesh reference.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const root = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const game = 'C:/Games/NFSU Graphics Menu Test';
const dir = path.join(root, 'CarStoreAddonPrototype/artifacts/Mustang');
const input = fs.readFileSync(path.join(dir, 'TEXTURES.sentra-alias.BIN'));
const sha = b => crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const need = (ok, why) => { if (!ok) throw Error(why); };
need(sha(input) === 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081', 'unexpected Mustang input');
need(sha(fs.readFileSync(path.join(game, 'Speed.exe'))) === '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F', 'unexpected executable');
need(input.length === 1580288 && input.readUInt32LE(0) === 0xB3300000 && input.readUInt32LE(0x40) === 0xB3310000,
    'unexpected TPK layout');

const entries = [
  [14, 0x64C3C374, 256, 256, 8, 43704, 9],   // GT500_RIM_0B14N6D
  [16, 0x967CC303, 256, 128, 8, 21864, 9],   // GT500_TIRE_01G66V8
  [17, 0x9CF2BA76, 256, 256, 8, 43704, 9],   // SENTRA_KIT00_HEADLIGHT_
  [18, 0xA43D9817, 256, 256, 16, 87408, 9],  // SENTRA_BADGING
  [19, 0xAFA5B777, 512, 512, 8, 174776, 10], // SENTRA_INTERIOR
  [24, 0xEA84D210, 256, 256, 8, 43704, 9],   // SENTRA_BADGING_EU
  [25, 0xEFF5147C, 128, 64, 16, 10960, 8],   // SENTRA_SHADOWFE
  [26, 0xEFF514E1, 128, 64, 16, 10960, 8],   // SENTRA_SHADOWIG
];

function mipSize(width, height, blockBytes, levels) {
  let size = 0;
  for (let i = 0; i < levels; i++) {
    size += Math.ceil(width / 4) * Math.ceil(height / 4) * blockBytes;
    width = Math.max(1, width >>> 1);
    height = Math.max(1, height >>> 1);
  }
  return size;
}

const output = Buffer.from(input), patches = [];
for (const [index, key, width, height, blockBytes, dataLength, levels] of entries) {
  const record = 0x3E4 + index * 0x7C;
  const keyOffset = record + 0x18;
  const dataLengthOffset = keyOffset + 0x14;
  const mipOffset = keyOffset + 0x2A;
  need(input.readUInt32LE(keyOffset) === key, `unexpected key at index ${index}`);
  need(input.readUInt32LE(dataLengthOffset) === dataLength, `unexpected data size at index ${index}`);
  need(input.readUInt16LE(mipOffset) === 1, `mip count already changed at index ${index}`);
  need(mipSize(width, height, blockBytes, levels) === dataLength, `data does not match ${levels} mips at index ${index}`);
  need(mipSize(width, height, blockBytes, levels - 1) < dataLength, `nonminimal mip count at index ${index}`);
  output.writeUInt16LE(levels, mipOffset);
  patches.push({ index, key: key.toString(16).toUpperCase(), mipOffset: '0x' + mipOffset.toString(16).toUpperCase(), levels });
}
const allowed = new Set(patches.flatMap(x => {
  const p = Number(x.mipOffset);
  return [p, p + 1];
}));
let changed = 0;
for (let i = 0; i < input.length; i++) {
  if (input[i] !== output[i]) { need(allowed.has(i), `unrelated byte changed at ${i.toString(16)}`); changed++; }
}
need(changed === 8, `expected exactly 8 changed bytes, got ${changed}`);
const target = path.join(dir, 'TEXTURES.mip-count.BIN');
fs.writeFileSync(target, output);
console.log(JSON.stringify({ inputSha256: sha(input), outputSha256: sha(output), changedBytes: changed, patches }));
