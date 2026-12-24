const mem: Record<string, string> = {};
export const load = async (k: string) => { try { return localStorage.getItem(k) ?? mem[k] ?? null; } catch { return mem[k] ?? null; } };
export const save = async (k: string, v: string) => { mem[k] = v; try { localStorage.setItem(k, v); } catch {} };
