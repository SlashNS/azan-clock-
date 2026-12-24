import { useState } from 'react';
import { Alert, Platform, View } from 'react-native';
import { useClock } from './clock';
import { pickMp3 } from './files';
import { C } from './theme';
import { Bar, Button, Field, Group, H, Icon, IconButton, len, mb, Page, Row, Switch, T } from './ui';
export const ask = (title: string, body: string, yes: string, go: () => void) => { if (Platform.OS === 'web') { if (window.confirm(`${title}\n${body}`)) go(); } else Alert.alert(title, body, [{ text: 'Cancel', style: 'cancel' }, { text: yes, style: 'destructive', onPress: go }]); };
export function Azans() {
  const c = useClock(), lib = c.lib!, s = c.st!, j = s.job, [name, setName] = useState(''), [url, setUrl] = useState(''), [fajr, setFajr] = useState(false), [sending, setSending] = useState<number | null>(null);
  const waiting = (title: string) => c.queue.some(q => q.title === title) || (j.busy && j.title === title);
  const send = () => c.run(async () => { const f = await pickMp3(); if (!f) return; if (c.current?.demo) throw Error("The demo clock can't take files."); const t = name.trim() || f.name.replace(/\.mp3$/i, ''); setSending(0); try { await c.upload(`library/upload?title=${encodeURIComponent(t)}&fajr=${fajr ? 1 : 0}`, f, setSending); setName(''); c.say(`Sent ${t}`); } finally { setSending(null); } });
  return <Page>
    {j.busy || c.queue.length || sending !== null ? <Group style={{ padding: 16, marginTop: 14 }}><T bold>{sending !== null ? 'Sending to the clock' : j.title || 'Recording'}</T><T dim size={15}>{sending !== null ? 'Keep the app open' : (j.busy && j.msg) || 'Starting'}{c.queue.length ? `, ${c.queue.length} waiting` : ''}</T><Bar part={sending ?? j.pct / 100} /></Group> : null}
    <H>On your clock</H>
    {lib.library.length ? <Group>{lib.library.map((a, i) => { const on = s.playing.state === 'test' && s.playing.title === a.title; return <Row key={a.file} first={!i} title={a.title} sub={[len(a.secs), mb(a.size), a.fajr && 'for Fajr', a.sd && 'on the card'].filter(Boolean).join(', ')} right={<><IconButton name={on ? 'stop' : 'play'} fill label={`${on ? 'Stop' : 'Play'} ${a.title}`} onPress={() => c.run(async () => { await (on ? c.api('stop', {}) : c.api('play', { file: a.file, vol: 60 })); await c.refresh(); })} /><IconButton name="del" label={`Delete ${a.title}`} color={C.mute} onPress={() => ask('Delete this azan?', `“${a.title}” will be removed from the clock.`, 'Delete', () => c.run(async () => { await c.api('library/delete', { file: a.file }); await c.reloadLib(); }))} /></>} />; })}</Group> : <Group style={{ padding: 16 }}><T>No recordings yet, so the clock plays a soft chime. Pick one below.</T></Group>}
    <T dim size={15} style={{ marginTop: 12 }}>{mb(s.storage.free)} free {s.storage.sd ? 'on the microSD card' : 'in the clock'}</T>
    <H>Get an azan</H>
    <Group>{lib.catalog.map((q, i) => { const w = waiting(q.title); return <Row key={q.url} first={!i} title={q.title} sub={[len(q.secs), mb(q.size), q.fajr && 'for Fajr'].filter(Boolean).join(', ')} right={q.have ? <View accessible accessibilityLabel="On your clock" style={{ width: 44, alignItems: 'center' }}><Icon name="tick" color={C.ok} /></View> : <View style={{ opacity: w ? 0.35 : 1 }}><IconButton name="down" label={`Download ${q.title}`} onPress={() => { if (!w) c.download({ url: q.url, title: q.title, fajr: q.fajr }); }} /></View>} />; })}</Group>
    <T dim size={15} style={{ marginTop: 12 }}>These come from a public collection on GitHub. The recordings belong to their muezzins and are for listening at home.</T>
    <H>Add your own</H>
    <Group style={{ paddingBottom: 16 }}><View style={{ paddingHorizontal: 16 }}><Field title="Name" value={name} onChangeText={setName} maxLength={60} placeholder="Azan Madinah" /><Field title="Link to an MP3 file" value={url} onChangeText={setUrl} placeholder="https://" autoCapitalize="none" autoCorrect={false} keyboardType="url" /></View>
      <Switch first title="This is a Fajr azan" sub="It has the extra line, so it only plays at Fajr" value={fajr} onChange={setFajr} />
      <View style={{ paddingHorizontal: 16, gap: 10 }}><Button title="Download the link" onPress={() => { if (!name.trim() || !/^https?:\/\/\S+$/.test(url.trim())) return c.say('Give it a name and a full link', true); c.download({ url: url.trim(), title: name.trim(), fajr }); setName(''); setUrl(''); }} /><Button title="Choose an MP3 on this phone" onPress={send} disabled={sending !== null} /></View></Group>
  </Page>;
}
