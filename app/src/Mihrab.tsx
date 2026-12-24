// The mihrab at the top of Today. Its sky follows the real one, and the sun or moon walks along the arch from one prayer to the next.
import React from 'react';
import { View } from 'react-native';
import Svg, { Circle, ClipPath, Defs, G, LinearGradient, Path, Rect, Stop } from 'react-native-svg';
import { C } from './theme';
const W = 360, HH = 330, L = 34, RR = 326, TOP = 22, SPRING = 150;
const ARCH = `M${L} ${HH}V${SPRING}C${L} 92 84 74 120 58C150 45 168 40 180 ${TOP}C192 40 210 45 240 58C276 74 ${RR} 92 ${RR} ${SPRING}V${HH}`;
type Pt = [number, number]; const CURVES: Pt[][] = [[[L, SPRING], [L, 92], [84, 74], [120, 58]], [[120, 58], [150, 45], [168, 40], [180, TOP]], [[180, TOP], [192, 40], [210, 45], [240, 58]], [[240, 58], [276, 74], [RR, 92], [RR, SPRING]]];
const PTS: Pt[] = [[L, HH - 30], ...CURVES.flatMap(c => Array.from({ length: 24 }, (_, i): Pt => { const t = i / 24, u = 1 - t; return [0, 1].map(k => u * u * u * c[0][k] + 3 * u * u * t * c[1][k] + 3 * u * t * t * c[2][k] + t * t * t * c[3][k]) as Pt; })), [RR, SPRING], [RR, HH - 30]];
const LEN = PTS.slice(1).map((p, i) => Math.hypot(p[0] - PTS[i][0], p[1] - PTS[i][1])), SUM = LEN.reduce((a, b) => a + b, 0);
function along(f: number): Pt { let d = Math.max(0, Math.min(1, f)) * SUM; for (let i = 0; i < LEN.length; i++) { if (d <= LEN[i]) { const t = LEN[i] ? d / LEN[i] : 0; return [PTS[i][0] + (PTS[i + 1][0] - PTS[i][0]) * t, PTS[i][1] + (PTS[i + 1][1] - PTS[i][1]) * t]; } d -= LEN[i]; } return PTS[PTS.length - 1]; }
const SKY = { night: ['#0A1731', '#1D3767'], dawn: ['#1C3565', '#A8694F'], day: ['#1C4F7F', '#3E7FA8'], late: ['#23507C', '#8F7347'], dusk: ['#2A2A58', '#B3603F'] };
export type Sky = keyof typeof SKY;
export function skyAt(now: number, t?: number[]): Sky { if (!t) return 'night'; return now < t[0] || now >= t[5] ? 'night' : now < t[1] + 1500 ? 'dawn' : now < t[3] ? 'day' : now < t[4] - 1500 ? 'late' : 'dusk'; }
const star = (x: number, y: number, r: number) => Array.from({ length: 16 }, (_, i) => { const a = (i * Math.PI) / 8, q = i % 2 ? r * 0.765 : r; return `${i ? 'L' : 'M'}${(x + q * Math.cos(a)).toFixed(1)} ${(y + q * Math.sin(a)).toFixed(1)}`; }).join('') + 'Z';
const LATTICE = Array.from({ length: 6 }, (_, r) => Array.from({ length: 9 }, (_, c) => star(c * 45, r * 45, 24.350)).join('')).join('');  // eight-pointed stars, tip to tip
export function Mihrab({ sky, part, children }: { sky: Sky; part: number; children: React.ReactNode }) {
  const [x, y] = along(part), sun = sky !== 'night';
  return <View style={{ marginHorizontal: -18 }}><View style={{ width: '100%', maxWidth: 460, alignSelf: 'center', aspectRatio: W / HH }}>
    <Svg width="100%" height="100%" viewBox={`0 0 ${W} ${HH}`} style={{ position: 'absolute' }}>
      <Defs><LinearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><Stop offset="0" stopColor={SKY[sky][0]} /><Stop offset="1" stopColor={SKY[sky][1]} /></LinearGradient><LinearGradient id="fade" x1="0" y1="0" x2="0" y2="1"><Stop offset="0.45" stopColor={C.night} stopOpacity="0" /><Stop offset="0.8" stopColor={C.night} stopOpacity="1" /></LinearGradient><ClipPath id="all"><Rect width={W} height={HH} /></ClipPath></Defs>
      <G clipPath="url(#all)"><Path d={LATTICE} stroke={C.gold} strokeOpacity={0.28} strokeWidth={1} fill="none" /><Rect width={W} height={HH} fill="url(#fade)" /></G>
      <Path d={ARCH + 'Z'} fill="url(#sky)" /><Path d={ARCH + 'Z'} stroke={C.gold} strokeWidth={2} fill="none" />
      <Circle cx={x} cy={y} r={15} fill={sun ? '#FFE3A0' : C.ivory} opacity={0.2} /><Circle cx={x} cy={y} r={8} fill={sun ? '#FFDf8f' : C.ivory} />{sun ? null : <Circle cx={x + 3.5} cy={y - 2} r={6.5} fill="#1D3767" />}
    </Svg><View style={{ flex: 1, alignItems: 'center', justifyContent: 'flex-end', paddingBottom: '7%', paddingHorizontal: '14%' }}>{children}</View></View></View>;
}
