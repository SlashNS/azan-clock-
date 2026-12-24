import { useEffect, useState } from 'react';
import { Pressable, ScrollView, View } from 'react-native';
import { useClock } from './clock';
import { Mihrab, skyAt } from './Mihrab';
import { AR, C, F, P5, P6 } from './theme';
import { useUpdates } from './updates';
import { Button, Choose, clockTime, Group, H, Icon, IconButton, Page, Range, Row, Sheet, Stepper, T } from './ui';

const span = (s: number) => { const m = Math.max(1, Math.ceil(s / 60)), h = Math.floor(m / 60); return h ? `${h}\u00a0h\u00a0${m % 60}\u00a0min` : `${m}\u00a0min`; };
export function Today({ go }: { go: (tab: string) => void }) {
  const c = useClock(), u = useUpdates(), [, tick] = useState(0), [open, setOpen] = useState(-1), [month, setMonth] = useState(false); useEffect(() => { const t = setInterval(() => tick(n => n + 1), 1000); return () => clearInterval(t); }, []);
  const s = c.st!, cfg = c.cfg!, lib = c.lib!, now = Date.now() / 1000 + c.skew, z = cfg.tzname, t = s.times, next = s.next, [hm, ap] = clockTime(now, z, cfg.h24).split(' ');
  let day = ''; try { day = new Intl.DateTimeFormat('en-US', { timeZone: z, weekday: 'long', month: 'long', day: 'numeric' }).format(now * 1000); } catch {}
  let part = 0; if (t && next) { const after = t.findIndex(x => x > now), from = after > 0 ? t[after - 1] : after === 0 ? t[5] - 86400 : t[5]; part = Math.max(0, Math.min(1, (now - from) / Math.max(60, next.t - from))); }
  const p = open >= 0 ? cfg.prayers[open] : null, six = open > 0 ? open + 1 : 0, put = (i: number, x: Partial<typeof cfg.prayers[0]>, wait = false) => c.set({ prayers: cfg.prayers.map((q, k) => (k === i ? { ...q, ...x } : q)) }, wait);
  return <Page>
    <Mihrab sky={skyAt(now, t)} part={part}>
      {next && t ? <T style={{ fontFamily: F.ar, fontSize: 44, lineHeight: 72, color: C.ivory }} accessibilityElementsHidden importantForAccessibility="no">{AR[next.i]}</T> : null}
      <T bold size={64} style={{ lineHeight: 70 }} testID="time">{s.timeOk ? hm : '--:--'}{ap ? <T size={22} bold> {ap}</T> : null}</T>
      {next && t ? <T size={19} style={{ textAlign: 'center' }}>{P6[next.i]} at {clockTime(next.t, z, cfg.h24)}, in {span(next.t - now)}</T> : <T size={18} style={{ textAlign: 'center' }}>{s.timeOk ? 'Choose your city to see prayer times' : 'Setting the time'}</T>}
    </Mihrab>
    <T dim style={{ textAlign: 'center', marginTop: 14 }}>{day}{s.hijri ? `\n${s.hijri.d} ${s.hijri.name} ${s.hijri.y}` : ''}</T>
    {u.release && u.step.step === 'idle' ? <Pressable testID="ready" accessibilityRole="button" onPress={() => go('clock')} style={{ marginTop: 20, padding: 16, borderRadius: 14, borderWidth: 1, borderColor: C.gold, flexDirection: 'row', alignItems: 'center' }}><View style={{ flex: 1 }}><T bold size={18}>Version {u.release.version} is ready for your clock</T><T dim size={16}>{u.release.notes}</T></View><Icon name="next" color={C.gold} size={20} /></Pressable> : null}
    {!t ? <Button kind="gold" title="Choose your city" style={{ marginTop: 22 }} onPress={() => go('clock')} /> : <>
      <H>{cfg.city || 'Prayer times'}</H>
      <Group>{P6.map((n, i) => { const k = i ? i - 1 : 0, sun = i === 1, q = cfg.prayers[k], is = next?.i === i && t[i] > now, past = t[i] < now, color = is ? C.gold : past ? C.mute : C.ivory;
        return <Row key={n} first={!i} label={sun ? undefined : `${n}, ${clockTime(t[i], z, cfg.h24)}, ${q.on ? lib.used[k] : 'silent'}`} onPress={sun ? undefined : () => setOpen(k)} title={<View style={{ flexDirection: 'row', alignItems: 'baseline', gap: 10 }}><T size={20} bold={is} style={{ color }}>{n}</T><T style={{ fontFamily: F.ar, fontSize: 17, lineHeight: 28, color: C.mute }} accessibilityElementsHidden importantForAccessibility="no">{AR[i]}</T></View>} sub={sun ? undefined : q.on ? lib.used[k] : 'Silent'}
          right={<><T size={20} bold={is} style={{ color }}>{clockTime(t[i], z, cfg.h24)}</T>{sun ? <View style={{ width: 48 }} /> : <View style={{ marginLeft: 4 }}><IconButton id={'bell' + k} name={q.on ? 'bell' : 'belloff'} on={q.on} label={`${n} azan ${q.on ? 'on' : 'off'}`} color={q.on ? C.gold : C.mute} onPress={() => put(k, { on: !q.on })} /></View>}</>} />; })}</Group>
      <Group style={{ marginTop: 16 }}><Row first title="Lamp" sub={['Off', 'Soft', 'Bright'][s.lamp] ?? 'On'} right={<IconButton name="lamp" label="Switch the lamp" on={!!s.lamp} color={s.lamp ? C.gold : C.mute} onPress={() => c.run(async () => { await c.api('lamp', {}); await c.refresh(); })} />} /><Row title="Qibla" sub="Clockwise from true north" right={<T size={20}>{s.qibla}°</T>} /><Row title="Whole month" onPress={() => setMonth(true)} right={<Icon name="next" color={C.mute} size={20} />} /></Group>
      <T dim size={15} style={{ marginTop: 14 }}>{c.methods.find(m => m.id === cfg.method)?.name}, {cfg.hanafi ? 'Hanafi' : 'standard'} Asr. Your mosque's timetable comes first. Tap a prayer to move its time.</T></>}
    <Sheet title={open >= 0 ? P5[open] : ''} open={!!p} onClose={() => setOpen(-1)}>{p ? <>
      <View style={{ marginHorizontal: -16 }}><Choose first title="Azan" value={p.azan} options={[{ v: '', t: 'Choose for me', s: 'The first one that suits this prayer' }, ...lib.library.map(a => ({ v: a.file, t: a.title, s: a.fajr ? 'For Fajr' : undefined }))]} onChange={v => put(open, { azan: v })} /></View>
      <Range title="Volume" value={p.vol} onChange={v => put(open, { vol: v })} /><Stepper title="Chime before" value={p.pre} min={0} max={60} onChange={v => put(open, { pre: v }, true)} /><Stepper title="Move the time" value={cfg.adj[six]} min={-60} max={60} onChange={v => c.set({ adj: cfg.adj.map((a, i) => (i === six ? v : a)) }, true)} />
      <Button title={s.playing.state === 'test' ? 'Stop' : 'Hear it on the clock'} style={{ marginTop: 14 }} onPress={() => c.run(async () => { if (s.playing.state !== 'idle') await c.api('stop', {}); else { const a = lib.library.find(x => x.file === p.azan) ?? lib.library.find(x => x.title === lib.used[open]); await c.api('play', { file: a?.file ?? '', vol: p.vol }); } await c.refresh(); })} /></> : null}</Sheet>
    {month ? <Month close={() => setMonth(false)} /> : null}
  </Page>;
}
function Month({ close }: { close: () => void }) {
  const c = useClock(), [y0, m0, d0] = c.st!.date.split('-').map(Number), [at, setAt] = useState({ y: y0, m: m0 }), [rows, setRows] = useState<{ d: number; h: string; t?: number[] }[]>([]);
  useEffect(() => { let on = true; setRows([]); c.run(async () => { const r = await c.api(`month?y=${at.y}&m=${at.m}`); if (on) setRows(r); }); return () => { on = false; }; }, [at.y, at.m]);
  const move = (d: number) => setAt(a => ({ y: a.y + (a.m + d > 12 ? 1 : a.m + d < 1 ? -1 : 0), m: ((a.m + d + 11) % 12) + 1 })), cell = { width: 52, textAlign: 'right' as const };
  return <Sheet title={new Date(Date.UTC(at.y, at.m - 1, 1)).toLocaleDateString('en-US', { month: 'long', year: 'numeric', timeZone: 'UTC' })} open onClose={close}><View style={{ flexDirection: 'row', gap: 10, marginBottom: 10 }}><Button small title="Previous" onPress={() => move(-1)} /><Button small title="Next" onPress={() => move(1)} /></View>
    <ScrollView horizontal><View><View style={{ flexDirection: 'row', paddingVertical: 6 }}><T style={{ width: 26 }}> </T>{P6.map(n => <T key={n} dim size={13} style={cell}>{n}</T>)}</View>{rows.map(r => { const now = r.d === d0 && at.m === m0 && at.y === y0; return <View key={r.d} style={{ flexDirection: 'row', paddingVertical: 5, borderTopWidth: 0.5, borderColor: C.line }}><T bold={now} style={{ width: 26, color: now ? C.gold : C.ivory }}>{r.d}</T>{(r.t ?? []).map((t, i) => <T key={i} size={16} bold={now} style={[cell, { color: now ? C.gold : C.ivory }]}>{clockTime(t, c.cfg!.tzname, c.cfg!.h24).replace(/ [AP]M/, '')}</T>)}</View>; })}</View></ScrollView></Sheet>;
}
