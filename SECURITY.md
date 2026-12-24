# Security

**Report a problem:** use "Report a vulnerability" on this repo's Security tab, or write to the support address in the app store listing. Please allow time for a fix before you publish details.

**Support period:** _to be filled in by the seller: how many years each clock gets free security updates_.

## How the clock protects itself

- **No shared passwords.** Each clock makes its own setup Wi-Fi password and its own identity.
- **Pairing needs the clock's screen.** The six-digit code goes through SPAKE2 (RFC 9382), so someone listening on the Wi-Fi learns nothing from it. A code pairs one phone, and five tries lock pairing for a minute.
- **Sealed messages.** After pairing, every request and answer is encrypted and signed with AES-256-GCM under a key made for that session, and numbered so it can't be replayed. The Wi-Fi password, city and settings never cross the network readable.
- **Signed updates.** The clock installs only software signed with the maker's private key (ECDSA P-256 over SHA-256), refuses older versions, checks the signature before it writes anything, and goes back to the old version if the new one can't start.
- **Little to attack.** Strangers on the network can only ask "which clock are you", start pairing, or be refused. The clock opens no connection from the internet to itself.
- **Checked input.** Every setting is limited to sane values. Tests feed damaged settings, messages and recordings to the code with memory checks turned on.
- **Reset.** Settings, Software, Reset on the clock forgets the Wi-Fi, phones and settings before it changes hands.
- **The app** keeps its keys in the phone's keychain, uses the camera only for the pairing code, and has no ads, tracking or account.

## Known limits

- MP3 files and update files travel unencrypted over the home Wi-Fi. A one-time pass from the sealed link lets each one in, and updates are signed.
- The clock's own web page arrives over plain HTTP, so someone who already controls the home network could alter that page. The app doesn't have this weakness.
- Someone who opens the case can read the clock's memory, including the home Wi-Fi password. For clocks you sell, consider turning on ESP32-S3 flash encryption and Secure Boot at the factory. Both are permanent, so test them on a spare board first.
- An update file works on every clock, so a subscriber could pass one on.
