// =============================================================================
//  DatePip — one-touch date and use-by label printer
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
//  Firmware: 4.3.5
// -----------------------------------------------------------------------------
//  Hardware (board is chosen automatically from the target chip, Config.h)
//    - Freenove FNK0104B: ESP32-S3, 2.8" 240x320 IPS, FT6336U capacitive
//      touch, 16 MB flash, 8 MB PSRAM.                         [default]
//    - ESP32-2432S028R "Cheap Yellow Display": ESP32, ILI9341/ST7789,
//      XPT2046 resistive touch.
//    - Phomemo M110 label printer, BLE, 40 x 30 mm die-cut labels.
//    No external wiring on either board.
//
//  Toolchain
//    - Arduino-ESP32 core 3.3+ or 4.0 (esp32 by Espressif Systems)
//    - Libraries: LovyanGFX 1.2.x+, NimBLE-Arduino 2.x
//    - Arduino IDE, Freenove FNK0104B:
//        Board ESP32S3 Dev Module, USB CDC On Boot Enabled,
//        Flash Size 16MB, PSRAM OPI PSRAM,
//        Partition Scheme 16M Flash (3MB APP/9.9MB FATFS)
//    - Arduino IDE, CYD:
//        Board ESP32 Dev Module, Partition Scheme Huge APP (3MB No OTA)
//    - PlatformIO: env:fnk0104b (default) or env:cyd
//
//  Files
//    Config.h            compile-time constants
//    Settings.*          NVS settings (mutex-guarded)
//    Net.*               Wi-Fi, SNTP, setup portal
//    Printer.h           printer interface + 1bpp bitmap
//    PhomemoM110.*       M110 BLE driver (own FreeRTOS task)
//    Label.*             label layout, rendering and packing
//    Lcd.h / Ui.*        display, touch and screens
// -----------------------------------------------------------------------------
//  Configuration / revision history (most recent first)
//    4.3.5 2026-12-21 FIX: a Bluetooth dropout no longer makes DatePip forget the
//                     printer; Choose printer waits for the old link to close;
//                     unused setup screen retries saved Wi-Fi after 3 minutes;
//                     "+1 day" wording; unique setup network name; Pick a date
//                     follows midnight; every idle screen returns home and dims.
//    4.3.4 2026-12-20 Firmware version shown next to "DatePip" on the home
//                     screen.
//    4.3.3 2026-12-20 "DatePip" shown in teal on the home screen footer when
//                     no status message is showing.
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (sketch and folder name,
//                     serial banner). No functional change.
//    4.3  2026-12-19  Pick date screen (-/+ days, hold to repeat, 0..90,
//                     prints a date or use-by label); Choose printer list
//                     scrolls through up to 20 devices; label border removed.
//    4.2  2026-12-19  FIX (field report): firmware connected to a non-printer
//                     BLE device that advertised service FF00, wrote the
//                     label to it, and showed "Printed". Now a device must
//                     answer a Phomemo status query before it is saved or
//                     printed to, auto-discovery only probes Phomemo-named
//                     devices, and "Printed" requires the printer's
//                     page-complete report. New Setup -> Choose printer
//                     screen lists nearby devices and verifies the one you
//                     tap. Serial log lists every device seen in a scan.
//    4.1.1 2026-12-19 UI layout fixes: setup-portal network name no longer
//                     clipped; printer address fits the Forget printer button.
//    4.1  2026-12-19  Freenove FNK0104B (ESP32-S3) as the default board, CYD
//                     still supported. Today's label drops the "MADE" caption
//                     (weekday + date only); use-by label drops "MADE" too.
//                     WS2812 status LED; no touch calibration on capacitive.
//    4.0  2026-12-18  ESP32-2432S028R touchscreen replaces DevKit + button + LED.
//                     M110 over BLE via NimBLE instead of Bluetooth Classic
//                     SPP (BLE works on every ESP32 variant and is the path
//                     pyphomemo has proven on the M110).
//                     Corrected M110 protocol: speed/density/media header and
//                     1F F0 footer (Rev 3 sent ESC @ / ESC d, which the M110
//                     does not use for label printing).
//                     Use-by labels (three configurable buttons).
//                     Wi-Fi setup portal with on-screen QR code; no hard-coded
//                     credentials. Printer driver behind LabelPrinter
//                     interface for future printers.
//    3.0  2026-04-18  ESP32-WROOM-32 DevKit + Phomemo M110 over BluetoothSerial
//                     (SPP), Adafruit GFX rendering, LED pushbutton.
//    2.0  2026-04-18  Raspberry Pi Zero 2W + NIIMBOT B21, Python/niimprint,
//                     LED status, systemd service.
//    1.0  2026-04-18  Raspberry Pi Zero 2W + NIIMBOT B21 initial design.
// =============================================================================
#include "Config.h"
#include "Label.h"
#include "Net.h"
#include "PhomemoM110.h"
#include "Settings.h"
#include "Ui.h"

static PhomemoM110 g_printer;

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("DatePip FW " DS_FW_VERSION);

  settings::begin();
  ui::begin(&g_printer);  // display first so errors can be shown

  if (!label::begin()) {
    Serial.println("[main] label sprite allocation failed");
  }

  net::begin();
  if (net::mode() != net::Mode::Portal) {
    if (!g_printer.begin()) Serial.println("[main] printer task failed to start");
  }

  Serial.printf("[main] free heap %u, largest block %u\n", unsigned(ESP.getFreeHeap()),
                unsigned(ESP.getMaxAllocHeap()));
}

void loop() {
  net::loop();
  ui::loop();
  delay(5);
}
