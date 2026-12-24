// Compares our times with the npm "adhan" library, and Hijri dates with Node's own calendar.
import * as adhan from 'adhan'; import { execFileSync } from 'child_process';
const { Coordinates, CalculationMethod: CM, PrayerTimes, Madhab, HighLatitudeRule: HL, Qibla } = adhan;
const ours = { isna: 'NorthAmerica', mwl: 'MuslimWorldLeague', makkah: 'UmmAlQura', egypt: 'Egyptian', karachi: 'Karachi', moon: 'MoonsightingCommittee', dubai: 'Dubai', kuwait: 'Kuwait', qatar: 'Qatar', turkey: 'Turkey', singapore: 'Singapore', tehran: 'Tehran' };
const hl = [HL.MiddleOfTheNight, HL.SeventhOfTheNight, HL.TwilightAngle]; const f = new Intl.DateTimeFormat('en-u-ca-islamic-umalqura-nu-latn', { timeZone: 'UTC', year: 'numeric', month: 'numeric', day: 'numeric' });
let s = 12345; const rnd = () => (s = (s * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff; const ids = Object.keys(ours), Q = [];
const cities = [[37.3382, -121.8863], [21.4225, 39.8262], [51.5074, -0.1278], [40.7128, -74.006], [-33.8688, 151.2093], [59.3293, 18.0686], [3.139, 101.6869], [30.0444, 31.2357], [-37.8136, 144.9631], [64.1466, -21.9426]];
for (let i = 0; i < 40000; i++) { const c = i % 3 ? [rnd() * 120 - 58, rnd() * 360 - 180] : cities[i % 10]; const d = new Date(Date.UTC(2024, 0, 1) + Math.floor(rnd() * 365.25 * 20) * 864e5); Q.push([ids[i % 12], i % 2, i % 5 ? Math.floor(rnd() * 3) : 0, ...c, d.getUTCFullYear(), d.getUTCMonth() + 1, d.getUTCDate()]); }
const out = execFileSync(new URL('../prayer_cli', import.meta.url).pathname, { input: Q.map(q => q.join(' ')).join('\n') + '\n', maxBuffer: 1e9 }).toString().trim().split('\n');
const names = ['fajr', 'sunrise', 'dhuhr', 'asr', 'maghrib', 'isha']; let n = 0, exact = 0, max = 0, hij = 0, qmax = 0, skip = 0; const worst = {}; const big = [];
Q.forEach((q, i) => {
  const [id, han, h, lat, lon, y, m, d] = q, o = out[i].split(' '); const p = CM[ours[id]](); p.madhab = han ? Madhab.Hanafi : Madhab.Shafi; p.highLatitudeRule = hl[h];
  const ramadan = +f.formatToParts(new Date(Date.UTC(y, m - 1, d))).find(x => x.type === 'month').value === 9; if (id === 'makkah' && ramadan) p.ishaInterval = 120;
  const t = new PrayerTimes(new Coordinates(lat, lon), new Date(y, m - 1, d), p);
  if (o[0] !== '1' || names.some(k => isNaN(t[k]))) { skip++; return; }
  names.forEach((k, j) => { const e = Math.abs(+o[j + 1] - t[k] / 1000) / 60; n++; if (e === 0) exact++; if (e > max) max = e; worst[k] = Math.max(worst[k] || 0, e); if (e > 1 && big.length < 5) big.push([q.join(' '), k, e]); });
  const g = f.formatToParts(new Date(Date.UTC(y, m - 1, d))), hh = ['year', 'month', 'day'].map(k => parseInt(g.find(x => x.type === k).value)).join('-'); if (hh !== o[8]) hij++;
  let dq = Math.abs(Qibla(new Coordinates(lat, lon)) - +o[7]); dq = Math.min(dq, 360 - dq); qmax = Math.max(qmax, dq);
});
console.log({ compared: n, exactShare: (exact / n * 100).toFixed(3) + '%', maxDiffMinutes: max, worst, hijriWrong: hij, qiblaMaxDiffDeg: +qmax.toFixed(6), skipped: skip }); if (big.length) console.log(big);
process.exit(max > 1.02 || hij || qmax > 0.01 || skip > 0 ? 1 : 0);
