import { Linking, Platform } from 'react-native';
import Purchases, { type PurchasesPackage } from 'react-native-purchases';
import { ENTITLEMENT, REVENUECAT_ANDROID, REVENUECAT_IOS } from './config';
export type Offer = { id: string; title: string; price: string; period: string; ref: unknown };
let ready = false;
function start() { const apiKey = Platform.OS === 'ios' ? REVENUECAT_IOS : REVENUECAT_ANDROID; if (!apiKey) return false; if (!ready) { Purchases.configure({ apiKey }); ready = true; } return true; }
const PERIOD: Record<string, string> = { P1W: 'week', P1M: 'month', P3M: '3 months', P6M: '6 months', P1Y: 'year' };
export async function subscribed() { return start() && !!(await Purchases.getCustomerInfo()).entitlements.active[ENTITLEMENT]; }
export async function customer() { return start() ? Purchases.getAppUserID() : ''; }
export async function offers(): Promise<Offer[]> {
  if (!start()) return [];
  const all = (await Purchases.getOfferings()).current?.availablePackages ?? [];
  return all.map((p: PurchasesPackage) => ({ id: p.identifier, title: p.product.title, price: p.product.priceString, period: PERIOD[p.product.subscriptionPeriod ?? ''] ?? '', ref: p }));
}
export async function buy(o: Offer) {
  try { return !!(await Purchases.purchasePackage(o.ref as PurchasesPackage)).customerInfo.entitlements.active[ENTITLEMENT]; }
  catch (e) { if ((e as { userCancelled?: boolean }).userCancelled) return false; throw Error((e as Error).message || "The purchase didn't go through."); }
}
export async function restore() { if (!start()) return false; return !!(await Purchases.restorePurchases()).entitlements.active[ENTITLEMENT]; }
export const manage = () => Linking.openURL(Platform.OS === 'ios' ? 'https://apps.apple.com/account/subscriptions' : 'https://play.google.com/store/account/subscriptions');
