import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const project = path.dirname(fileURLToPath(import.meta.url));
const repo = path.resolve(project, '..');
const game = 'C:/Games/NFSU Graphics Menu Test';
const assets = path.join(project, 'artifacts', 'Mustang');
const source = path.join(assets, 'GlobalB.ride-handling.lzc');
const candidate = path.join(assets, 'GlobalB.handling-equal.lzc');
const manifestPath = path.join(assets, 'MUSTANG.handling-equal.json');
const stage = path.join(assets, 'GlobalB.handling-equal.stage.lzc');
const checkerSource = path.join(project, 'MustangPhysicsFormulaCheck.cpp');
const checker = path.join(project, 'artifacts', 'MustangPhysicsFormulaCheck.exe');
const compiler = path.join(repo, 'CarStoreReadOnlyProbe', 'toolchain', 'winlibs', 'mingw32', 'bin', 'i686-w64-mingw32-g++.exe');

const hashes = {
  game: '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F',
  input: 'B76D009F9C721EC6ED5CF80018B2C3C45947AA76B4E04D8AB6BF11F2C61CDE21',
  output: '4791AC9D3001CAA6BB8E74E9013D6FD1575F7AA349F0D9903712AAF16BA7B53B',
};
const record = { index: 40, start: 0x1F6DE0, stride: 0xC90, key: 0x07560F1E };
const fields = [
  { name: 'BASE_TIRES.DynamicGripScale', offset: 0x1EC, before: 2.1599998474121094 },
  { name: 'STREET_TIRES.DynamicGripScale', offset: 0x6CC, before: 2.2200000286102295 },
  { name: 'PRO_TIRES.DynamicGripScale', offset: 0x70C, before: 2.2799999713897705 },
  { name: 'TOP_TIRES.DynamicGripScale', offset: 0x74C, before: 2.3400001525878906 },
  { name: 'BASE_TIRES.SteeringResponse', offset: 0x1F0, before: 1.559999942779541 },
  { name: 'STREET_TIRES.SteeringResponse', offset: 0x6D0, before: 1.5840001106262207 },
  { name: 'PRO_TIRES.SteeringResponse', offset: 0x710, before: 1.6080000400543213 },
  { name: 'TOP_TIRES.SteeringResponse', offset: 0x750, before: 1.6319999694824219 },
];
const sha = (data) => crypto.createHash('sha256').update(data).digest('hex').toUpperCase();
function run(file, args, label) {
  const result = spawnSync(file, args, { encoding: 'utf8', windowsHide: true, timeout: 30000, maxBuffer: 8 * 1024 * 1024 });
  if (result.error) throw new Error(label + ': ' + result.error.message);
  if (result.status !== 0) throw new Error(label + ' failed (' + result.status + '):\n' + (result.stdout || '') + (result.stderr || ''));
  return result.stdout;
}
function ensureChecker() {
  assert(fs.existsSync(compiler), 'Missing repository MinGW x86 compiler: ' + compiler);
  assert(fs.existsSync(checkerSource), 'Missing formula checker source.');
  run(compiler, [
    '-std=c++17', '-O2', '-Wall', '-Wextra', '-static',
    '-Wl,--no-insert-timestamp,--image-base,0x10000000',
    '-o', checker, checkerSource,
  ], 'Compile Mustang formula checker');
}
function ratingsFrom(text, label) {
  const match = text.match(/RATINGS acceleration=([0-9.eE+-]+) speed=([0-9.eE+-]+) handling=([0-9.eE+-]+)/);
  const norms = text.match(/NORMALIZERS((?:\s+[0-9.eE+-]+){10})/);
  assert(match, label + ': game formula output missing.');
  assert(norms, label + ': game normalizers missing.');
  return {
    acceleration: Number(match[1]),
    speed: Number(match[2]),
    handling: Number(match[3]),
    normalizers: norms[1].trim().split(/\s+/).map(Number),
    output: text,
  };
}
function runGameFormula(dataPath, label) {
  let last = '';
  for (let attempt = 1; attempt <= 32; attempt++) {
    const result = spawnSync(checker, [path.join(game, 'Speed.exe'), dataPath], {
      encoding: 'utf8', windowsHide: true, timeout: 30000, maxBuffer: 8 * 1024 * 1024,
    });
    if (result.error) throw new Error(label + ': ' + result.error.message);
    const text = (result.stdout || '') + (result.stderr || '');
    if (result.status === 0) return ratingsFrom(text, label);
    last = text;
    if (!text.includes('BASE_BUSY') && !text.includes('EARLY_MAP_FAIL 487')) {
      throw new Error(label + ' checker failed (' + result.status + '):\n' + text);
    }
  }
  throw new Error(label + ': Speed.exe image base 0x00400000 stayed unavailable after 32 attempts.\n' + last);
}
function writeCandidate(input, factor) {
  const output = Buffer.from(input);
  for (const field of fields) {
    const before = input.readFloatLE(record.start + field.offset);
    assert.equal(before, field.before, field.name + ' baseline changed');
    const after = Math.fround(before * factor);
    assert(Number.isFinite(after) && after > before, field.name + ' result is invalid');
    output.writeFloatLE(after, record.start + field.offset);
    field.after = after;
  }
  const allowed = new Set();
  for (const field of fields) for (let b = 0; b < 4; b++) allowed.add(record.start + field.offset + b);
  let changedBytes = 0;
  for (let i = 0; i < input.length; i++) {
    if (input[i] !== output[i]) {
      assert(allowed.has(i), 'Unexpected GlobalB write at 0x' + i.toString(16));
      changedBytes++;
    }
  }
  assert.equal(changedBytes, 28);
  for (let i = 0; i < input.length; i++) {
    if (i < record.start || i >= record.start + record.stride) {
      assert.equal(input[i], output[i], 'Non-Mustang record changed at 0x' + i.toString(16));
    }
  }
  const grips = fields.slice(0, 4).map((f) => output.readFloatLE(record.start + f.offset));
  const responses = fields.slice(4).map((f) => output.readFloatLE(record.start + f.offset));
  for (let i = 1; i < 4; i++) {
    assert(grips[i] > grips[i - 1], 'Tire grip upgrade order changed.');
    assert(responses[i] > responses[i - 1], 'Steering response upgrade order changed.');
  }
  return { output, changedBytes };
}

assert.equal(sha(fs.readFileSync(path.join(game, 'Speed.exe'))), hashes.game, 'Unexpected Speed.exe build.');
const input = fs.readFileSync(source);
assert.equal(sha(input), hashes.input, 'Unexpected GlobalB baseline.');
assert.equal(input.toString('ascii', record.start, record.start + 8), 'MUSTANG\0');
assert.equal(input.readUInt32LE(record.start + 0xD0), record.key);
assert(input.length >= record.start + record.stride, 'GlobalB is truncated.');
ensureChecker();

const before = runGameFormula(source, 'Baseline');
assert(Math.abs(before.acceleration - 0.257291973) < 1e-8, 'Mustang acceleration rating changed.');
assert(Math.abs(before.handling - 0.0561684817) < 1e-8, 'Mustang handling rating changed.');
assert(Math.abs(before.normalizers[2] - 1.45000005) < 1e-7);
assert(Math.abs(before.normalizers[3] - 2.4749999) < 1e-7);

const dynamicWeight = 0.255;
const dynamicRange = before.normalizers[3] - before.normalizers[2];
const baseDynamicSum = fields[0].before + fields[4].before;
const factor = 1 + (before.acceleration - before.handling) * 4 * dynamicRange / (baseDynamicSum * dynamicWeight);
assert(Math.abs(factor - 1.8692876240393996) < 1e-10, 'FE calibration changed.');
const { output, changedBytes } = writeCandidate(input, factor);
assert.equal(sha(output), hashes.output, 'Generated candidate hash changed.');
try {
  fs.writeFileSync(stage, output);
  const after = runGameFormula(stage, 'Candidate');
  assert(Math.abs(after.acceleration - after.handling) < 1e-8, 'FE handling did not reach acceleration.');
  assert(Math.abs(after.acceleration - before.acceleration) < 1e-8, 'Acceleration rating changed.');
  const manifest = {
    schema: 1,
    change: 'Native Mustang tire parameters in GlobalB; no rating ASI',
    gameExeSha256: hashes.game,
    inputGlobalBSha256: hashes.input,
    candidateGlobalBSha256: hashes.output,
    car: { index: record.index, key: '07560F1E', recordOffset: '0x001F6DE0', recordStride: '0xC90' },
    formula: {
      functions: ['0x0057F2B0', '0x005802C0', '0x00580400'],
      normalizerLow: before.normalizers[2],
      normalizerHigh: before.normalizers[3],
      dynamicHandlingWeight: dynamicWeight,
      appliedScale: factor,
    },
    ratings: {
      before: { acceleration: before.acceleration, handling: before.handling },
      after: { acceleration: after.acceleration, handling: after.handling },
    },
    changedBytes,
    fields: fields.map((field) => ({
      name: field.name,
      recordOffset: '0x' + field.offset.toString(16).toUpperCase(),
      before: field.before,
      after: field.after,
    })),
    otherGlobalBBytesChanged: false,
    gameCodeExecutedInIsolatedProcess: true,
    runtimeRaceVerified: false,
  };
  fs.writeFileSync(stage, output);
  fs.renameSync(stage, candidate);
  fs.writeFileSync(manifestPath, JSON.stringify(manifest, null, 2) + '\n');
  console.log('MUSTANG_HANDLING_EQUAL_OK');
  console.log('factor=' + factor + ' changedBytes=' + changedBytes);
  console.log('before acceleration=' + before.acceleration + ' handling=' + before.handling);
  console.log('after acceleration=' + after.acceleration + ' handling=' + after.handling);
  console.log('candidateSha256=' + sha(output));
} finally {
  if (fs.existsSync(stage)) fs.unlinkSync(stage);
}
