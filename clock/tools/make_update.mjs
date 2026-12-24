#!/usr/bin/env node
// Signs new clock software. Needs only Node.
//
//   First time only:  node make_update.mjs newkey KEYFILE         makes a private key and components/core/update_key.h
//   Every update:     node make_update.mjs sign KEYFILE azan_clock.bin OUTDIR free|plus|fix:1.2.0 "What's new"
//
// "sign" writes azan-clock-update.bin and update.json. Attach both to a new release in the updates repo.
// free = for every clock. plus = for subscribers. fix:1.2.0 = a fix that is free for clocks already on 1.2.0 or newer.
//
// Keep KEYFILE private and backed up. Clocks accept only updates signed with it. If it is lost, clocks already
// sold can't be updated. Anyone who has it can make software that your clocks accept.
import { createHash, createPrivateKey, createPublicKey, generateKeyPairSync, sign as ecdsa } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'; import { join } from 'node:path'; import { fileURLToPath } from 'node:url';
const HEADER = process.env.UPDATE_HEADER || fileURLToPath(new URL('../components/core/update_key.h', import.meta.url)), stop = m => { console.error(m); process.exit(1); };
export const point = key => createPublicKey(key).export({ type: 'spki', format: 'der' }).subarray(-65);
export function pack(key, image, version) {
  const v = version.split('.').map(Number); if (v.length !== 3 || v.some(x => !(x >= 0 && x < 256))) throw Error('Versions look like 1.2.3');
  const head = Buffer.alloc(48); head.write('AZANUPD1'); head.writeUInt32LE(image.length, 8); head.writeUInt32LE(v[0] * 65536 + v[1] * 256 + v[2], 12); createHash('sha256').update(image).digest().copy(head, 16);
  return Buffer.concat([head, ecdsa('sha256', head, { key, dsaEncoding: 'ieee-p1363' }), image]);
}
function newkey(file) {
  if (existsSync(file)) stop(file + ' already exists. Move it away first if you really want a new key.');
  const { privateKey } = generateKeyPairSync('ec', { namedCurve: 'P-256' }); writeFileSync(file, privateKey.export({ type: 'pkcs8', format: 'pem' }), { mode: 0o600, flag: 'wx' });
  const p = [...point(privateKey)].map(b => '0x' + b.toString(16).padStart(2, '0')), rows = []; for (let i = 0; i < 65; i += 13) rows.push('    ' + p.slice(i, i + 13).join(', '));
  writeFileSync(HEADER, `// The public half of the key that signs updates. Made by tools/make_update.mjs\n#pragma once\n#include <stdint.h>\nstatic const uint8_t UPDATE_KEY[65] = {\n${rows.join(',\n')}\n};\n`);
}
function sign(file, image, out, tier, notes) {
  const from = /^fix:(\d+\.\d+\.\d+)$/.exec(tier)?.[1]; if (!from && !['free', 'plus'].includes(tier)) stop('Say free, plus, or fix: and a version, like fix:1.2.0');
  const key = createPrivateKey(readFileSync(file)), known = Buffer.from([...readFileSync(HEADER, 'utf8').matchAll(/0x([0-9a-f]{2})/g)].map(m => parseInt(m[1], 16))); if (!known.equals(point(key))) stop("This key doesn't match components/core/update_key.h, so clocks would refuse the update.");
  const b = readFileSync(image), str = (a, z) => b.subarray(a, z).toString('latin1').replace(/\0.*$/s, ''); if (b[0] !== 0xe9 || str(80, 112) !== 'azan_clock') stop(image + " isn't the clock's software.");
  const version = str(48, 80), u = pack(key, b, version); mkdirSync(out, { recursive: true }); writeFileSync(join(out, 'azan-clock-update.bin'), u); writeFileSync(join(out, 'update.json'), JSON.stringify({ version, tier: from ? 'plus' : tier, ...(from ? { from } : {}), notes, size: u.length }, null, 1)); console.log(`Version ${version}, ${tier}, signed, ${u.length} bytes`);
}
if (process.argv[1] === fileURLToPath(import.meta.url)) { const [what, ...a] = process.argv.slice(2); if (what === 'newkey' && a.length === 1) newkey(a[0]); else if (what === 'sign' && a.length === 5) sign(...a); else stop(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('\n').slice(1, 13).map(l => l.slice(3)).join('\n')); }
