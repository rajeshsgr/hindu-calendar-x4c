# Hindu calendar for the Xteink X4 Classic (v0.3)

**Only for the X4 Classic (X4C).** Do not install it on an X3, X4 or X4 Pro.
**Back up the original 16 MB firmware first.** Installing this replaces the e-reader software.

![Calendar pages](docs/screens.png)

## Buttons
- Side buttons: previous or next day (month on the Month page)
- Bottom left/right: change page
- Confirm or Power: back to today
- Hold Back for 2 seconds: setup (Wi-Fi, city, calendar style)

## How it works
- Calculates the panchang on the device for any city, so it works without internet.
- Redraws just after midnight, then sleeps. Uses Wi-Fi about once a week to correct the clock.
- Setup guesses the city with FreeIPAPI and searches cities with Open-Meteo (free for non-commercial use).
- The home Wi-Fi password is stored unencrypted on the device.

## Known limits
- Festival rules are simplified. Check dates against a trusted panchang, especially Holi, Holika Dahan and Janmashtami.
- Regional solar dates can differ by a day from printed calendars.
- Setup can stay on "Finding your city" if the phone leaves the calendar's Wi-Fi.

## Install (Mac)
Needs esptool in `~/xteink` and the 16 MB backup at `~/Desktop/xteink-backup.bin`. Connect the reader, then run
`bash installer/install.sh`. `installer/restore.sh` puts the original software back.
**Never upload the backup.** It can contain your Wi-Fi password.

## Build and test
`pio run` builds it. `test/check.py` compares the engine with Swiss Ephemeris (build `test/engine.cpp` to `/tmp/eng` first).
`tools/gen_assets.py` remakes the fonts and expects the two Noto font packages unpacked in `/tmp/f`.
`test/check_ekadashi.py` checks Ekadashi days (build `test/ekadashi.cpp` to `/tmp/ek` first).
Third-party licenses are in `licenses/`.
