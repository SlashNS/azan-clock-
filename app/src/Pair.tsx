import * as Device from 'expo-device';
import { useState } from 'react';
import { View } from 'react-native';
import { findClocks, pairWith, useClock } from './clock';
import { TEST_HOST } from './config';
import { Mihrab } from './Mihrab';
import { Scan } from './Scan';
import { C, F } from './theme';
import { Button, Field, Page, Sheet, T } from './ui';
export function Pair({ close }: { close?: () => void }) {
  const c = useClock(), [mode, setMode] = useState<'' | 'scan' | 'type'>(''), [code, setCode] = useState(''), [busy, setBusy] = useState(false), [err, setErr] = useState(''), [wifi, setWifi] = useState<{ ssid: string; pass: string } | null>(null);
  const go = async (digits: string, host?: string) => { if (busy) return; setErr(''); setBusy(true); try {
    if (digits.replace(/\D/g, '').length !== 6) throw Error('The code has 6 digits.');
    const found = await findClocks(undefined, host ? [host] : []); const x = (host && found.find(f => f.host === host)) || found[0]; if (!x) throw Error("Couldn't find the clock. Put this phone on the same Wi-Fi as the clock, and allow local network access if your phone asks.");
    if (!host && found.length > 1) throw Error('There is more than one clock on this Wi-Fi. Scan the code instead.');
    const s = await pairWith(x.host, x.hello.id, digits, Device.deviceName || Device.modelName || 'Phone'); await c.add(s); close?.(); } catch (e) { setErr((e as Error).message); } finally { setBusy(false); } };
  const read = (t: string) => { const m = /^http:\/\/([\w.-]+)\/#code=(\d{6})$/.exec(t), w = /^WIFI:T:WPA;S:([^;]+);P:([^;]+);;$/.exec(t); if (m) { setMode('type'); setCode(m[2]); go(m[2], m[1]); } else if (w) { setMode(''); setWifi({ ssid: w[1], pass: w[2] }); } else setErr("That isn't an Azan clock's code."); };
  return <Page>
    <Mihrab sky="dusk" part={0.72}><T style={{ fontFamily: F.ar, fontSize: 42, lineHeight: 72 }}>مواقيت الصلاة</T><T bold size={30}>Azan Clock</T></Mihrab>
    <T size={19} style={{ marginTop: 24, textAlign: 'center' }}>On the clock, tap the settings gear, then Phone setup. A code appears on its screen.</T>
    {wifi ? <View style={{ marginTop: 18, padding: 16, borderRadius: 14, borderWidth: 1, borderColor: C.gold }}><T bold>First join the clock's own Wi-Fi</T><T style={{ marginTop: 4 }}>In your phone's Wi-Fi settings choose {wifi.ssid} and type {wifi.pass}. Come back here, tap Type the code, and use the 6 digits on the clock.</T></View> : null}
    {err && !mode ? <T style={{ color: C.bad, marginTop: 14, textAlign: 'center' }}>{err}</T> : null}
    <Button kind="gold" title="Scan the code" style={{ marginTop: 24 }} onPress={() => { setErr(''); setMode('scan'); }} /><Button id="type" title="Type the code" style={{ marginTop: 12 }} onPress={() => { setErr(''); setMode('type'); }} />
    <Button id="demo" kind="quiet" title={close ? 'Cancel' : 'Try it without a clock'} style={{ marginTop: 6 }} onPress={() => (close ? close() : c.startDemo())} />
    <Sheet title="Scan the code" open={mode === 'scan'} onClose={() => setMode('')}><Scan onText={read} />{err ? <T style={{ color: C.bad, marginTop: 12 }}>{err}</T> : null}</Sheet>
    <Sheet title="Type the code" open={mode === 'type'} onClose={() => setMode('')}><Field title="6 digits from the clock's screen" testID="code" value={code} onChangeText={setCode} keyboardType="number-pad" maxLength={7} autoFocus style={{ fontSize: 30, letterSpacing: 6, minHeight: 62 }} />{err ? <T style={{ color: C.bad, marginTop: 12 }} accessibilityLiveRegion="polite">{err}</T> : null}<Button id="pair" kind="gold" busy={busy} title={busy ? 'Pairing' : 'Pair'} style={{ marginTop: 18 }} onPress={() => go(code, TEST_HOST || undefined)} /></Sheet>
  </Page>;
}
