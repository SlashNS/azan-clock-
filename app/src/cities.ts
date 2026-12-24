// A built-in list that works without internet, then Open-Meteo for smaller places
import data from './cities.json';
import names from './countries.json';
export type City = { name: string; place: string; cc: string; lat: number; lon: number; tz: string };
const geo = data as unknown as { c: [string, string, number, number, number][]; z: string[]; t: Record<string, string> }, land = names as Record<string, string>;
const plain = (s: string) => s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
export const METHOD: Record<string, string> = { US: 'isna', CA: 'isna', MX: 'isna', SA: 'makkah', YE: 'makkah', EG: 'egypt', LY: 'egypt', SD: 'egypt', SY: 'egypt', LB: 'egypt', IQ: 'egypt', JO: 'egypt', PS: 'egypt', PK: 'karachi', IN: 'karachi', BD: 'karachi', AF: 'karachi', AE: 'dubai', BH: 'dubai', OM: 'dubai', KW: 'kuwait', QA: 'qatar', TR: 'turkey', SG: 'singapore', MY: 'malaysia', BN: 'malaysia', ID: 'indonesia', FR: 'france', MA: 'morocco', EH: 'morocco', DZ: 'algeria', TN: 'tunisia', RU: 'russia', IR: 'tehran' };
export const ruleFor = (tz: string) => geo.t[tz];
export function near(q: string): City[] { const k = plain(q.trim()), out: City[] = []; if (k.length < 2) return out; for (const c of geo.c) { const n = plain(c[0]); if (n.startsWith(k) || n.includes(' ' + k)) { out.push({ name: c[0], place: land[c[1]] ?? c[1], cc: c[1], lat: c[2], lon: c[3], tz: geo.z[c[4]] }); if (out.length > 7) break; } } return out; }
export async function online(q: string): Promise<City[]> { const r = await fetch('https://geocoding-api.open-meteo.com/v1/search?count=8&language=en&format=json&name=' + encodeURIComponent(q.trim())); const j = await r.json(); return (j.results ?? []).filter((c: any) => c.timezone && ruleFor(c.timezone)).map((c: any) => ({ name: c.name, place: [c.admin1, c.country].filter(Boolean).join(', '), cc: c.country_code ?? '', lat: c.latitude, lon: c.longitude, tz: c.timezone })); }
