// The few things that are yours to fill in. See PUBLISHING.md.
export const UPDATE_SERVER: string = process.env.EXPO_PUBLIC_TEST_UPDATES || '';   // between the last quotes: address of your update server, for example https://azan-updates.yourname.workers.dev
export const REVENUECAT_IOS = '';           // RevenueCat public key for the App Store app (starts with appl_)
export const REVENUECAT_ANDROID = '';       // the same for Google Play (starts with goog_)
export const ENTITLEMENT = 'plus';          // the name of the subscription's entitlement in RevenueCat
export const PRIVACY_URL = '';              // your privacy policy, needed by both stores
export const TERMS_URL = 'https://www.apple.com/legal/internet-services/itunes/dev/stdeula/';
export const TEST_HOST = process.env.EXPO_PUBLIC_TEST_HOST || '';   // tests only
