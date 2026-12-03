// Split the Mustang copy of SENTRA_BADGING from the stock Sentra texture key.
// Preserve every TPK pixel byte and change only nine Mustang mesh references.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const root = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const game = 'C:/Games/NFSU Graphics Menu Test';
const assets = path.join(root, 'CarStoreAddonPrototype/artifacts/Mustang');
const oldTexture = path.join(assets, 'TEXTURES.sentra-alias.BIN');
const oldGeometry = path.join(assets, 'GEOMETRY.mesh-isolated.BIN');
const newTexture = path.join(assets, 'TEXTURES.badging-alias.BIN');
const newGeometry = path.join(assets, 'GEOMETRY.badging-alias.BIN');
const oldKey = 0xA43D9817;
const alias = 'MST_BADGE_1EPPIKK';
const newKey = 0xA773E4B9;
const index = 18;
const sha = b => crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const need = (ok, why) => { if (!ok) throw Error(why); };
const tex = fs.readFileSync(oldTexture), geo = fs.readFileSync(oldGeometry);
need(sha(tex) === 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081', 'texture input changed');
need(sha(geo) === '0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC', 'geometry input changed');
need(sha(fs.readFileSync(path.join(game, 'Speed.exe'))) === '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F', 'Speed.exe changed');
need(sha(fs.readFileSync(path.join(game, 'CARS/SENTRA/TEXTURES.BIN'))) === 'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090', 'stock Sentra changed');
let hash = 0xFFFFFFFF;
for (const c of alias) hash = (Math.imul(hash, 33) + c.charCodeAt(0)) >>> 0;
need(hash === newKey, 'alias hash mismatch');
const keyOffsets = [0xD4 + 8 * index, 0x1B4 + 20 * index, 0x3FC + 124 * index];
const nameOffset = 0x3E4 + 124 * index;
need(tex.length === 1580288 && tex.readUInt32LE(0) === 0xB3300000, 'TPK layout changed');
for (const p of keyOffsets) need(tex.readUInt32LE(p) === oldKey, 'old texture key mismatch');
need(tex.subarray(nameOffset, nameOffset + 24).toString('ascii').split('\0')[0] === 'SENTRA_BADGING', 'old texture name mismatch');
need(tex.readUInt32LE(0xD4 + 8 * (index - 1)) < newKey &&
     newKey < tex.readUInt32LE(0xD4 + 8 * (index + 1)), 'new key breaks TPK sort order');
function chunks(b, start, end) {
  const found = [];
  for (let p = start; p < end;) {
    need(p + 8 <= end, 'truncated chunk');
    const size = b.readUInt32LE(p + 4);
    need(size <= end - p - 8, 'invalid chunk at ' + p.toString(16));
    found.push({ id: b.readUInt32LE(p), p, size });
    p += 8 + size;
  }
  return found;
}
need(geo.readUInt32LE(0) === 0x80134000, 'geometry layout changed');
const texture = Buffer.from(tex), geometry = Buffer.from(geo);
for (const p of keyOffsets) texture.writeUInt32LE(newKey, p);
texture.fill(0, nameOffset, nameOffset + 24);
Buffer.from(alias, 'ascii').copy(texture, nameOffset);
const allowedTex = new Set(keyOffsets.flatMap(p => [p, p + 1, p + 2, p + 3]));
for (let p = nameOffset; p < nameOffset + 24; p++) allowedTex.add(p);
for (let p = 0; p < tex.length; p++) if (texture[p] !== tex[p]) need(allowedTex.has(p), 'unrelated TPK byte changed');
const refOffsets = [];
for (const mesh of chunks(geo, 8, geo.readUInt32LE(4) + 8).filter(x => x.id === 0x80134010)) {
  for (const ref of chunks(geo, mesh.p + 8, mesh.p + 8 + mesh.size).filter(x => x.id === 0x00134012)) {
    need(ref.size % 8 === 0, 'texture ref layout');
    for (let p = ref.p + 8; p < ref.p + 8 + ref.size; p += 8) {
      if (geo.readUInt32LE(p) === oldKey) {
        geometry.writeUInt32LE(newKey, p);
        refOffsets.push(p);
      }
    }
  }
}
need(refOffsets.length === 9, 'Mustang ref count changed');
const allowedGeo = new Set(refOffsets.flatMap(p => [p, p + 1, p + 2, p + 3]));
for (let p = 0; p < geo.length; p++) if (geometry[p] !== geo[p]) need(allowedGeo.has(p), 'unrelated GEOMETRY byte changed');
fs.writeFileSync(newTexture, texture);
fs.writeFileSync(newGeometry, geometry);
console.log(JSON.stringify({ textureHash: sha(texture), geometryHash: sha(geometry), alias,
  oldKey: oldKey.toString(16).toUpperCase(), newKey: newKey.toString(16).toUpperCase(),
  keyOffsets: keyOffsets.map(x => x.toString(16)), nameOffset: nameOffset.toString(16),
  refOffsets: refOffsets.map(x => x.toString(16)) }));
