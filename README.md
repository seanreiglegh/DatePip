# DatePip

[![Build firmware](https://github.com/seanreiglegh/DatePip/actions/workflows/build.yml/badge.svg)](https://github.com/seanreiglegh/DatePip/actions/workflows/build.yml) · Website: https://datepip.com · Source: https://github.com/seanreiglegh/DatePip

Revision: 4.3.5  ·  Firmware 4.3.5  ·  2026-12-21

A touchscreen date label printer. Tap **TODAY** to print today's date, tap one of the two **+N days** buttons to print a use-by label, or tap **PICK DATE** to choose any number of days (0–90) with − and +. Labels print on a Phomemo M110 over Bluetooth LE, on 40 × 30 mm labels.

| Label | Content |
|---|---|
| Today | Weekday / `Dec 18, 2026` |
| Use-by | `Fri Dec 18` / inverted **USE BY** band / big use-by date / `+N days` |

`labels_preview.png` is the actual firmware output, rendered from the 1-bit bitmap that is sent to the printer.

## How the date is set

- **Source:** the time comes from internet time servers (NTP) over Wi-Fi. The firmware asks `pool.ntp.org`, `time.google.com` and `time.cloudflare.com`, then rechecks every 3 hours (the Arduino-ESP32 core's default).
- **Time zone:** your time zone and daylight-saving rules come from the POSIX time-zone string set in the setup portal. The default is US Pacific, `PST8PDT,M3.2.0,M11.1.0`, so the date changes at local midnight and DST is handled automatically.
- **Before the clock is set:** the print buttons stay grey and show *Waiting for time*, so a label can't print with a wrong date.
- **No backup clock:** neither board has a battery-backed clock. After a power cut, the device needs Wi-Fi again before it can print. If your Wi-Fi is unreliable, a DS3231 clock module could be added on the Freenove's I2C connector, but this firmware doesn't support one yet.

## Hardware

The board is chosen automatically from the chip you compile for. ESP32-S3 builds use the Freenove; plain ESP32 builds use the CYD.

| Item | Notes |
|---|---|
| **Freenove FNK0104B** (default) | ESP32-S3, 2.8" 240×320 IPS, capacitive touch, 16 MB flash, 8 MB PSRAM. On Amazon it's listed as "Freenove ESP32 Display ESP32-S3 CYD 2.8 Inch 240x320 IPS Touch Screen". |
| ESP32-2432S028R CYD (alternative) | Still supported. Its resistive touch needs calibrating. |
| Phomemo M110 | 40 × 30 mm die-cut gap labels. |
| USB power supply, 2 ports | One port for the display board, one to keep the M110 charged. |

No wiring is needed.

## Build and flash

### Easiest: from the browser
Open https://datepip.com/#flash in Chrome or Edge on a computer. To update and keep your settings, leave **Erase device** unticked.

### Option A: prebuilt binary (Freenove)
**First install.** `firmware/datepip-fnk0104b-4.3.5.factory.bin` contains everything. Flash it at `0x0`. This clears any saved Wi-Fi, printer and settings:
```
esptool.py --chip esp32s3 write_flash 0x0 datepip-fnk0104b-4.3.5.factory.bin
```
**Update.** To keep your settings, flash only the application, at `0x10000`:
```
esptool.py --chip esp32s3 write_flash 0x10000 datepip-fnk0104b-4.3.5.update.bin
```
If the port doesn't appear, hold **BOOT**, tap **RESET**, then release **BOOT**. For a CYD, use the `datepip-cyd` files with `--chip esp32`.

### Option B: PlatformIO
```
pio run -e fnk0104b -t upload && pio device monitor
```
Use `-e cyd` for the CYD. Both builds were compile-checked on Arduino-ESP32 core 4.0.0. The Freenove build is 1.41 MB of a 3 MB app partition, and neither build has warnings in the project files.

### Option C: Arduino IDE 2.x
1. Boards Manager: install **esp32 by Espressif Systems** (3.3 or newer).
2. Library Manager: install **LovyanGFX** and **NimBLE-Arduino** (2.x).
3. Open `DatePip/DatePip.ino`.
4. Freenove settings:
   - Board **ESP32S3 Dev Module**
   - USB CDC On Boot **Enabled**
   - Flash Size **16MB (128Mb)**
   - PSRAM **OPI PSRAM**
   - Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**
5. CYD settings: Board **ESP32 Dev Module**, Partition Scheme **Huge APP (3MB No OTA/1MB SPIFFS)**.

The default 1.2 MB app partition is too small on both boards.

## First boot

1. **Wi-Fi setup.** The screen shows a QR code, a network name (`DatePip-XXXX`) and an 8-digit password. Scan the code or join the network, open `192.168.4.1`, enter your Wi-Fi and time zone, then save. The device restarts. A CYD first asks you to calibrate the touchscreen.
2. **Printer.** Turn on the M110. **Close the Phomemo app on your phone first**, because the printer accepts only one Bluetooth connection at a time. DatePip finds a device whose name looks like a Phomemo printer, sends it a status query (`1F 11 08`), and saves it only if it answers like a Phomemo printer (a reply starting `1A`). The header then shows **Printer ready**. If your printer isn't found automatically, use **Setup → Choose printer** and tap it in the list.

## Using it

- **TODAY**: prints today's weekday and date.
- **PICK DATE**: − / + screen for 0–90 days (hold a button to repeat). 0 prints a today label, 1–90 a use-by label. The value is kept until restart.
- **+3 / +5 days**: prints a use-by label. Change the two values in the setup portal.
- **SETUP**: darkness (1–15), test print, Choose printer (the list scrolls through up to 20 devices with ▲ / ▼), Wi-Fi setup, restart (Calibrate on a CYD), and flip screen 180°.
- **Printed** appears only when the printer reports the page complete (`1A 0F 0C`). Otherwise you see **Sent, not confirmed**, **Printer cancelled the job**, or **Print failed**.
- LED: blue while printing, green when a label prints, yellow when it was sent but not confirmed, red when a print fails.
- After 5 idle minutes the device returns to the home screen and dims. The first touch only wakes it; it doesn't press a button.
- If the saved Wi-Fi can't be joined at start-up, the setup screen opens. If no phone joins it, the device restarts every 3 minutes to try the saved Wi-Fi again.

## Day-one test plan

1. **Auto power-off.** Leave the M110 on, idle and on USB power for 30–60 minutes, then print. If it has turned itself off, look for a power-off setting in its own menu. DatePip keeps a BLE connection open, which may keep the printer awake, but this has not been tested.
2. **Darkness.** The default is 15, the darkest. Lower it if text looks heavy.
3. **Reconnect.** Turn the printer off and back on. Within about 30 seconds the header should go from *Printer not found* to *Printer ready*.
4. **Midnight.** The date on the buttons should change at local midnight.
5. **Power loss.** Unplug the board and plug it back in. The buttons stay grey until the time syncs again.

## Troubleshooting

| Symptom | Fix |
|---|---|
| Colors look wrong or negative (Freenove) | In `Lcd.h`, change `cfg.invert` or `cfg.rgb_order`. The current values come from Random Nerd Tutorials' FNK0104B guide. |
| Touches land mirrored (Freenove) | In `Lcd.h`, swap the touch `x_min`/`x_max` or `y_min`/`y_max` values. |
| No serial output (Freenove) | Enable USB CDC On Boot (Arduino IDE). PlatformIO sets it already. |
| *Printer not found* | Turn on the M110, close the phone app, then use Setup → Choose printer. Serial lines starting `[scan]` list every device each scan sees, with address, type, signal and name. |
| Chosen device says *Not a printer* | It connected but didn't answer the Phomemo status query, so it isn't saved. Many smart lamps and other gadgets use the same `FF00` service ID as Phomemo printers. |
| Prints are blank or shifted | Use die-cut gap labels, not continuous rolls. Reseat the roll. |
| Wrong date or time | The time-zone string is wrong. Re-enter it via Setup → Wi-Fi setup. |

## Case (3D printed)

Files in `case/`: `datepip_bezel.stl`, `datepip_back.stl`, `datepip_stand.stl`, the generator `datepip_case.py` (Python, manifold3d), and `case_preview.png`.

- **Fit.** Freenove FNK0104B only (PCB 50 × 86 mm, holes ⌀3.2 at 4 mm from each corner, per the Freenove ES3C28P datasheet). It does not fit the CYD.
- **Print.** PLA or PETG, 0.2 mm layers, 3 walls, 20 % infill, no supports. Bezel face-down; back shell outside face down; stand on its side (the 70 mm-wide profile lies flat).
- **Assembly.** Board face-down into the bezel, back shell on top, 4 × M3 × 12 mm self-tapping screws, socket-cap or pan head, from the back (they self-tap into the bezel bosses; the heads sit just below the surface). A 1.5 mm stepped lip lines the two halves up and closes the seam, so the back shell drops into place before you screw it. USB-C exits the bottom edge; BOOT and RESET are reachable through two holes in the back.
- **Stand.** Holds the case at 20° in landscape. If the picture is upside down, use **Setup → Flip screen**.
- **Lettering.** "DatePip" is recessed into the front of the stand; "datepip.com" and the case revision are on the back.
- **Tight parts.** Board clearance is 0.4 mm. If a part is tight, sand it; don't scale it, because scaling changes the lip joint. The BOOT/RESET holes (⌀5) were moved 1 mm after a test print.

## Design notes

- **Printer identification (4.2).** Auto-discovery only connects to devices whose name looks like a Phomemo printer (M110/M120/M200/M220/M221/M02, "Phomemo", or a Q-serial). Every device must offer characteristics `FF02` (write) and `FF03` (notify) and answer `1F 11 08` or `1F 11 07` with a frame starting `1A` before it is used or saved. A link that drops during the check is retried, not judged. A saved device is cleared only after failing three checks in a row; other devices that fail are skipped for 10 minutes. The query and reply formats come from phomymo.
- **Printer protocol.** Each M110 print job sends: speed `1B 4E 0D`, density `1B 4E 04`, media `1F 11 0A`, a `GS v 0` raster, then the footer `1F F0 05 00 1F F0 03 00`. Data goes to GATT service `FF00`, characteristic `FF02`, in 128-byte chunks 20 ms apart. These values come from phomemo-tools and pyphomemo.
- **Responsiveness.** All BLE work runs in its own FreeRTOS task, so scans and reconnects never freeze the touchscreen.
- **Swapping printers.** The printer sits behind the `LabelPrinter` interface (`Printer.h`), so another printer only needs a new class.
- **Security.** The setup portal runs only in setup mode, as a WPA2 network with a random password shown on the screen. No web server runs in normal operation. Wi-Fi credentials are stored in NVS without flash encryption.

## Website (datepip.com)

The `site/` folder is the whole website: home page with a live label preview, in-browser firmware installer (ESP Web Tools, self-hosted), downloads, the manual, privacy policy and terms. It loads nothing from other servers, and `site/_headers` sets a strict content security policy.

- **Build:** `sh site/build.sh` copies the firmware version named in `Config.h`, the STLs and manual into the site and writes `site/firmware/manifest.json`. The installer gets the firmware in pieces that leave the saved-settings area alone.
- **Deploy with Wrangler (`wrangler.jsonc`):** `npm install`, `npx wrangler login`, then `npm run deploy`. That builds `site/` and publishes it to datepip.com and www.datepip.com as a static-assets Worker. `npm run dev` previews it at http://localhost:8787; `npm run check` is a dry run.
- **Later, from GitHub:** connect the repo in Cloudflare (Workers Builds) with deploy command `npm run deploy`.
- **Email:** the pages list hello@datepip.com; set it up with Cloudflare Email Routing.

## Repository and releases

- **CI:** `.github/workflows/build.yml` builds both boards on every push and pull request.
- **Releases:** push a tag that matches `DS_FW_VERSION` (for example `git tag v4.3.5 && git push origin v4.3.5`). `.github/workflows/release.yml` builds that tag and publishes a GitHub release with both firmware images, the STLs, the manual and SHA-256 checksums.
- **Dependencies:** Dependabot (`.github/dependabot.yml`) opens weekly pull requests for Wrangler and the GitHub Actions. LovyanGFX and NimBLE-Arduino are pinned to tags in `platformio.ini` and updated by hand.
- **Security:** see `SECURITY.md`.

## Food safety disclaimer

DatePip prints the date you choose. It does not know what the food is, how it was stored, or how long it is safe to keep, and a printed use-by date is not a food-safety guarantee. You are responsible for choosing storage times. Follow FDA/USDA food-storage guidance, or your local health code if you use it in a business. DatePip is not certified for commercial food-safety compliance.

The software and case designs are provided "as is", without warranty of any kind, as set out in sections 15 and 16 of the GPL.

## License

Copyright (C) 2026 Sean Reigle. DatePip's firmware, case design and documentation are free software: you can redistribute and/or modify them under the terms of the GNU General Public License, version 3 or (at your option) any later version. See `LICENSE`.

Third-party libraries keep their own licences: LovyanGFX (FreeBSD), NimBLE-Arduino (Apache-2.0), Arduino-ESP32 core (LGPL-2.1). The M110 print protocol was documented by phomemo-tools, pyphomemo and phomymo.

## Revision history (most recent first)

- **4.3.5** (2026-12-21): **Fixes.** Updates can now keep your settings: the browser installer no longer overwrites them, and `.update.bin` files are provided (every earlier `.factory.bin` cleared them). A Bluetooth dropout no longer makes DatePip forget the printer. Choose printer works while another printer is connected. An unused setup screen retries the saved Wi-Fi every 3 minutes. The setup network name now comes from the device-specific part of the address. "+1 day" wording. Pick a date follows midnight. Idle screens return home and dim. Docs corrected.
- **4.3.4** (2026-12-20): Home screen shows the firmware version in grey next to "DatePip" when the status line is idle.
- **4.3.3** (2026-12-20): Home screen: TODAY is full width; PICK DATE replaces the third (+7) use-by button; "DatePip" shown in teal in the status line when it is idle. Setup portal shows two use-by fields (the third saved value is kept but unused).
- **Case 1.8** (2026-12-22): Fix: in 1.7 the screw posts were held by a 0.5 mm ring and could snap off. Posts are now thicker, joined to the case corners and solid around the recess, and the recess ceiling prints as clean bridges at 0.2 mm layers. Reprint the back shell only.
- **Case 1.7** (2026-12-20): Screw recesses 3.3 mm deep so socket-cap heads sit flush (pan heads still fit); wider standoff collars under the floor keep the recesses closed. Reprint the back shell only.
- **Case 1.6** (2026-12-20): BOOT/RESET holes moved 1 mm toward the USB edge after a test print. Reprint the back shell only.
- **Case 1.5** (2026-12-20): Fix: the 1.3/1.4 back-shell STL was mirrored when it was turned over for printing, so "datepip.com" printed backwards. Reprint the back shell only; bezel and stand are unchanged.
- **Case 1.4** (2026-12-20): Walls 2.0 → 2.6 mm so each half of the lip joint is about 1.2 mm thick; case is now 56.0 × 92.0 mm (thickness unchanged). Reprint the bezel and back shell; the stand is unchanged from 1.3.
- **Case 1.3** (2026-12-20): M3 × 12 mm pan-head screws (deeper recesses); stepped lip joint between bezel and back shell; recessed lettering on the stand and back. Reprint all three parts; 1.2 parts do not mix with 1.3.
- **4.3.2** (2026-12-19): Licensed under GPL-3.0-or-later (`LICENSE`, SPDX headers in every source file). Food-safety disclaimer added. No functional change.
- **4.3.1** (2026-12-19): Renamed DateStamp → DatePip (datepip.com): setup network `DatePip-XXXX`, hostname `datepip`, sketch folder `DatePip/`, case files `datepip_*.stl`. Settings saved by earlier firmware are kept (the internal storage name is unchanged). Firmware files now carry the board and version in their names.
- **4.3** (2026-12-19): **PICK DATE** screen (−/+ days, hold to repeat, 0–90). Choose printer list scrolls through up to 20 devices. Label border removed. 3D-printable case and stand added (`case/`).
- **4.2** (2026-12-19): **Fix:** 4.0–4.1.1 accepted any device advertising service `FF00` (in the field this was a Govee lamp), wrote the label to its first writable characteristic, and showed "Printed". Now devices are verified with a Phomemo status query, auto-discovery only probes Phomemo-named devices, and "Printed" requires the printer's page-complete report. Added Setup → Choose printer and a full scan log on serial.
- **4.1.1** (2026-12-19): UI layout fixes (setup-portal network name was clipped; printer address overflowed the Forget printer button).
- **4.1** (2026-12-19): Freenove FNK0104B is the default board; CYD still supported. "MADE" caption removed from labels. WS2812 status LED. No touch calibration on capacitive boards. Two PlatformIO environments.
- **4.0** (2026-12-18): CYD touchscreen; M110 over BLE (NimBLE); corrected M110 protocol; use-by labels; Wi-Fi setup portal; swappable printer interface.
- **3.0** (2026-04-18): ESP32 DevKit + M110 over Bluetooth Classic SPP.
- **2.0** (2026-04-18): Raspberry Pi Zero 2W + NIIMBOT B21.
- **1.0** (2026-04-18): Initial Raspberry Pi design.
