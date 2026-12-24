// The phone's side of the private link. The clock's side is components/core/secure.c.
// Used by the app and, bundled, by the clock's own web page.
import { gcm } from '@noble/ciphers/aes.js';
import { p256 } from '@noble/curves/nist.js';
import { hkdf } from '@noble/hashes/hkdf.js';
import { hmac } from '@noble/hashes/hmac.js';
import { sha256 } from '@noble/hashes/sha2.js';

export type Random = (n: number) => Uint8Array;
export type Send = (path: string, body?: string, ms?: number) => Promise<{ status: number; json: any }>;
export class Unpaired extends Error {}
export class Refused extends Error {}

const P = p256.Point, M = P.fromHex('02886e2f97ace46e55ba9dd7242579f2993b64e16ef3dcab95afd497333d8fa12f'), N = P.fromHex('03d8bbd6c639c62937b04d997f38c3770719c629d7014d49a24b4f98baa1292b49');
export const text = (s: string) => { const o: number[] = []; for (const ch of s) { const c = ch.codePointAt(0)!; if (c < 0x80) o.push(c); else if (c < 0x800) o.push(0xc0 | (c >> 6), 0x80 | (c & 63)); else if (c < 0x10000) o.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63)); else o.push(0xf0 | (c >> 18), 0x80 | ((c >> 12) & 63), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63)); } return Uint8Array.from(o); };
export function untext(b: Uint8Array) { let s = ''; for (let i = 0; i < b.length; ) { const c = b[i++]; if (c < 0x80) s += String.fromCharCode(c); else { const n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1; let v = c & (0x3f >> n); for (let k = 0; k < n; k++) v = (v << 6) | (b[i++] & 63); s += String.fromCodePoint(v); } } return s; }
export const hex = (b: Uint8Array) => Array.from(b, x => x.toString(16).padStart(2, '0')).join('');
export const unhex = (s: string) => { if (typeof s !== 'string' || !/^([0-9a-f]{2})*$/.test(s)) throw new Refused("The clock's answer didn't make sense."); return Uint8Array.from(s.match(/../g) ?? [], x => parseInt(x, 16)); };
const big = (b: Uint8Array) => BigInt('0x' + (hex(b) || '0')), B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
export function b64(b: Uint8Array) { let s = ''; for (let i = 0; i < b.length; i += 3) { const v = (b[i] << 16) | ((b[i + 1] ?? 0) << 8) | (b[i + 2] ?? 0); s += B64[v >> 18] + B64[(v >> 12) & 63] + (i + 1 < b.length ? B64[(v >> 6) & 63] : '=') + (i + 2 < b.length ? B64[v & 63] : '='); } return s; }
export function unb64(s: string) { const t = s.replace(/=+$/, ''), o = new Uint8Array((t.length * 3) >> 2); let v = 0, n = 0, k = 0; for (const ch of t) { const x = B64.indexOf(ch); if (x < 0) throw new Refused("The clock's answer didn't make sense."); v = ((v << 6) | x) & 0xffffff; n += 6; if (n >= 8) { n -= 8; o[k++] = (v >> n) & 255; } } return o; }
const join = (...a: Uint8Array[]) => { const o = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let k = 0; for (const x of a) { o.set(x, k); k += x.length; } return o; };
const same = (a: Uint8Array, b: Uint8Array) => { let d = a.length ^ b.length; for (let i = 0; i < a.length; i++) d |= a[i] ^ (b[i] ?? 0); return !d; };

// SPAKE2 (RFC 9382), side A
export function spake2A(idA: string, idB: string, w: Uint8Array, x: bigint) {
  const wn = big(w), S = M.multiply(wn).add(P.BASE.multiply(x)), pa = S.toBytes(false);
  return { pa, finish(pb: Uint8Array) {
    const T = P.fromBytes(pb); T.assertValidity(); const K = T.subtract(N.multiply(wn)); if (K.is0()) throw new Refused('Pairing failed.'); const k = K.multiply(x).toBytes(false);
    const part = (d: Uint8Array) => { const n = new Uint8Array(8); n[0] = d.length; return join(n, d); }, tt = join(part(text(idA)), part(text(idB)), part(pa), part(pb), part(k), part(w)), h = sha256(tt), kc = hkdf(sha256, h.slice(16), undefined, text('ConfirmationKeys'), 32);
    return { ke: h.slice(0, 16), ca: hmac(sha256, kc.slice(0, 16), tt), cb: hmac(sha256, kc.slice(16), tt), hash: h };
  } };
}
function codeNumber(clock: string, code: string) { const w = sha256(text(`azan-pair ${clock} ${code}`)); w[0] &= 0x7f; w[31] |= 1; return w; }
const say = (r: { status: number; json: any }) => { if (r.status !== 200) throw new Refused(r.json?.error || "The clock didn't accept that."); return r.json; };
export async function pair(send: Send, random: Random, clock: string, code: string): Promise<{ id: string; key: string }> {
  const digits = code.replace(/\D/g, ''); if (digits.length !== 6) throw new Refused('The code has 6 digits.');
  const x = (big(random(48)) % (P.Fn.ORDER - 1n)) + 1n, me = spake2A('phone', clock, codeNumber(clock, digits), x), one = say(await send('pair', JSON.stringify({ a: hex(me.pa) })));
  let k; try { k = me.finish(unhex(one.b)); } catch { throw new Refused("That code isn't right. Check the clock's screen."); }
  if (!same(k.cb, unhex(one.c))) throw new Refused("That code isn't right. Check the clock's screen.");  // the clock proves itself first
  const two = say(await send('pair', JSON.stringify({ c: hex(k.ca) }))); return { id: two.id, key: hex(hmac(sha256, k.ke, text('azan-clock link v1'))) };
}

// Sealed requests. One Link is one paired clock.
export class Link {
  private session: { sid: Uint8Array; key: Uint8Array; n: number } | null = null; private opening: Promise<void> | null = null;
  private send: Send; private id: string; private key: string;
  constructor(send: Send, id: string, key: string) { this.send = send; this.id = id; this.key = key; }
  private open() { return (this.opening ??= (async () => { try { const r = await this.send('open', JSON.stringify({ id: this.id })); if (r.status === 401) throw new Unpaired('This phone was removed from the clock.'); const sid = unhex(say(r).sid); this.session = { sid, key: hmac(sha256, unhex(this.key), join(text('session'), sid)), n: 0 }; } finally { this.opening = null; } })()); }
  async call(path: string, body?: unknown, ms?: number): Promise<any> {
    for (let again = 0; ; again++) {
      if (!this.session) await this.open(); const s = this.session!, num = new Uint8Array(8); let n = ++s.n; for (let i = 7; i >= 0; i--) { num[i] = n % 256; n = Math.floor(n / 256); }
      const iv = (dir: number) => join(Uint8Array.of(dir, 0, 0, 0), num), aad = text('AZ1'), r = await this.send('s', b64(join(s.sid, num, gcm(s.key, iv(1), aad).encrypt(text(JSON.stringify(body === undefined ? { p: path } : { p: path, b: body }))))), ms);
      if (r.status === 409 && again < 2) { if (this.session === s) this.session = null; continue; }  // the clock restarted, or closed the session. It has not acted on this request.
      if (r.status !== 200 || typeof r.json !== 'string') throw new Refused(r.json?.error || "The clock didn't accept that.");
      let a: { s: number; b: any }; try { a = JSON.parse(untext(gcm(s.key, iv(2), aad).decrypt(unb64(r.json)))); } catch { throw new Refused("The clock's answer couldn't be checked, so it was ignored."); }
      if (a.s !== 200) throw new Refused(a.b?.error || 'Something went wrong.'); return a.b;
    }
  }
  forget() { this.session = null; }
}
