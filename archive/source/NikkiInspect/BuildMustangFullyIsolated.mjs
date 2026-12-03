// Keep the three source TPK banks and every DDS byte intact. Give each of the
// 27 author textures and 120 donor textures a private key, then update only
// MUSTANG geometry references to those keys. This prevents the two cars from
// sharing TextureInfo objects by key while their archives have different lives.
import fs from 'node:fs';
import crypto from 'node:crypto';

const game = 'C:/Games/NFSU Graphics Menu Test';
const out = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/CarStoreAddonPrototype/artifacts/Mustang';
const textureInput = `${game}/CARS/MUSTANG/TEXTURES.BIN`;
const geometryInput = `${game}/CARS/MUSTANG/GEOMETRY.BIN`;
const textureOutput = `${out}/TEXTURES.fully-isolated.BIN`;
const geometryOutput = `${out}/GEOMETRY.fully-isolated.BIN`;
const expectedTexture = 'B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12';
const expectedGeometry = 'DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93';

function need(ok, message) { if (!ok) throw Error(message); }
function hash(b) { return crypto.createHash('sha256').update(b).digest('hex').toUpperCase(); }
function binHash(s) {
  let h = 0xFFFFFFFF;
  for (const c of s) h = (Math.imul(h, 33) + c.charCodeAt(0)) >>> 0;
  return h;
}
function chunks(b, start, end) {
  const result = [];
  for (let pos = start; pos < end;) {
    need(pos + 8 <= end, `truncated chunk header ${pos.toString(16)}`);
    const id = b.readUInt32LE(pos), size = b.readUInt32LE(pos + 4);
    need(size <= end - pos - 8, `invalid chunk length ${pos.toString(16)}`);
    result.push({id, pos, size});
    pos += 8 + size;
  }
  return result;
}
function candidates(excluded, count) {
  let state = 0x7354A9C1;
  const names = new Map();
  while (names.size < 8000) {
    state ^= state << 13; state ^= state >>> 17; state ^= state << 5;
    state >>>= 0;
    const name = `MSTX_${state.toString(16).toUpperCase().padStart(8, '0')}`;
    const key = binHash(name);
    if (!excluded.has(key)) names.set(key, name);
  }
  const sorted = [...names].sort((a, b) => a[0] - b[0]);
  return Array.from({length: count}, (_, i) => sorted[Math.floor((i + 0.5) * sorted.length / count)]);
}
function writeName(b, pos, name) {
  const bytes = Buffer.from(name, 'ascii');
  need(bytes.length < 24, `name too long: ${name}`);
  b.fill(0, pos, pos + 24); bytes.copy(b, pos);
}

const beforeTexture = fs.readFileSync(textureInput);
const beforeGeometry = fs.readFileSync(geometryInput);
need(hash(beforeTexture) === expectedTexture, 'unexpected installed Mustang textures');
need(hash(beforeGeometry) === expectedGeometry, 'unexpected installed Mustang geometry');
const texture = Buffer.from(beforeTexture), geometry = Buffer.from(beforeGeometry);
const first = {base: 0, count: 27, keys: 0xD4, offsets: 0x1B4, names: 0x3E4, nameKeys: 0x3FC};
const donor = {base: 0xBB400, count: 120, keys: 0xA4, offsets: 0x46C, names: 0xDE0, nameKeys: 0xDF8};
const banks = [first, donor];
need(texture.readUInt32LE(0) === 0xB3300000 && texture.readUInt32LE(donor.base) === 0xB3300000,
  'unexpected TPK layout');
// TIRE.TPK was appended verbatim at 0xB8280. Its sole absolute pixel offset
// was still 0x300, so the runtime read pixels from the first bank instead.
const tireBank = 0xB8280, tireOffsetField = tireBank + 0xE8;
const standaloneTire = fs.readFileSync(`${out}/TIRE.TPK`);
need(standaloneTire.length === 0x3100 &&
  standaloneTire.equals(beforeTexture.subarray(tireBank, tireBank + standaloneTire.length)) &&
  texture.readUInt32LE(tireOffsetField) === 0x300, 'unexpected standalone tire layout');
texture.writeUInt32LE(tireBank + 0x300, tireOffsetField);
const oldKeys = new Set(), oldToNew = new Map();
for (const bank of banks) {
  let previous = 0;
  for (let i = 0; i < bank.count; i++) {
    const key = texture.readUInt32LE(bank.base + bank.keys + 8 * i);
    need(!oldKeys.has(key) && (i === 0 || key > previous), `invalid TPK key order ${key.toString(16)}`);
    need(texture.readUInt32LE(bank.base + bank.offsets + 20 * i) === key &&
      texture.readUInt32LE(bank.base + bank.nameKeys + 124 * i) === key,
      `inconsistent TPK key ${key.toString(16)}`);
    oldKeys.add(key); previous = key;
  }
}
// Keep the existing MUSTANG_TIRE entry in the second bank untouched.
oldKeys.add(0x57589AF1);
const fresh = candidates(oldKeys, first.count + donor.count);
let next = 0;
for (const bank of banks) {
  let previous = 0;
  for (let i = 0; i < bank.count; i++) {
    const old = texture.readUInt32LE(bank.base + bank.keys + 8 * i);
    const [key, name] = fresh[next++];
    need(key > previous && !oldKeys.has(key) && !oldToNew.has(old), 'new TPK key collision/order');
    texture.writeUInt32LE(key, bank.base + bank.keys + 8 * i);
    texture.writeUInt32LE(key, bank.base + bank.offsets + 20 * i);
    texture.writeUInt32LE(key, bank.base + bank.nameKeys + 124 * i);
    writeName(texture, bank.base + bank.names + 124 * i, name);
    need(binHash(name) === key, 'new TPK name hash mismatch');
    oldToNew.set(old, key); previous = key;
  }
}

need(geometry.readUInt32LE(0) === 0x80134000, 'unexpected geometry header');
const geometryTop = chunks(geometry, 8, geometry.readUInt32LE(4) + 8);
let references = 0, changed = 0;
for (const mesh of geometryTop.filter(c => c.id === 0x80134010)) {
  for (const child of chunks(geometry, mesh.pos + 8, mesh.pos + 8 + mesh.size)) {
    if (child.id !== 0x00134012) continue;
    need(child.size % 8 === 0, 'bad mesh texture reference table');
    for (let pos = child.pos + 8; pos < child.pos + 8 + child.size; pos += 8) {
      references++;
      const old = geometry.readUInt32LE(pos), replacement = oldToNew.get(old);
      if (replacement !== undefined) { geometry.writeUInt32LE(replacement, pos); changed++; }
    }
  }
}
need(changed > 0 && changed <= references, 'no geometry texture references changed');
for (const bank of banks) {
  let previous = 0;
  for (let i = 0; i < bank.count; i++) {
    const key = texture.readUInt32LE(bank.base + bank.keys + 8 * i);
    need(key > previous, 'output TPK key order invalid'); previous = key;
  }
}
need(texture.length === beforeTexture.length && geometry.length === beforeGeometry.length,
  'output file length changed');
fs.writeFileSync(textureOutput, texture);
fs.writeFileSync(geometryOutput, geometry);
console.log(JSON.stringify({textureOutput, geometryOutput, textureHash: hash(texture), geometryHash: hash(geometry),
  renamedTextures: oldToNew.size, geometryReferences: references, changedReferences: changed}));
