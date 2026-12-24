// A pretend clock, so people (and app reviewers) can try the app without one
import data from './demo-data.json';
import type { Library, Method, Settings, State } from './types';
const R = Math.PI / 180, sin = (d: number) => Math.sin(d * R), cos = (d: number) => Math.cos(d * R), acos = (x: number) => Math.acos(Math.max(-1, Math.min(1, x))) / R;
function sunTimes(s: Settings, midnight: number, m: Method) {
  const d = midnight / 86400 + 0.5 - 10957.5, g = 357.529 + 0.98560028 * d, q = 280.459 + 0.98564736 * d, L = q + 1.915 * sin(g) + 0.02 * sin(2 * g), e = 23.439;
  const decl = Math.asin(sin(e) * sin(L)) / R; const ra = Math.atan2(cos(e) * sin(L), cos(L)) / R / 15; const eq = ((q / 15 - ra) % 24 + 36) % 24 - 12;
  let noon = Math.floor((midnight + 43200) / 86400) * 86400 + (12 - eq) * 3600 - s.lon * 240; while (noon < midnight) noon += 86400; while (noon > midnight + 86400) noon -= 86400;  // the noon inside this local day
  const at = (alt: number) => acos((sin(alt) - sin(s.lat) * sin(decl)) / (cos(s.lat) * cos(decl))) * 240, asr = Math.atan(1 / ((s.hanafi ? 2 : 1) + Math.tan(Math.abs(s.lat - decl) * R))) / R;
  const fa = m.id === 'custom' ? s.fajrAngle : m.fajr, ia = m.id === 'custom' ? s.ishaAngle : m.isha, im = m.id === 'custom' ? s.ishaMin : m.ishaMin, mag = noon + at(-0.833);
  return [noon - at(-fa), noon - at(-0.833), noon + 60, noon + at(asr), mag, im ? mag + im * 60 : noon + at(-ia)].map((t, i) => Math.round(t / 60) * 60 + s.adj[i] * 60);
}
const digits = (locale: string, o: Intl.DateTimeFormatOptions, t: number) => (new Intl.DateTimeFormat(locale, o).format(t * 1000).match(/\d+/g) ?? []).map(Number);
function parts(t: number, zone: string) { const [m, d, y, H, M, S] = digits('en-US', { timeZone: zone, year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric', second: 'numeric', hourCycle: 'h23' }, t); return { y, m, d, s: (H % 24) * 3600 + M * 60 + S }; }

export function demoClock() {
  const cfg = JSON.parse(JSON.stringify(data.settings)) as Settings, methods = data.methods as Method[];
  Object.assign(cfg, { located: true, city: 'San Jose', country: 'US', lat: 37.339, lon: -121.895, tz: 'PST8PDT,M3.2.0,M11.1.0', tzname: 'America/Los_Angeles', method: 'isna' }); Object.assign(cfg.alarms[0], { on: true, hh: 6, mm: 45, days: 62, label: 'School run' });
  const lib: Library['library'] = [1, 0].map(i => { const c = data.catalog[i]; return { file: 'demo' + i + '.mp3', title: c.title, fajr: c.fajr, sd: false, secs: c.secs, size: c.size }; });
  let play: { title: string; at: number } | null = null, lamp = 0, version = '1.1.0', done = 0, job: { title: string; at: number; fajr: boolean; size: number; secs: number } | null = null, msg = '';
  let phones = [{ id: 'a', name: 'iPhone', me: true }, { id: 'b', name: "Aisha's iPad", me: false }];
  const settle = () => { if (job && Date.now() - job.at > 4000) { lib.push({ file: 'demo' + Date.now() + '.mp3', title: job.title, fajr: job.fajr, sd: false, secs: job.secs, size: job.size }); job = null; done++; } if (play && Date.now() - play.at > 9000) play = null; };
  const method = () => methods.find(m => m.id === cfg.method)!;
  function state(): State {
    settle(); const now = Date.now() / 1000, p = parts(now, cfg.tzname), mid = now - p.s, t = sunTimes(cfg, mid, method()), after = sunTimes(cfg, mid + 86400, method()); let i = t.findIndex(x => x > now);
    let h: State['hijri']; try { const [m, d, y] = digits('en-US-u-ca-islamic-umalqura', { timeZone: cfg.tzname, year: 'numeric', month: 'numeric', day: 'numeric' }, now + (now > t[4] ? 86400 : 0) + cfg.hijriAdj * 86400); h = { y, m, d, name: ['Muharram', 'Safar', 'Rabi al-Awwal', 'Rabi al-Thani', 'Jumada al-Ula', 'Jumada al-Thani', 'Rajab', "Sha'ban", 'Ramadan', 'Shawwal', "Dhu al-Qi'dah", 'Dhu al-Hijjah'][m - 1] }; if (!(h.y < 1600) || !h.name) h = undefined; } catch {}
    const y = 21.4225, x = 39.8262 - cfg.lon, qibla = (Math.atan2(sin(x), cos(cfg.lat) * Math.tan(y * R) - sin(cfg.lat) * cos(x)) / R + 360) % 360, used = lib.reduce((a, b) => a + b.size, 0);
    return { version, now, timeOk: true, date: `${p.y}-${String(p.m).padStart(2, '0')}-${String(p.d).padStart(2, '0')}`, hijri: h, times: t, next: i < 0 ? { i: 0, t: after[0] } : { i, t: t[i] }, qibla: Math.round(qibla * 10) / 10,
      playing: { state: play ? 'test' : 'idle', which: 0, title: play?.title ?? '', pos: play ? (Date.now() - play.at) / 9000 : 0, snoozeUntil: 0 }, job: { busy: !!job, ok: true, pct: job ? Math.min(99, Math.round((Date.now() - job.at) / 40)) : 0, done, title: job?.title ?? '', msg: job ? 'Downloading' : '' },
      storage: { sd: false, free: 10200000 - used, total: 10200000 }, lamp, update: { busy: false, ok: true, pct: 0, msg }, wifi: { mode: 'sta', ssid: 'Home', ip: '192.168.1.42', rssi: -52, host: 'azan-clock.local' } };
  }
  const used = () => cfg.prayers.map((p, i) => (lib.find(a => a.file === p.azan) ?? lib.find(a => a.fajr === (i === 0)) ?? lib.find(a => !a.fajr))?.title ?? 'Chime');
  return {
    install(v: string) { version = v; msg = `Updated to version ${v}.`; },
    async api(path: string, body?: any): Promise<any> {
      await new Promise(r => setTimeout(r, 60)); const [p, q] = path.split('?');
      if (body === undefined) {
        if (p === 'state') return state(); if (p === 'settings') return JSON.parse(JSON.stringify(cfg)); if (p === 'methods') return methods; if (p === 'phones') return phones;
        if (p === 'library') { settle(); return { library: [...lib], used: used(), catalog: data.catalog.map(c => ({ ...c, have: lib.some(a => a.title === c.title) })) }; }
        if (p === 'wifi/scan') return [{ ssid: 'Home', rssi: -50, lock: true }, { ssid: 'Guest', rssi: -66, lock: false }];
        if (p === 'month') { const a = new URLSearchParams(q), y = +a.get('y')!, m = +a.get('m')!, n = new Date(Date.UTC(y, m, 0)).getUTCDate(), off = (() => { const z = Date.UTC(y, m - 1, 15, 12) / 1000, w = parts(z, cfg.tzname); return w.s - 43200 + (w.d - 15) * 86400; })(); return Array.from({ length: n }, (_, i) => ({ d: i + 1, h: '', t: sunTimes(cfg, Date.UTC(y, m - 1, i + 1) / 1000 - off, method()) })); }
      } else {
        if (p === 'settings') { for (const k in body) (cfg as any)[k] = body[k]; return { ok: true }; }
        if (p === 'play') { play = { title: lib.find(a => a.file === body.file)?.title ?? 'Chime', at: Date.now() }; return { ok: true }; }
        if (p === 'stop') { play = null; return { ok: true }; } if (p === 'lamp') { lamp = (lamp + 1) % 3; return { ok: true }; }
        if (p === 'library/download') { const c = data.catalog.find(c => c.url === body.url); job = { title: body.title, at: Date.now(), fajr: body.fajr, size: c?.size ?? 900000, secs: c?.secs ?? 180 }; return { ok: true }; }
        if (p === 'library/delete') { const i = lib.findIndex(a => a.file === body.file); if (i >= 0) lib.splice(i, 1); return { ok: true }; }
        if (p === 'phones/remove') { phones = phones.filter(x => x.id !== body.id); return { ok: true }; } if (p === 'wifi' || p === 'time') return { ok: true };
      }
      throw Error("The demo clock can't do that.");
    },
  };
}
