# From this code to the App Store

You need a computer for steps 2 to 4. The names in `code` go into `app/src/config.ts` or `app/app.json`.

## 1. Accounts

- **Apple Developer Program**, for the App Store. A business account needs a D-U-N-S number, so start early.
- **Google Play Console**, if you want Android too.
- **Expo** (expo.dev) builds the app in the cloud, so you don't need a Mac.
- **RevenueCat** handles subscriptions for both stores.
- **Cloudflare** runs the small update server.

## 2. Update server

1. On GitHub make a fine-grained token that can read **Contents** of the updates repo only.
2. In RevenueCat, copy the project's **secret** API key.
3. In `server`: `npx wrangler@4 login`, `npm run deploy`, `npx wrangler@4 secret put GITHUB_TOKEN`, `npx wrangler@4 secret put REVENUECAT_KEY`.
4. Put the address it prints in `UPDATE_SERVER`.

## 3. Subscription

1. In App Store Connect create the app with the bundle ID from `app.json` (`com.slashns.azanclock`; change it now if you want another, because it can't change later). Under Subscriptions, make a group and your monthly and yearly plans with prices.
2. In RevenueCat add the app and the plans, make an entitlement named `plus`, and put the plans in the default offering.
3. Put the **public** keys in `REVENUECAT_IOS` and `REVENUECAT_ANDROID`.

## 4. Build and test

```
cd app
npm install -g eas-cli
eas login
eas init
eas build --platform ios --profile production
eas submit --platform ios
```

The build arrives in TestFlight. Go through `TESTING.md` on your own phone, then submit it for review.

## 5. What App Review needs

- **Privacy policy** at a public web address. Start from `PRIVACY.md`, and put the address in `PRIVACY_URL` and in the listing.
- **App Privacy answers:** Purchases, not linked to the person, for app functionality. No tracking. If you add anything, update this and `privacyManifests` in `app.json`.
- **Encryption question:** the app uses standard encryption beyond what iOS provides (AES-256 and P-256 between phone and clock). Answer yes and follow Apple's questions. This can need a yearly report to the US government, so check with someone who knows export rules.
- **Review notes:** "This app controls the Mihrab azan clock over the local network. Tap *Try it without a clock* on the first screen for a complete demo." Attach a video, filmed with another camera, of a phone pairing with and controlling the real clock.
- **Subscription:** submit the plans together with the app, with a screenshot of the Azan Clock Plus screen. Apple expects a subscription to give ongoing value, so have the first paid update ready and a real plan for more.
- **Screenshots** for 6.9-inch iPhones. The demo clock is handy for these.
- **Name:** check that "Azan Clock" is still free in both stores.
