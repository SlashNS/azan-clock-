import { CameraView, useCameraPermissions } from 'expo-camera';
import { useRef } from 'react';
import { Linking, View } from 'react-native';
import { Button, T } from './ui';
export function Scan({ onText }: { onText: (t: string) => void }) {
  const [p, ask] = useCameraPermissions(), done = useRef(''); if (!p) return <View style={{ height: 300 }} />;
  if (!p.granted) return <View style={{ paddingVertical: 20 }}><T>The camera is only used to read the code on your clock's screen.</T><Button kind="gold" title={p.canAskAgain ? 'Continue' : 'Open Settings'} style={{ marginTop: 14 }} onPress={() => (p.canAskAgain ? ask() : Linking.openSettings())} /></View>;
  return <View style={{ height: 340, borderRadius: 18, overflow: 'hidden' }}><CameraView style={{ flex: 1 }} facing="back" barcodeScannerSettings={{ barcodeTypes: ['qr'] }} onBarcodeScanned={e => { if (e.data !== done.current) { done.current = e.data; onText(e.data); } }} /></View>;
}
