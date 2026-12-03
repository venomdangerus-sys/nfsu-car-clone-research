// Give the unused Mustang copy of SENTRA_DOORLINE_WIDEBOD a private key.
// The stock Sentra archive and every pixel byte remain unchanged.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const root = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const game = 'C:/Games/NFSU Graphics Menu Test';
const output = path.join(root, 'CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.sentra-alias.BIN');
const source = path.join(game, 'CARS/MUSTANG/TEXTURES.BIN');
const geometry = path.join(game, 'CARS/MUSTANG/GEOMETRY.BIN');
const sentra = path.join(game, 'CARS/SENTRA/TEXTURES.BIN');
const sha = b => crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const requireCheck = (ok, message) => { if (!ok) throw Error(message); };
const oldKey = 0x0D2BCF3D;
const newName = 'MST_DOOR_J6R6WC';
const newKey = 0x0871AD27;
const index = 3;
const texture = fs.readFileSync(source);
const model = fs.readFileSync(geometry);
const stock = fs.readFileSync(sentra);
requireCheck(sha(texture) === '864EA5D60755F63710263517E7D0DFE75CDA6605A1779ECB8E45CFDC33F3639F', 'Mustang texture input changed');
requireCheck(sha(model) === '0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC', 'Mustang geometry input changed');
requireCheck(sha(stock) === 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090', 'stock Sentra changed');
requireCheck(texture.length === 1580288 && texture.readUInt32LE(0) === 0xB3300000, 'TPK layout changed');
let hash = 0xFFFFFFFF;
for (const c of newName) hash = (Math.imul(hash, 33) + c.charCodeAt(0)) >>> 0;
requireCheck(hash === newKey, 'alias hash mismatch');
const keyOffsets = [0xD4 + 8 * index, 0x1B4 + 20 * index, 0x3FC + 124 * index];
const nameOffset = 0x3E4 + 124 * index;
for (const offset of keyOffsets) requireCheck(texture.readUInt32LE(offset) === oldKey, 'old key mismatch at ' + offset.toString(16));
requireCheck(texture.subarray(nameOffset, nameOffset + 24).toString('ascii').split('\0')[0] === 'SENTRA_DOORLINE_WIDEBOD', 'old name mismatch');
requireCheck(texture.readUInt32LE(0xD4 + 8 * (index - 1)) < newKey && newKey < texture.readUInt32LE(0xD4 + 8 * (index + 1)), 'alias breaks sorted key table');
function chunks(b, start, end) {
  const found = [];
  for (let p = start; p < end;) {
    requireCheck(p + 8 <= end, 'truncated chunk');
    const size = b.readUInt32LE(p + 4);
    requireCheck(size <= end - p - 8, 'invalid chunk');
    found.push({ id: b.readUInt32LE(p), p, size });
    p += size + 8;
  }
  return found;
}
requireCheck(model.readUInt32LE(0) === 0x80134000, 'geometry layout changed');
let meshRefs = 0;
for (const mesh of chunks(model, 8, model.readUInt32LE(4) + 8).filter(x => x.id === 0x80134010)) {
  for (const ref of chunks(model, mesh.p + 8, mesh.p + 8 + mesh.size).filter(x => x.id === 0x00134012)) {
    for (let p = ref.p + 8; p < ref.p + 8 + ref.size; p += 8) if (model.readUInt32LE(p) === oldKey) meshRefs++;
  }
}
requireCheck(meshRefs === 0, 'Mustang meshes use this texture; alias needs geometry update');
requireCheck(stock.indexOf(Buffer.from('SENTRA_DOORLINE_WIDEBOD')) >= 0, 'stock texture name missing');
const candidate = Buffer.from(texture);
for (const offset of keyOffsets) candidate.writeUInt32LE(newKey, offset);
candidate.fill(0, nameOffset, nameOffset + 24);
Buffer.from(newName, 'ascii').copy(candidate, nameOffset);
const allowed = new Set(keyOffsets.flatMap(offset => [offset, offset + 1, offset + 2, offset + 3]));
for (let p = nameOffset; p < nameOffset + 24; p++) allowed.add(p);
for (let p = 0; p < candidate.length; p++) if (candidate[p] !== texture[p]) requireCheck(allowed.has(p), 'pixel or unrelated metadata changed at ' + p.toString(16));
fs.mkdirSync(path.dirname(output), { recursive: true });
fs.writeFileSync(output, candidate);
console.log(JSON.stringify({ output, sha256: sha(candidate), oldKey: oldKey.toString(16), newKey: newKey.toString(16), newName, changedOffsets: keyOffsets.map(x => x.toString(16)), meshRefs }));
