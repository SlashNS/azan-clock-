import { useEffect, useRef } from 'react';
import { Pressable, View } from 'react-native';
import { useClock } from './clock';
import { C } from './theme';
import type { AlarmSet } from './types';
import { Choose, Field, Group, H, minuteTime, Page, Range, Row, Stepper, Switch, T, Toggle } from './ui';
const DAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
// One step per tap. Holding the button keeps going.
function Nudge({ sign, label, onStep }: { sign: string; label: string; onStep: () => void }) {
  const t = useRef<any>(null), f = useRef(onStep); f.current = onStep; const stop = () => { clearInterval(t.current); t.current = null; }; useEffect(() => stop, []);
  return <Pressable accessibilityRole="button" accessibilityLabel={label} onPress={() => f.current()} delayLongPress={350} onLongPress={() => { stop(); t.current = setInterval(() => f.current(), 90); }} onPressOut={stop} style={({ pressed }) => ({ width: 46, height: 54, alignItems: 'center', justifyContent: 'center', opacity: pressed ? 0.5 : 1 })}><T size={24} style={{ color: C.gold }}>{sign}</T></Pressable>;
}
export function TimePick({ title, value, onChange, h24 }: { title: string; value: number; onChange: (m: number) => void; h24: boolean }) {
  const h = Math.floor(value / 60), m = value % 60, set = (H: number, M: number) => onChange(((H + 24) % 24) * 60 + ((M + 60) % 60));
  const part = (label: string, text: string, step: (d: number) => void) => <View style={{ flex: 1, flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', backgroundColor: C.raised, borderRadius: 14 }}><Nudge sign="−" label={`${title}, ${label} earlier`} onStep={() => step(-1)} /><T bold size={24}>{text}</T><Nudge sign="+" label={`${title}, ${label} later`} onStep={() => step(1)} /></View>;
  return <View style={{ paddingVertical: 8 }}><T dim size={15} style={{ marginBottom: 6 }}>{title}</T><View style={{ flexDirection: 'row', gap: 10 }}>{part('hour', h24 ? String(h).padStart(2, '0') : `${h % 12 || 12} ${h < 12 ? 'AM' : 'PM'}`, d => set(h + d, m))}{part('minute', String(m).padStart(2, '0'), d => set(h, m + d))}</View></View>;
}
export function Alarms() {
  const c = useClock(), cfg = c.cfg!, lib = c.lib!, put = (i: number, x: Partial<AlarmSet>, wait = false) => c.set({ alarms: cfg.alarms.map((a, k) => (k === i ? { ...a, ...x } : a)) }, wait);
  return <Page><H>Alarms</H>{cfg.alarms.map((a, i) => { const name = a.label || (a.mode ? 'Before Fajr' : `Alarm ${i + 1}`); return <Group key={i} style={{ marginBottom: 14 }}>
    <Row first title={a.mode ? <T size={26} bold style={{ color: a.on ? C.ivory : C.mute }}>{a.before} min before Fajr</T> : <T size={34} bold style={{ color: a.on ? C.ivory : C.mute, lineHeight: 42 }}>{minuteTime(a.hh * 60 + a.mm, cfg.h24)}</T>} sub={name + (a.ramadan ? ', in Ramadan' : '')} right={<Toggle label={name} value={a.on} onChange={on => put(i, { on })} />} />
    {a.on ? <><View style={{ paddingHorizontal: 16, paddingBottom: 6 }}>
      {a.mode ? <Stepper title="How long before" value={a.before} min={5} max={240} by={5} onChange={before => put(i, { before }, true)} /> : <><TimePick title="Rings at" h24={cfg.h24} value={a.hh * 60 + a.mm} onChange={m => put(i, { hh: Math.floor(m / 60), mm: m % 60 }, true)} />
        <View style={{ flexDirection: 'row', justifyContent: 'space-between', marginVertical: 8 }}>{DAYS.map((d, k) => { const on = !!((a.days >> k) & 1); return <Pressable key={d} accessibilityRole="checkbox" accessibilityLabel={d} aria-checked={on} hitSlop={2} onPress={() => put(i, { days: a.days ^ (1 << k) })} style={{ width: 42, height: 42, borderRadius: 21, alignItems: 'center', justifyContent: 'center', backgroundColor: on ? C.gold : C.raised }}><T bold={on} size={16} style={{ color: on ? C.ink : C.mute }}>{d[0]}</T></Pressable>; })}</View></>}
      <Range title="Volume" value={a.vol} onChange={vol => put(i, { vol })} /></View>
      <Choose title="Sound" value={a.sound} options={[{ v: '', t: 'Soft chime' }, ...lib.library.map(x => ({ v: x.file, t: x.title }))]} onChange={sound => put(i, { sound })} />
      <Choose title="Alarm type" value={a.mode} options={[{ v: 0, t: 'At a set time' }, { v: 1, t: 'Before Fajr', s: 'Moves with Fajr every day, good for suhoor' }]} onChange={mode => put(i, { mode })} />
      {a.mode ? <Switch title="Only in Ramadan" value={a.ramadan} onChange={ramadan => put(i, { ramadan })} /> : null}
      <View style={{ paddingHorizontal: 16, paddingBottom: 16 }}><Field title="Name" value={a.label} maxLength={30} placeholder={a.mode ? 'Suhoor' : 'Wake up'} onChangeText={label => put(i, { label }, true)} /></View></> : null}</Group>; })}
    <Group style={{ paddingHorizontal: 16, paddingBottom: 14 }}><Stepper title="Snooze" value={cfg.snooze} min={1} max={60} onChange={snooze => c.set({ snooze }, true)} /><T dim size={15}>Press the golden tip to snooze. Hold it to stop.</T></Group>
    <H>Waking for Fajr</H><Group><Switch first title="Dawn light" sub="The screen and lamp brighten slowly before Fajr" value={cfg.dawn} onChange={dawn => c.set({ dawn })} />{cfg.dawn ? <View style={{ paddingHorizontal: 16 }}><Stepper title="Starts before Fajr" value={cfg.dawnMin} min={5} max={60} by={5} onChange={dawnMin => c.set({ dawnMin }, true)} /></View> : null}<Switch title="Start softly" sub="Azans grow louder over a few seconds" value={cfg.fade} onChange={fade => c.set({ fade })} /><Switch title="Same loudness" sub="Evens out quiet and loud recordings" value={cfg.level} onChange={level => c.set({ level })} /><Switch title="Lamp glows with the azan" value={cfg.azanLight} onChange={azanLight => c.set({ azanLight })} /></Group></Page>;
}
