// Used only by the preview and the tests in a browser
import type { Picked } from './types';
type Progress = (part: number) => void;
export const pickMp3 = () => new Promise<Picked | null>(ok => { const i = document.createElement('input'); i.type = 'file'; i.id = 'pick'; i.accept = 'audio/mpeg'; i.style.display = 'none'; document.body.append(i); i.onchange = () => { const f = i.files?.[0]; i.remove(); ok(f ? { name: f.name, ref: f } : null); }; i.click(); });
export const sendFile = (url: string, p: Picked, headers: Record<string, string>, on?: Progress) => new Promise<{ status: number; body: string }>((ok, no) => { const x = new XMLHttpRequest(); x.open('POST', url); for (const k in headers) x.setRequestHeader(k, headers[k]); x.upload.onprogress = e => on?.(e.loaded / e.total); x.onload = () => ok({ status: x.status, body: x.responseText }); x.onerror = () => no(Error('cut off')); x.send(p.ref as Blob); });
export async function fetchFile(url: string, headers: Record<string, string>, _size: number, on?: Progress): Promise<Picked> { const r = await fetch(url, { headers }); if (!r.ok) throw Error('status code ' + r.status); on?.(1); return { name: 'azan-clock-update.bin', ref: await r.blob() }; }
export const fileSize = (p: Picked) => (p.ref as Blob).size;
export function dropFile(_: Picked) {}
export const myAddress = async (): Promise<string | null> => null;
