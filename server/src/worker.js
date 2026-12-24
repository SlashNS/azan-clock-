// The update server: a small Cloudflare Worker between the app and the private updates repo.
//   GET /latest              the newest updates, for everyone to see
//   GET /file?version=1.2.3  the signed file. "free" updates go to everyone, "plus" updates to subscribers (asked at RevenueCat).
//                            A "plus" update with "from" is a fix: it is also free for clocks that already have that version.
// Settings: UPDATES_REPO. Secrets: GITHUB_TOKEN (read-only, this one repo), REVENUECAT_KEY (secret API key).
// The clock checks the maker's signature itself, so even a broken server can't put foreign software on a clock.
const VERSION = /^\d{1,3}\.\d{1,3}\.\d{1,3}$/, num = v => v.split('.').reduce((a, x) => a * 256 + +x, 0), LOOK_BACK = 12;
const json = (status, body, extra = {}) => new Response(JSON.stringify(body), { status, headers: { 'Content-Type': 'application/json', 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff', ...extra } });
const github = (env, path, accept) => fetch(path.startsWith('https:') ? path : `https://api.github.com/repos/${env.UPDATES_REPO}/${path}`, { headers: { Authorization: `Bearer ${env.GITHUB_TOKEN}`, Accept: accept, 'User-Agent': 'azan-clock-updates', 'X-GitHub-Api-Version': '2022-11-28' }, redirect: 'manual' });
async function asset(env, a) {  // GitHub answers with a short-lived link. It gets no token of ours.
  const r = await github(env, `releases/assets/${a.id}`, 'application/octet-stream'); if (r.status === 200) return r;
  const to = r.headers.get('Location'); if (r.status !== 302 || !to?.startsWith('https://')) throw Error('asset ' + r.status); const f = await fetch(to); if (!f.ok) throw Error('asset file ' + f.status); return f;
}
async function describe(env, rel) {
  const files = rel.assets ?? [], news = files.find(a => a.name === 'update.json'), bin = files.find(a => a.name === 'azan-clock-update.bin'); if (rel.draft || rel.prerelease || !news || !bin) return null;
  const j = await (await asset(env, news)).json(); if (!VERSION.test(j.version) || !['free', 'plus'].includes(j.tier) || (j.from !== undefined && !VERSION.test(j.from))) { console.error('update.json is not valid in release ' + rel.id); return null; }  // one bad release must not hide the others
  return { bin, info: { version: j.version, tier: j.tier, ...(j.from ? { from: j.from } : {}), notes: String(j.notes ?? '').slice(0, 1000), size: bin.size } };
}
async function updates(env) {
  const r = await github(env, 'releases?per_page=' + LOOK_BACK, 'application/vnd.github+json'); if (r.status !== 200) throw Error('releases ' + r.status);
  return (await Promise.all((await r.json()).slice(0, LOOK_BACK).map(x => describe(env, x)))).filter(Boolean).sort((a, b) => num(b.info.version) - num(a.info.version));
}
async function subscribed(env, customer) {
  if (!/^[\w$:.-]{8,120}$/.test(customer ?? '')) return false;
  const r = await fetch('https://api.revenuecat.com/v1/subscribers/' + encodeURIComponent(customer), { headers: { Authorization: `Bearer ${env.REVENUECAT_KEY}` } }); if (!r.ok) throw Error('subscription check ' + r.status);
  const e = (await r.json()).subscriber?.entitlements?.plus; if (!e) return false; if (e.expires_date === null) return true;
  return Math.max(Date.parse(e.expires_date) || 0, Date.parse(e.grace_period_expires_date) || 0) > Date.now();
}
export default {
  async fetch(req, env) {
    const { pathname, searchParams } = new URL(req.url); if (req.method !== 'GET') return json(405, { error: 'Not allowed' }); if (pathname !== '/latest' && pathname !== '/file') return json(404, { error: 'Not found' });
    try {
      const all = await updates(env); if (pathname === '/latest') return json(200, { updates: all.map(u => u.info) }, { 'Cache-Control': 'public, max-age=300' });
      const n = all.find(u => u.info.version === searchParams.get('version')); if (!n) return json(404, { error: 'That version is not here' }); const has = req.headers.get('X-Clock-Version') ?? '';
      const fix = n.info.from && VERSION.test(has) && num(has) >= num(n.info.from); if (n.info.tier === 'plus' && !fix && !(await subscribed(env, req.headers.get('X-Customer')))) return json(402, { error: 'This update is part of Azan Clock Plus' });
      return new Response((await asset(env, n.bin)).body, { headers: { 'Content-Type': 'application/octet-stream', 'Content-Length': String(n.bin.size), 'Cache-Control': 'private, no-store', 'X-Content-Type-Options': 'nosniff' } });
    } catch (e) { console.error(e.message); return json(503, { error: 'Updates are taking a break. Try again later.' }); }  // what went wrong stays in the log
  },
};
