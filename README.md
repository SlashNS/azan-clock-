# Azan Clock

Software for the Mihrab azan clock: the clock itself, the phone app that pairs with it, and the server that hands out updates.

| Folder | What it is |
|---|---|
| [`clock`](clock) | Software for the clock (ESP32-S3), its touchscreen and its built-in web page |
| [`app`](app) | The phone app for iPhone and Android |
| [`server`](server) | Checks subscriptions and hands out clock updates |

## Test it

```
npm install                 turns on the commit hook
./check                     about two minutes
./check --all               also builds the clock's real software and runs it in Espressif's chip emulator
```

You need Linux or macOS with Node 22, a C compiler, zlib, Chrome (or `npx playwright install chromium`), and `IDF_PATH` pointing to [ESP-IDF 5.5.7](https://docs.espressif.com/projects/esp-idf/en/v5.5.7/esp32s3/get-started/). `--all` also needs `QEMU` pointing to `qemu-system-xtensa` from [Espressif's release 20261109](https://github.com/espressif/qemu/releases/tag/esp-develop-9.2.2-20261109) or newer. The older one that comes with ESP-IDF 5.5.7 crashes with this software.

`./check` runs before every commit and a failure stops the commit. GitHub runs `./check --all` on every push. To stop untested code from being merged, open the repo's Settings, then Rules, and require the **check** job on `main`.

**What the tests cover:** 240,000 prayer times against the "adhan" library, a simulated year of azans and alarms, damaged settings and recordings, attacks on pairing, messages and updates, the subscription check, every screen of the clock, its web page, and the app in a browser. In the emulator the real clock software pairs, plays, rings, loses power and updates itself.

**What they don't cover yet:** a real clock and a real phone. Before you sell anything, go through the list in [`TESTING.md`](TESTING.md).

## Make a release

1. Change the version in `clock/components/core/app.h` and `clock/CMakeLists.txt`, and run `./check --all`.
2. Sign it: `node clock/tools/make_update.mjs sign YOUR-KEY.pem clock/build/release/azan_clock.bin out plus "What's new"`. Instead of `plus` you can say `free`, for everyone.
3. Install `out/azan-clock-update.bin` on your own clock first, through its web page.
4. In the private updates repo, make a new release and attach both files from `out`. The app offers it to customers within minutes.

**Security fixes stay free.** The app promises this, so when you fix something serious, release it twice: once for the last free version (for example 1.1.2, `free`), and once for the newest paid version (for example 1.2.1, `fix:1.2.0`). Clocks that already have 1.2.0 then get the fix even if their owner stopped paying.

The signing key never goes in this repo or on GitHub.

## Security

See [`SECURITY.md`](SECURITY.md) for how the clock protects itself and how to report a problem. For the stores, subscriptions and the server, see [`PUBLISHING.md`](PUBLISHING.md).

Copyright, all rights reserved. Parts by others keep their own licences, listed in [`clock/README.md`](clock/README.md#credits) and in the app's `package.json`.
