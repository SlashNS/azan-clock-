import type { Release } from './types';
export const num = (v: string) => v.split('.').reduce((a, x) => a * 256 + (+x || 0), 0);
export const newer = (a: string, b: string) => num(a) > num(b);
// Free: for everyone, or a fix for something this clock already has
export const isFree = (r: Release, has: string) => r.tier === 'free' || (!!r.from && !newer(r.from, has));
// Subscribers get the newest. Others get the newest free one first, and only then see what a subscription would add.
export function choose(all: Release[], has: string, paid: boolean): Release | null {
  const fresh = all.filter(r => newer(r.version, has)).sort((a, b) => num(b.version) - num(a.version)); return (paid ? fresh[0] : fresh.find(r => isFree(r, has)) ?? fresh[0]) ?? null;
}
