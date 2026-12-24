# Azan clock software, version 1.1.0

Software for the Mihrab azan clock. It runs on the Waveshare ESP32-S3-Touch-LCD-4.3C board, works out prayer times on the clock itself, plays azans, and is set up from the Azan Clock app or any phone's browser on the same Wi-Fi.

**What has been checked:** the software runs in Espressif's chip emulator and in tests on a PC. It has not yet run on a real board, so the screen, touch, sound, Wi-Fi, microSD slot and lamp outputs still need a try on the table before you close the clock.

## Load it onto the board

You need a computer with Chrome or Edge, and a USB-C cable that carries data.

1. Plug the board into the computer.
2. Hold BOOT, tap RESET, then let go of BOOT.
3. Open https://espressif.github.io/esptool-js/ and press Connect under Program. Pick the board from the list.
4. Set Flash Address to `0x0`, choose `azan-clock-1.1.0.bin` and press Program.
5. When it finishes, tap RESET. The clock starts by itself.

Loading this file at `0x0` again keeps your recordings but clears the settings. With Python instead: `pip install esptool`, then `esptool --chip esp32s3 write-flash 0x0 azan-clock-1.1.0.bin`.

## First start

1. The screen shows a code. Point your phone's camera at it to join the clock's own Wi-Fi, "Azan-Clock-" and four characters.
2. Open the Azan Clock app, or http://192.168.4.1 in your browser, and type the six digits from the clock's screen.
3. Choose your home Wi-Fi, then put your phone back on it.
4. Choose your city and check the calculation method against your mosque. "Move the time" shifts any prayer by minutes.
5. Under Azans, download the ones you like, or add your own MP3 from a link or from your phone.

To pair another phone later, open Settings, then Phone setup, on the clock. Each code pairs one phone.

## Every day

- **Golden tip, short press:** stops an azan, snoozes an alarm, or switches the lamp (soft, bright, off).
- **Golden tip, held:** stops an alarm for good, or cancels a snooze.
- **Dawn light:** screen and lamp brighten slowly before Fajr.
- **Suhoor:** set an alarm to "Before Fajr" and "Only in Ramadan".
- **Without internet:** prayer times, alarms and saved azans keep working. The coin cell keeps the time through a power cut, but nothing sounds while the power is off.

## Updates

The app finds new versions and sends them to the clock. You can also open the clock's web page and choose a signed `azan-clock-update.bin` under Setup, Software. The clock refuses files that aren't signed with your key, files older than what it has, and any update in the last five minutes before an azan. If new software can't start, the clock goes back to the old one.

`tools/make_update.mjs` signs updates. Its first lines say how.

## Wiring

| From | To |
|---|---|
| Both lamp strips, plus | 5V |
| Front strip, minus | DO0 |
| Back strip, minus | DO1 |
| Tip switch, COM and NO | DI0 and GND |
| Speaker | speaker socket |
| DI COM, VIN | leave empty |

Go by the names printed on the board. Leave its battery switch off.

Use 5 V strip with 60 LEDs per meter and 5 W per meter or less. Each piece then draws under 200 mA, and each lamp output is rated 450 mA. The board's 5V terminals have no fuse, so check the lamp wires for shorts before you plug in.

## Good to know

- Prayer times matched the widely used "adhan" library to within one minute in 240,000 comparisons. Your mosque's timetable comes first.
- The Hijri date follows the Umm al-Qura calendar. "Move the Hijri date" shifts it for local moon sighting.
- Morocco's clock change for Ramadan isn't automatic. Neither is any time-zone law that changes after this version.
- A microSD card must be 32 GB or smaller (FAT32). It is read when the clock starts, so put it in before you plug the clock in.
- The clock holds about 10 MB of recordings by itself, or up to 40 recordings with a card.
- Only paired phones can see or change anything. To give the clock away, use Settings, Software, Reset on its screen.
- The clock is not a safety device. Keep a second alarm for anything you must not miss.

## Build it yourself

With ESP-IDF 5.5: `idf.py set-target esp32s3 && idf.py build flash`.

- `components/core` is the clock's brain: prayer times, schedule, azan library, MP3 player, web answers. Plain C that also runs on a PC.
- `components/ui` is the screen. `main` is the board and the network. `web` is the phone page.
- `web/page.html` is the clock's web page. After changing it or the app's `link.ts`, run `node web/build.mjs`.
- `host` runs the same software on a PC. In `host`, with `IDF_PATH` set: `make run`, then open http://localhost:8080
- `host/test` holds the tests. `../check` runs them all.
- `tools` makes the pictures, the city list and the Hijri table, and signs updates.

## Credits

- LVGL 9.2.2, MIT licence. Espressif mdns, Apache 2.0. ESP-IDF, Apache 2.0.
- minimp3, public domain (CC0), changed here to use less stack memory.
- Fonts: Noto Kufi Arabic and Aref Ruqaa, SIL Open Font License 1.1 (see `licenses`).
- City list: GeoNames, CC BY 4.0. Time zones: IANA tz database. Search for smaller places: Open-Meteo.
- Azans listed for download come from the public collection github.com/abodehq/Athan-MP3. They belong to their muezzins, are not part of this software, and are for listening at home.
- Encryption: mbedTLS (Apache 2.0) on the clock, noble by Paul Miller (MIT) in the app and web page.
- `host/test/Athan test.mp3` is a recording by Aaqib Azeez, CC BY-SA 4.0, shortened to mono. It is used only for tests.
