import { File, Paths } from 'expo-file-system';
import * as Network from 'expo-network';
import type { Picked } from './types';
type Progress = (part: number) => void;

export async function pickMp3(): Promise<Picked | null> {
  const r = await File.pickFileAsync({ mimeTypes: ['audio/mpeg', 'audio/mp3'] });
  return r.canceled ? null : { name: r.result.name, ref: r.result };
}
// Streams the file, so a large one never has to fit in memory
export async function sendFile(url: string, p: Picked, headers: Record<string, string>, on?: Progress) {
  const r = await (p.ref as File).upload(url, { httpMethod: 'POST', headers: { 'Content-Type': 'application/octet-stream', ...headers }, sessionType: 'foreground', onProgress: e => on?.(e.totalBytes > 0 ? e.bytesSent / e.totalBytes : 0) });
  return { status: r.status, body: r.body };
}
export async function fetchFile(url: string, headers: Record<string, string>, size: number, on?: Progress): Promise<Picked> {
  const to = new File(Paths.cache, 'azan-clock-update.bin');
  const f = await File.downloadFileAsync(url, to, { headers, idempotent: true, onProgress: e => on?.(e.bytesWritten / (e.totalBytes > 0 ? e.totalBytes : size || 1)) });
  return { name: 'azan-clock-update.bin', ref: f };
}
export const fileSize = (p: Picked) => (p.ref as File).size;
export function dropFile(p: Picked) { try { (p.ref as File).delete(); } catch {} }
export async function myAddress() { try { return await Network.getIpAddressAsync(); } catch { return null; } }
