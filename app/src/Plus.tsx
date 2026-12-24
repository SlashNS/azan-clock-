import { useEffect, useState } from 'react';
import { Linking, Platform, Pressable, View } from 'react-native';
import { useClock } from './clock';
import { PRIVACY_URL, TERMS_URL } from './config';
import * as shop from './shop';
import { C } from './theme';
import { useUpdates } from './updates';
import { Button, Sheet, T } from './ui';
export function Plus() {
  const u = useUpdates(), c = useClock(), [list, setList] = useState<shop.Offer[] | null>(null), [pick, setPick] = useState(''), [busy, setBusy] = useState(false);
  useEffect(() => { if (u.paywall) { setList(null); shop.offers().then(o => { setList(o); setPick(o[0]?.id ?? ''); }).catch(() => setList([])); } }, [u.paywall]); if (!u.paywall) return null;
  const done = async (f: () => Promise<boolean>, no: string) => { setBusy(true); await c.run(async () => { if (await f()) { await u.checkPaid(); u.setPaywall(false); c.say('Azan Clock Plus is on'); } else if (no) c.say(no, true); }); setBusy(false); }, o = list?.find(x => x.id === pick), link = (t: string, url: string) => (url ? <Pressable accessibilityRole="link" hitSlop={10} onPress={() => Linking.openURL(url)}><T size={15} style={{ textDecorationLine: 'underline', color: C.mute }}>{t}</T></Pressable> : null);
  return <Sheet title="Azan Clock Plus" open onClose={() => u.setPaywall(false)}>
    <T>New features for your clock as they come out, sent straight from this app. Your clock keeps everything it can do today without it, and security fixes are always free.</T>
    {u.release && !u.free ? <View style={{ marginTop: 14 }}><T bold>In version {u.release.version}</T><T>{u.release.notes}</T></View> : null}
    <View style={{ marginTop: 18, gap: 10 }}>{(list ?? []).map(x => <Pressable key={x.id} accessibilityRole="radio" aria-checked={x.id === pick} onPress={() => setPick(x.id)} style={{ padding: 16, borderRadius: 14, borderWidth: 1.5, borderColor: x.id === pick ? C.gold : C.line, flexDirection: 'row', justifyContent: 'space-between' }}><T bold={x.id === pick} size={18}>{x.title}</T><T size={18}>{x.price}{x.period ? ` per ${x.period}` : ''}</T></Pressable>)}</View>
    {list && !list.length ? <T style={{ marginTop: 6 }}>The subscription isn't available right now. Check your internet and try again later.</T> : <><Button id="buy" kind="gold" busy={busy || !list} disabled={!o} title="Subscribe" style={{ marginTop: 18 }} onPress={() => done(() => shop.buy(o!), '')} />
      {o ? <T dim size={15} style={{ marginTop: 12 }}>{o.price}{o.period ? ` every ${o.period}` : ''}, charged to your {Platform.OS === 'android' ? 'Google Play' : 'Apple'} account. It renews by itself until you cancel, at least a day before the next charge, in your {Platform.OS === 'android' ? 'Google Play' : 'App Store'} account settings.</T> : null}</>}
    <Button kind="quiet" small disabled={busy} title="Restore purchases" style={{ marginTop: 10 }} onPress={() => done(shop.restore, 'No subscription was found for this account')} /><View style={{ flexDirection: 'row', justifyContent: 'center', gap: 24, marginTop: 8 }}>{link('Terms of use', TERMS_URL)}{link('Privacy policy', PRIVACY_URL)}</View>
  </Sheet>;
}
