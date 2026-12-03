// Isolation candidate: remove only the appended Sentra TPK bank from Mustang.
// Preserve Mustang's first two banks byte for byte.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const root = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const dir = path.join(root, 'CarStoreAddonPrototype/artifacts/Mustang');
const input = fs.readFileSync(path.join(dir, 'TEXTURES.sentra-alias.BIN'));
const sha = b => crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const need = (ok, why) => { if (!ok) throw Error(why); };
need(sha(input) === 'F3E3ABE8C0AC7DF4FD9DB6D0E44896D100917570CD64CBFB71F213A092D91081', 'unexpected input');
const end = 0xBB380, next = 0xBB400;
need(input.readUInt32LE(0) === 0xB3300000 && input.readUInt32LE(0xB8280) === 0xB3300000,
    'Mustang first or second bank moved');
need(input.readUInt32LE(end) === 0 && input.readUInt32LE(end + 4) === next - end - 8,
    'padding before donor changed');
need(input.readUInt32LE(next) === 0xB3300000, 'donor TPK boundary moved');
const output = input.subarray(0, end);
need(output.subarray(0, end).equals(input.subarray(0, end)), 'prefix changed');
const key = Buffer.alloc(4); key.writeUInt32LE(0x71124DE8);
need(output.indexOf(key) < 0 && input.indexOf(key, next) >= 0,
    'SENTRA_DOORLINE_WIDEBOD is not isolated to donor bank');
const target = path.join(dir, 'TEXTURES.no-donor.BIN');
fs.writeFileSync(target, output);
console.log(JSON.stringify({ inputSha256: sha(input), outputSha256: sha(output),
    retainedBytes: output.length, removedBytes: input.length - output.length,
    keptBanks: 2, removedKey: '71124DE8' }));
