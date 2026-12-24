export type Azan = { file: string; title: string; fajr: boolean; sd: boolean; secs: number; size: number };
export type CatalogItem = { title: string; url: string; secs: number; size: number; fajr: boolean; have: boolean };
export type Library = { library: Azan[]; used: string[]; catalog: CatalogItem[] };
export type Method = { id: string; name: string; fajr: number; isha: number; ishaMin: number };
export type PrayerSet = { on: boolean; azan: string; vol: number; pre: number };
export type AlarmSet = { on: boolean; ramadan: boolean; mode: number; hh: number; mm: number; before: number; days: number; vol: number; sound: string; label: string };
export type Settings = {
  located: boolean; city: string; country: string; tz: string; tzname: string; lat: number; lon: number; method: string; hanafi: boolean; highLat: number;
  fajrAngle: number; ishaAngle: number; ishaMin: number; hijriAdj: number; fade: boolean; level: boolean; dawn: boolean; dawnMin: number; azanLight: boolean; snooze: number;
  h24: boolean; nightAuto: boolean; brightDay: number; brightNight: number; nightFrom: number; nightTo: number; host: string; adj: number[]; prayers: PrayerSet[]; alarms: AlarmSet[];
};
export type State = {
  version: string; now: number; timeOk: boolean; date: string; hijri?: { y: number; m: number; d: number; name: string }; times?: number[]; next?: { i: number; t: number }; qibla?: number;
  playing: { state: 'idle' | 'azan' | 'alarm' | 'notice' | 'test'; which: number; title: string; pos: number; snoozeUntil: number };
  job: { busy: boolean; ok: boolean; pct: number; done: number; title: string; msg: string }; storage: { sd: boolean; free: number; total: number }; lamp: number;
  update: { busy: boolean; ok: boolean; pct: number; msg: string }; wifi: { mode: 'off' | 'joining' | 'sta' | 'ap'; ssid: string; ip: string; rssi: number; host: string };
};
export type Phone = { id: string; name: string; me: boolean };
export type Hello = { clock: 'azan'; api: number; id: string; version: string };
export type Net = { ssid: string; rssi: number; lock: boolean };
export type SavedClock = { id: string; me: string; key: string; ip: string; host: string; name: string; demo?: boolean };
export type Release = { version: string; tier: 'free' | 'plus'; from?: string; notes: string; size: number };
export type Picked = { name: string; ref: unknown };
