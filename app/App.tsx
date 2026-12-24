import { AlegreyaSans_400Regular } from '@expo-google-fonts/alegreya-sans/400Regular';
import { AlegreyaSans_500Medium } from '@expo-google-fonts/alegreya-sans/500Medium';
import { AlegreyaSans_700Bold } from '@expo-google-fonts/alegreya-sans/700Bold';
import { ArefRuqaa_400Regular } from '@expo-google-fonts/aref-ruqaa/400Regular';
import { useFonts } from 'expo-font';
import { StatusBar } from 'expo-status-bar';
import { Component, useEffect, useState, type ReactNode } from 'react';
import { ActivityIndicator, Pressable, View } from 'react-native';
import { SafeAreaProvider, useSafeAreaInsets } from 'react-native-safe-area-context';
import { Alarms } from './src/Alarms';
import { Azans } from './src/Azans';
import { ClockProvider, useClock } from './src/clock';
import { Pair } from './src/Pair';
import { Plus } from './src/Plus';
import { Settings, WifiSheet } from './src/Settings';
import { C, P5 } from './src/theme';
import { Today } from './src/Today';
import { UpdatesProvider, useUpdates } from './src/updates';
import { Bar, Button, Icon, T, type IconName } from './src/ui';

const TABS: [string, string][] = [['today', 'Today'], ['azans', 'Azans'], ['alarms', 'Alarms'], ['clock', 'Clock']];
function Playing() {
  const c = useClock(), p = c.st?.playing; if (!p || p.state === 'idle') return null; const what = p.state === 'azan' ? P5[p.which] : p.state === 'alarm' ? c.cfg?.alarms[p.which]?.label || 'Alarm' : p.state === 'notice' ? `${P5[p.which]} soon` : '';
  return <View style={{ flexDirection: 'row', alignItems: 'center', gap: 14, paddingHorizontal: 18, paddingVertical: 10, backgroundColor: C.raised }}><View style={{ flex: 1 }}><T numberOfLines={1}>{what ? <T bold>{what}: </T> : null}{p.title}</T><Bar part={p.pos} /></View><Button id="stop" small kind="gold" title="Stop" onPress={() => c.run(async () => { await c.api('stop', {}); await c.refresh(); })} /></View>;
}
function Main() {
  const c = useClock(), u = useUpdates(), i = useSafeAreaInsets(), [tab, setTab] = useState('today'), [adding, setAdding] = useState(false), [wifi, setWifi] = useState(false), ready = !!(c.st && c.cfg && c.lib && c.methods.length);
  useEffect(() => { if (ready && c.st!.wifi.mode === 'ap') setWifi(true); }, [ready]); useEffect(() => { setTab('today'); }, [c.current?.id]);
  if (c.link === 'loading') return <View style={{ flex: 1 }} />;
  if (c.link === 'none' || !c.current || adding) return <Pair close={adding ? () => setAdding(false) : undefined} />;
  const wait = <View style={{ flex: 1, justifyContent: 'center', padding: 30 }}>{c.link === 'joining' ? <><ActivityIndicator color={C.gold} size="large" /><T dim style={{ textAlign: 'center', marginTop: 16 }}>Looking for {c.current?.name}</T></>
    : c.link === 'unpaired' ? <><T bold size={24} style={{ textAlign: 'center' }}>This phone isn't paired any more</T><T style={{ textAlign: 'center', marginTop: 10 }}>Someone removed it, or the clock was reset. Pair again with the code on its screen.</T><Button kind="gold" title="Pair again" style={{ marginTop: 22 }} onPress={() => setAdding(true)} /><Button kind="quiet" title="Forget this clock" onPress={() => c.run(() => c.forget(c.current!.id, false))} /></>
    : <><T bold size={24} style={{ textAlign: 'center' }}>Can't reach {c.current?.name}</T><T style={{ textAlign: 'center', marginTop: 10 }}>Check that the clock is plugged in and that this phone is on the same Wi-Fi. If your phone asked about local network access, it has to be allowed.</T><ActivityIndicator color={C.gold} style={{ marginTop: 22 }} /><T dim size={15} style={{ textAlign: 'center', marginTop: 8 }}>Still looking</T><Button title="Pair another clock" style={{ marginTop: 22 }} onPress={() => setAdding(true)} /></>}{c.clocks.length > 1 ? c.clocks.filter(x => x.id !== c.current?.id).map(x => <Button key={x.id} kind="quiet" title={`Switch to ${x.name}`} onPress={() => c.run(() => c.use(x.id))} />) : null}</View>;
  return <View style={{ flex: 1 }}><View style={{ flex: 1 }}>{!ready || c.link === 'unpaired' ? wait : <>
      {c.link === 'lost' ? <View accessibilityLiveRegion="polite" style={{ paddingTop: i.top + 8, paddingBottom: 8, paddingHorizontal: 18, backgroundColor: C.raised }}><T size={16}>The clock isn't answering. Still looking.</T></View> : c.current?.demo ? <View style={{ paddingTop: i.top + 6, paddingBottom: 6, backgroundColor: C.raised }}><T size={15} style={{ textAlign: 'center' }}>Demo clock. Nothing here is real.</T></View> : null}
      {tab === 'today' ? <Today key="t" go={setTab} /> : tab === 'azans' ? <Azans /> : tab === 'alarms' ? <Alarms /> : <Settings key={c.current?.id} addClock={() => setAdding(true)} />}</>}</View>
    {ready && c.link !== 'unpaired' ? <><Playing /><View accessibilityRole="tablist" style={{ flexDirection: 'row', backgroundColor: C.field, paddingBottom: i.bottom, borderTopWidth: 0.5, borderColor: C.line }}>{TABS.map(([k, n]) => { const on = k === tab; return <Pressable key={k} testID={'tab-' + k} accessibilityRole="tab" accessibilityLabel={n + (k === 'clock' && u.release ? ', update ready' : '')} aria-selected={on} onPress={() => setTab(k)} style={{ flex: 1, alignItems: 'center', paddingTop: 9, paddingBottom: 8 }}><View><Icon name={k as IconName} color={on ? C.gold : C.mute} />{k === 'clock' && u.release ? <View style={{ position: 'absolute', right: -5, top: -2, width: 9, height: 9, borderRadius: 5, backgroundColor: C.gold }} /> : null}</View><T size={13} maxFontSizeMultiplier={1.2} style={{ color: on ? C.gold : C.mute }}>{n}</T></Pressable>; })}</View></> : null}
    {wifi && ready ? <WifiSheet close={() => setWifi(false)} /> : null}<Plus /></View>;
}
function Toast() { const c = useClock(), i = useSafeAreaInsets(); return c.toast ? <View pointerEvents="none" accessibilityLiveRegion="assertive" accessibilityRole="alert" testID="toast" style={{ position: 'absolute', left: 18, right: 18, top: i.top + 10, padding: 14, boxShadow: '0 6px 24px rgba(0,0,0,.35)', borderRadius: 14, backgroundColor: c.toast.bad ? '#5A2A2A' : C.ivory }}><T style={{ textAlign: 'center', color: c.toast.bad ? C.ivory : C.ink }}>{c.toast.text}</T></View> : null; }
// If a screen ever fails, say so and offer a way back instead of a blank app
class Catch extends Component<{ children: ReactNode }, { bad: boolean }> { state = { bad: false }; static getDerivedStateFromError() { return { bad: true }; } render() { return this.state.bad ? <View style={{ flex: 1, justifyContent: 'center', padding: 30 }}><T bold size={24} style={{ textAlign: 'center' }}>Something went wrong in the app</T><T style={{ textAlign: 'center', marginTop: 10 }}>Your clock keeps working on its own.</T><Button kind="gold" title="Start again" style={{ marginTop: 22 }} onPress={() => this.setState({ bad: false })} /></View> : this.props.children; } }
export default function App() {
  const [ok, bad] = useFonts({ AlegreyaSans_400Regular, AlegreyaSans_500Medium, AlegreyaSans_700Bold, ArefRuqaa_400Regular }); if (!ok && !bad) return <View style={{ flex: 1, backgroundColor: C.night }} />;
  return <SafeAreaProvider><View style={{ flex: 1, backgroundColor: C.night }}><StatusBar style="light" /><Catch><ClockProvider><UpdatesProvider><Main /><Toast /></UpdatesProvider></ClockProvider></Catch></View></SafeAreaProvider>;
}
