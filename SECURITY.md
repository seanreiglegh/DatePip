<!-- DatePip — SECURITY.md · Revision: 1.0 · 2026-12-20 (1.0: initial version) -->
# Security policy

## Reporting a vulnerability

Please report security problems privately, not in a public issue:
**[Report a vulnerability](https://github.com/seanreiglegh/DatePip/security/advisories/new)** (GitHub private vulnerability reporting),
or email hello@datepip.com.

Include the firmware version (shown on the home screen and under SETUP), the board, and steps to reproduce. You should hear back within a week. Please give a reasonable time to fix the problem before disclosing it.

## Supported versions

Only the latest release gets fixes. Update from https://datepip.com/#flash.

## Scope

In scope: the firmware (Wi-Fi setup portal, Bluetooth printer handling, stored settings), the website at datepip.com, and the build and deploy files in this repository.

Out of scope: the Phomemo M110 itself, the Freenove/Espressif hardware, and third-party libraries (report those upstream; we'll update once they're fixed).

## Known design limits

- The setup portal is a WPA2 access point with a random 8-digit password shown on the device's screen. Anyone who can see the screen can join it during setup.
- Bluetooth printing uses the M110's own unauthenticated BLE protocol, as the official app does.
- Wi-Fi credentials are stored unencrypted in the ESP32's flash. Anyone with physical access to the board can read them.
