// Everything the app says to the clock, and what it last heard back
import React, { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';
import { AppState } from 'react-native';
import { TEST_HOST } from './config';
import { demoClock } from './demo';
import { getRandomBytes } from 'expo-crypto';
import { fileSize, myAddress, sendFile } from './files';
import { Link, pair, Unpaired, type Send } from './link';
import * as store from './store';
import type { Hello, Library, Method, Picked, SavedClock, Settings, State } from './types';

const LOST = "The clock didn't answer. Check that it's plugged in and that this phone is on the same Wi-Fi.";
class NoAnswer extends Error {}
const sender = (host: string): Send => async (path, body, ms = 12000) => {
  const c = new AbortController(), t = setTimeout(() => c.abort(), ms);
  try { const r = await fetch(`http://${host}/api/${path}`, { method: body === undefined ? 'GET' : 'POST', headers: body === undefined ? undefined : { 'Content-Type': 'text/plain' }, body, signal: c.signal }); return { status: r.status, json: await r.json() }; }
  catch { throw new NoAnswer(LOST); } finally { clearTimeout(t); }
};
const hello = async (host: string, ms = 2500): Promise<Hello | null> => { try { const h = (await sender(host)('hello', undefined, ms)).json; return h?.clock === 'azan' ? h : null; } catch { return null; } };

// Looks at the usual names first, then asks every address on this Wi-Fi
export async function findClocks(want?: string, known: string[] = []): Promise<{ host: string; hello: Hello }[]> {
  const first = [...new Set([...known, TEST_HOST, 'azan-clock.local', '192.168.4.1'].filter(Boolean))];
  let hit = (await Promise.all(first.map(async host => ({ host, hello: await hello(host) })))).filter(x => x.hello && (!want || x.hello.id === want)) as { host: string; hello: Hello }[];
  if (!hit.length) {
    const me = await myAddress(), m = /^((10|192\.168|172\.(1[6-9]|2\d|3[01]))\..*)\.\d+$/.exec(me ?? '');
    if (m) for (let i = 1; i < 255 && !(want && hit.length); i += 32) hit = hit.concat((await Promise.all(Array.from({ length: Math.min(32, 255 - i) }, async (_, k) => ({ host: `${m[1]}.${i + k}`, hello: await hello(`${m[1]}.${i + k}`, 900) })))).filter(x => x.hello && (!want || x.hello.id === want)) as typeof hit);
  }
  return hit.filter((x, i) => hit.findIndex(y => y.hello.id === x.hello.id) === i);
}
export async function pairWith(host: string, clockId: string, code: string, name: string): Promise<SavedClock> {
  const send = sender(host), k = await pair(send, getRandomBytes, clockId, code), link = new Link(send, k.id, k.key); await link.call('phones/name', { name }); const s: State = await link.call('state');
  return { id: clockId, me: k.id, key: k.key, ip: host === TEST_HOST ? host : s.wifi.ip, host: s.wifi.host, name: 'Azan clock' };
}

type Status = 'loading' | 'none' | 'joining' | 'on' | 'lost' | 'unpaired';
export type Clock = {
  link: Status; clocks: SavedClock[]; current?: SavedClock; st: State | null; cfg: Settings | null; lib: Library | null; methods: Method[]; skew: number; queue: { url: string; title: string; fajr: boolean }[];
  api: (path: string, body?: unknown) => Promise<any>; refresh: () => Promise<void>; set: (change: Partial<Settings>, wait?: boolean) => void; reloadLib: () => Promise<void>;
  upload: (path: string, file: Picked, on?: (p: number) => void) => Promise<void>; download: (q: { url: string; title: string; fajr: boolean }) => void;
  add: (c: SavedClock) => Promise<void>; use: (id: string) => Promise<void>; forget: (id: string, tell: boolean) => Promise<void>; rename: (name: string) => Promise<void>; startDemo: () => void; demoInstall: (v: string) => void;
  toast: { text: string; bad: boolean } | null; say: (text: string, bad?: boolean) => void; run: (f: () => Promise<unknown>) => Promise<void>;
};
const Ctx = createContext<Clock>(null as unknown as Clock); export const useClock = () => useContext(Ctx);

export function ClockProvider({ children }: { children: React.ReactNode }) {
  const [clocks, setClocks] = useState<SavedClock[]>([]), [id, setId] = useState(''), [link, setLink] = useState<Status>('loading');
  const [st, setSt] = useState<State | null>(null), [cfg, setCfg] = useState<Settings | null>(null), [lib, setLib] = useState<Library | null>(null), [methods, setMethods] = useState<Method[]>([]), [queue, setQueue] = useState<Clock['queue']>([]);
  const [toast, setToast] = useState<Clock['toast']>(null), tt = useRef<any>(null), demo = useRef<ReturnType<typeof demoClock> | null>(null);
  const live = useRef({ host: '', link: null as Link | null, looked: 0, misses: 0, jobs: -1, pending: {} as Partial<Settings>, timer: null as any, cfg: null as Settings | null, queue: [] as Clock['queue'], gen: 0 }).current; live.queue = queue;
  const current = clocks.find(c => c.id === id), cur = useRef(current); cur.current = current;
  const say = useCallback((text: string, bad = false) => { clearTimeout(tt.current); setToast({ text, bad }); tt.current = setTimeout(() => setToast(null), bad ? 5000 : 2400); }, []);
  const run = useCallback(async (f: () => Promise<unknown>) => { try { await f(); } catch (e) { say((e as Error).message, true); } }, [say]);
  const keep = async (list: SavedClock[], active: string) => { setClocks(list); setId(active); await store.save('clocks', JSON.stringify({ list: list.filter(c => !c.demo), active })); };

  // The clock's address can change. Its own number is checked before this phone's key is sent to a new address.
  const host = useCallback(async (again = false) => {
    const c = cur.current!; if (live.host && !again) return live.host;
    const known = [c.ip, c.host].filter(Boolean); if (again && Date.now() - live.looked < 20000 && live.host) return live.host;
    live.looked = Date.now(); const f = await findClocks(c.id, known); if (!f.length) throw new NoAnswer(LOST); if (live.host !== f[0].host) live.link = null; live.host = f[0].host; return live.host;
  }, [live]);
  const api = useCallback(async (path: string, body?: unknown) => {
    const c = cur.current; if (!c) throw Error('Pair a clock first.'); if (c.demo) return demo.current!.api(path, body);
    const go = async (again: boolean) => { const h = await host(again); live.link ??= new Link(sender(h), c.me, c.key); return live.link.call(path, body, path === 'wifi/scan' ? 20000 : undefined); };
    try { return await go(false); }
    catch (e) { if (e instanceof Unpaired) { setLink('unpaired'); throw e; } if (e instanceof NoAnswer && body === undefined) return go(true); throw e; }
  }, [host, live]);

  const refresh = useCallback(async () => {
    const gen = live.gen, s: State = await api('state'); if (gen !== live.gen) return; live.misses = 0; setSt(s); setLink('on');
    if (!s.timeOk) await api('time', { epoch: Math.floor(Date.now() / 1000) });
    if (!live.cfg) { const [a, b, m] = await Promise.all([api('settings'), api('library'), api('methods')]); if (gen !== live.gen) return; live.cfg = a; setCfg(a); setLib(b); setMethods(m); }
    if (live.jobs >= 0 && s.job.done !== live.jobs) { setLib(await api('library')); say(s.job.ok ? `${s.job.title || 'Recording'} is ready` : s.job.msg, !s.job.ok); } live.jobs = s.job.done;
    if (!s.job.busy && live.queue.length) { const [q, ...rest] = live.queue; setQueue(rest); await api('library/download', q).catch(e => say(e.message, true)); }
    const ip = s.wifi.mode === 'sta' ? s.wifi.ip : '', c = cur.current; if (c && !c.demo && !TEST_HOST && ip && ip !== c.ip) keep(clocksRef.current.map(x => (x.id === c.id ? { ...x, ip, host: s.wifi.host } : x)), c.id);
  }, [api, live, say]);
  const startDemo = () => { demo.current = demoClock(); setClocks([...clocksRef.current, { id: 'demo', me: '', key: '', ip: '', host: '', name: 'Demo clock', demo: true }]); setId('demo'); };
  const clocksRef = useRef(clocks); clocksRef.current = clocks; const stRef = useRef(st); stRef.current = st;

  useEffect(() => { (async () => { let s: any = null; try { s = JSON.parse((await store.load('clocks')) || 'null'); } catch {} if (s?.list?.length) { setClocks(s.list); setId(s.list.some((c: SavedClock) => c.id === s.active) ? s.active : s.list[0].id); setLink('joining'); } else if (process.env.EXPO_PUBLIC_PREVIEW) startDemo(); else setLink('none'); })(); }, []);
  useEffect(() => {
    if (!id) { setSt(null); setCfg(null); setLib(null); return; } live.gen++; live.host = ''; live.link = null; live.cfg = null; live.jobs = -1; live.misses = 0; live.pending = {}; setSt(null); setCfg(null); setLib(null); setQueue([]); setLink('joining'); let stop = false, timer: any, busy = false;
    const loop = async () => { if (stop || busy) return; busy = true; let dead = false; try { if (AppState.currentState !== 'background') await refresh(); } catch (e) { if (e instanceof Unpaired) dead = true; else if (++live.misses >= 2 && !stop) setLink('lost'); } busy = false; if (stop || dead) return; const s = stRef.current; timer = setTimeout(loop, s && (s.job.busy || s.update.busy || s.playing.state !== 'idle' || live.queue.length) ? 1000 : 3000); };
    loop(); const sub = AppState.addEventListener('change', a => { if (a === 'active') { clearTimeout(timer); loop(); } }); return () => { stop = true; clearTimeout(timer); sub.remove(); };
  }, [id, refresh, live]);

  // Settings change on the phone at once and go to the clock a moment later, so sliders stay smooth
  const flush = useCallback(() => run(async () => { const p = live.pending; live.pending = {}; if (!Object.keys(p).length) return; try { await api('settings', p); } finally { const c = await api('settings').catch(() => null); if (c) { live.cfg = { ...c, ...live.pending }; setCfg(live.cfg); } } setSt(await api('state')); setLib(await api('library')); }), [api, live, run]);
  const set = useCallback((change: Partial<Settings>, wait = false) => { if (!live.cfg) return; live.cfg = { ...live.cfg, ...change }; setCfg(live.cfg); Object.assign(live.pending, change); clearTimeout(live.timer); live.timer = setTimeout(flush, wait ? 500 : 50); }, [flush, live]);
  const reloadLib = useCallback(async () => setLib(await api('library')), [api]);

  const v = useMemo<Clock>(() => ({
    link, clocks, current, st, cfg, lib, methods, skew: st ? st.now - Date.now() / 1000 : 0, queue, api, refresh, set, reloadLib, toast, say, run,
    async upload(path, file, on) {
      const c = cur.current!; if (c.demo) throw Error("The demo clock can't take files."); const { ticket } = await api('ticket', { to: path, size: fileSize(file) }), h = await host(); let r; try { r = await sendFile(`http://${h}/api/${path}`, file, { 'X-Ticket': ticket }, on); } catch { throw Error('The clock stopped answering. Try again.'); }
      let j: any = {}; try { j = JSON.parse(r.body); } catch {} if (r.status !== 200) throw Error(j.error || "The clock didn't accept that file.");
    },
    download(q) { setQueue(a => [...a, q]); say('Added to downloads'); setTimeout(() => refresh().catch(() => {}), 100); },
    async add(c) { await keep([...clocks.filter(x => x.id !== c.id && !x.demo), c], c.id); }, async use(x) { await keep(clocks, x); },
    async forget(x, tell) { const c = clocks.find(a => a.id === x); if (tell && c && !c.demo) { const p = await api('phones').catch(() => []); const me = p.find((q: any) => q.me); if (me) await api('phones/remove', { id: me.id }).catch(() => {}); } const rest = clocks.filter(a => a.id !== x); live.gen++; if (!rest.length) setLink('none'); await keep(rest, rest[0]?.id ?? ''); },
    async rename(name) { await keep(clocks.map(c => (c.id === id ? { ...c, name } : c)), id); },
    startDemo, demoInstall(x) { demo.current?.install(x); },
  }), [link, clocks, current, st, cfg, lib, methods, queue, toast, api, refresh, set, reloadLib, say, run, host, id, live]);
  return <Ctx.Provider value={v}>{children}</Ctx.Provider>;
}
