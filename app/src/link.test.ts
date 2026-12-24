import assert from 'node:assert/strict'; import { randomBytes } from 'node:crypto'; import { writeFileSync } from 'node:fs'; import { test } from 'node:test';
import { b64, hex, spake2A, text, unb64, unhex, untext } from './link.ts';
import { p256 } from '@noble/curves/nist.js';
// RFC 9382, appendix B, first P-256 example
const w = unhex('2ee57912099d31560b3a44b1184b9b4866e904c49d12ac5042c97dca461b1a5f'), x = 0x43dd0fd7215bdcb482879fca3220c6a968e66d70b1356cac18bb26c84a78d729n, y = 0xdcb60106f276b02606d8ef0a328c02e4b629f84f89786af5befb0bc75b6e66ben;
test('pairing matches the published example', () => {
  const a = spake2A('server', 'client', w, x); writeFileSync('/tmp/azclock-vector', hex(a.pa));  // the clock's unit test uses this half
  const N = p256.Point.fromHex('03d8bbd6c639c62937b04d997f38c3770719c629d7014d49a24b4f98baa1292b49'), pb = N.multiply(BigInt('0x' + hex(w))).add(p256.Point.BASE.multiply(y)).toBytes(false), k = a.finish(pb);
  assert.equal(hex(k.hash), '0e0672dc86f8e45565d338b0540abe6915bdf72e2b35b5c9e5663168e960a91b'); assert.equal(hex(k.ca), '58ad4aa88e0b60d5061eb6b5dd93e80d9c4f00d127c65b3b35b1b5281fee38f0'); assert.equal(hex(k.cb), 'd3e2e547f1ae04f2dbdbf0fc4b79f8ecff2dff314b5d32fe9fcef2fb26dc459b');
});
test('text and base64 survive the round trip', () => {
  for (let i = 0; i < 200; i++) { const b = new Uint8Array(randomBytes(i)); assert.equal(b64(b), Buffer.from(b).toString('base64')); assert.deepEqual(unb64(b64(b)), b); }
  for (const s of ['', 'abc', 'أذان المدينة المنورة', 'é€😀']) { assert.deepEqual(text(s), new Uint8Array(Buffer.from(s))); assert.equal(untext(text(s)), s); }
  assert.throws(() => unhex('xyz')); assert.throws(() => unb64('*'));
});
