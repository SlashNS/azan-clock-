// Finds new clock software, checks the subscription, and hands the file to the clock
import React, { createContext, useCallback, useContext, useEffect, useRef, useState } from 'react';
import { UPDATE_SERVER } from './config';
import { useClock } from './clock';
import { dropFile, fetchFile } from './files';
import * as shop from './shop';
import { choose, isFree } from './choose';
import type { Release } from './types';

type Step = { step: 'idle' | 'looking' | 'downloading' | 'sending' | 'restarting' | 'done' | 'failed'; part: number; msg: string };
type Updates = { release: Release | null; free: boolean; step: Step; paid: boolean; look: (loud?: boolean) => Promise<void>; install: () => Promise<void>; checkPaid: () => Promise<boolean>; paywall: boolean; setPaywall: (b: boolean) => void };
const Ctx = createContext<Updates>(null as unknown as Updates); export const useUpdates = () => useContext(Ctx);
const DEMO: Release = { version: '1.2.0', tier: 'plus', size: 2100000, notes: 'Quran recitation after Fajr, a reading light on the lamp, and a softer dawn.' };

export function UpdatesProvider({ children }: { children: React.ReactNode }) {
  const clock = useClock(), [all, setAll] = useState<Release[]>([]), [step, setStep] = useState<Step>({ step: 'idle', part: 0, msg: '' }), [paid, setPaid] = useState(false), [paywall, setPaywall] = useState(false);
  const demo = !!clock.current?.demo, ver = clock.st?.version, stRef = useRef(clock.st); stRef.current = clock.st;
  const release = ver ? choose(all, ver, paid) : null, free = !!(release && ver && isFree(release, ver));
  const checkPaid = useCallback(async () => { const p = await shop.subscribed().catch(() => false); setPaid(p); return p; }, []);
  const look = useCallback(async (loud = false) => {
    if (demo) { setAll([DEMO]); return; }
    if (!UPDATE_SERVER) { setAll([]); if (loud) clock.say('This is the newest version'); return; }
    try { const r = await fetch(UPDATE_SERVER + '/latest'); if (!r.ok) throw Error(); const j: { updates: Release[] } = await r.json(); setAll(j.updates); if (loud && ver && !choose(j.updates, ver, true)) clock.say('This is the newest version'); }
    catch { if (loud) clock.say("Couldn't look for updates. Check this phone's internet.", true); }
  }, [demo, ver, clock.say]);
  useEffect(() => { if (ver) { look(); checkPaid(); } }, [ver, demo]);
  useEffect(() => { setStep({ step: 'idle', part: 0, msg: '' }); }, [clock.current?.id]);

  const install = useCallback(async () => {
    if (!release) return; if (!free && !(await checkPaid())) { setPaywall(true); return; }
    const want = release.version, go = (s: Step['step'], part = 0, msg = '') => setStep({ step: s, part, msg });
    if (demo) { for (let i = 0; i <= 10; i++) { go(i < 5 ? 'downloading' : 'sending', i < 5 ? i / 5 : (i - 5) / 5); await new Promise(r => setTimeout(r, 250)); } go('restarting'); await new Promise(r => setTimeout(r, 1500)); clock.demoInstall(want); await clock.refresh(); go('done', 1, `Updated to version ${want}`); return; }
    let file; try {
      go('downloading'); try { file = await fetchFile(`${UPDATE_SERVER}/file?version=${want}`, { 'X-Clock-Version': ver ?? '', ...(free ? {} : { 'X-Customer': await shop.customer() }) }, release.size, p => go('downloading', p)); }
      catch (e) { if (/\b402\b/.test(String((e as Error).message))) { go('idle'); setPaywall(true); return; } throw Error("The update didn't download. Check this phone's internet and try again."); }
      go('sending'); await clock.upload('update', file, p => go('sending', p)); go('restarting');
      for (let i = 0; i < 60; i++) { await new Promise(r => setTimeout(r, 3000)); await clock.refresh().catch(() => {}); const s = stRef.current; if (s && s.version === want && !s.update.pct) { go('done', 1, `Updated to version ${want}`); return; } if (s && /went back/.test(s.update.msg)) throw Error(s.update.msg); }
      throw Error("The clock hasn't come back yet. Check its screen.");
    } catch (e) { go('failed', 0, (e as Error).message); } finally { if (file) dropFile(file); }
  }, [release, free, ver, demo, clock, checkPaid]);
  return <Ctx.Provider value={{ release, free, step, paid, look, install, checkPaid, paywall, setPaywall }}>{children}</Ctx.Provider>;
}
