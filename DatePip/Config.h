// =============================================================================
//  DatePip Rev 4 — Config.h
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
//  Targets:  Freenove FNK0104B (ESP32-S3, 2.8" IPS, capacitive)   [default]
//            ESP32-2432S028R "Cheap Yellow Display" (ESP32, resistive)
//            Both print to a Phomemo M110 over BLE.
// -----------------------------------------------------------------------------
//  Compile-time configuration. Anything a user is expected to change at run
//  time (Wi-Fi, time zone, darkness, use-by days, printer address) lives in
//  NVS via Settings.h and is edited on the device or in the setup portal.
//
//  Board selection is automatic from the chip being compiled for:
//    ESP32-S3 -> DS_BOARD_FNK0104B,  ESP32 -> DS_BOARD_CYD.
//  Define one of them yourself to override.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 Firmware 4.3.5. Added kPortalRetryMs.
//    4.3.4 2026-12-20 Firmware 4.3.4.
//    4.3.3 2026-12-20 Firmware 4.3.3. kUseByButtons = 2 (third quick button
//                     replaced by PICK DATE; its NVS slot is kept, unused).
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header. Firmware 4.3.2.
//    4.3.1 2026-12-19 Firmware 4.3.1. Renamed to DatePip: hostname "datepip",
//                     setup network "DatePip-XXXX".
//    4.3  2026-12-19  Firmware 4.3.0.
//    4.2  2026-12-19  Firmware 4.2.0. kAddrTypeUnknown for typed-in printer
//                     addresses; removed unused kM110PostFooterMs.
//    4.1.1 2026-12-19 Firmware version 4.1.1 (UI layout fixes in Ui.cpp).
//    4.1  2026-12-19  Board selection (FNK0104B default, CYD kept); per-board
//                     LED and touch-calibration settings.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <Arduino.h>

#define DS_FW_VERSION "4.3.5"

#if !defined(DS_BOARD_FNK0104B) && !defined(DS_BOARD_CYD)
  #if defined(CONFIG_IDF_TARGET_ESP32S3)
    #define DS_BOARD_FNK0104B
  #elif defined(CONFIG_IDF_TARGET_ESP32)
    #define DS_BOARD_CYD
  #else
    #error "Unsupported chip: build for ESP32-S3 (Freenove FNK0104B) or ESP32 (CYD)"
  #endif
#endif

#if defined(DS_BOARD_FNK0104B)
  #define DS_BOARD_NAME "Freenove FNK0104B"
  #define DS_TOUCH_NEEDS_CALIBRATION 0   // capacitive, factory-mapped
#else
  #define DS_BOARD_NAME "ESP32-2432S028R"
  #define DS_TOUCH_NEEDS_CALIBRATION 1   // resistive XPT2046
#endif

namespace cfg {

// ---- Label geometry ---------------------------------------------------------
// 40 x 30 mm label at 203 dpi (8 dots/mm). The 40 mm side runs across the
// print head; the 30 mm side is the feed direction.
constexpr uint16_t kLabelWidthPx  = 320;
constexpr uint16_t kLabelHeightPx = 240;
static_assert(kLabelWidthPx % 8 == 0, "Label width must be a whole number of bytes");
static_assert(kLabelWidthPx <= 384, "M110 head is 384 dots wide");

// ---- Phomemo M110 protocol --------------------------------------------------
// Values from phomemo-tools (rastertopm110.py) and pyphomemo (protocol.py).
constexpr uint16_t kM110ServiceUuid   = 0xFF00;
constexpr uint16_t kM110WriteUuid     = 0xFF02;
constexpr uint16_t kM110NotifyUuid    = 0xFF03;
constexpr uint8_t  kM110Speed         = 0x05;   // 0x01 slow .. 0x05 fast
constexpr uint8_t  kM110MediaGapLabel = 0x0A;   // die-cut labels with gaps
constexpr size_t   kM110MaxChunk      = 128;    // bytes per GATT write
constexpr uint32_t kM110ChunkDelayMs  = 20;
constexpr uint32_t kM110CmdDelayMs    = 30;
constexpr uint32_t kM110PreFooterMs   = 300;
constexpr uint32_t kBleConnectTimeoutMs = 6000;
constexpr uint8_t  kAddrTypeUnknown     = 0xFF;   // typed-in address: try public, then random
constexpr uint32_t kBleScanMs           = 6000;

// ---- Defaults for NVS settings ---------------------------------------------
constexpr char    kDefaultTz[]     = "PST8PDT,M3.2.0,M11.1.0";   // US Pacific
constexpr uint8_t kDefaultDensity  = 0x0F;                       // 1..15
constexpr uint8_t kDefaultUseBy[3] = {3, 5, 7};                  // days (NVS slots)
constexpr int     kUseByButtons     = 2;   // quick use-by buttons on the home screen
constexpr uint8_t kMaxUseByDays    = 90;

// ---- Network ----------------------------------------------------------------
constexpr char     kHostname[]           = "datepip";
constexpr char     kApSsidPrefix[]       = "DatePip-";
constexpr char     kNtp1[]               = "pool.ntp.org";
constexpr char     kNtp2[]               = "time.google.com";
constexpr char     kNtp3[]               = "time.cloudflare.com";
constexpr uint32_t kWifiConnectTimeoutMs = 25000;
constexpr uint32_t kPortalRetryMs        = 180000;  // unused setup screen: restart and retry saved Wi-Fi
constexpr time_t   kMinValidEpoch        = 1767225600;  // 2026-01-01 UTC

// ---- Status LED -------------------------------------------------------------
#if defined(DS_BOARD_FNK0104B)
// One WS2812 addressable LED.
constexpr uint8_t kLedPixelPin   = 42;
constexpr uint8_t kLedPixelLevel = 40;   // 0..255; full brightness is glaring
#else
// Three discrete LEDs, wired active-low.
constexpr uint8_t kLedRed   = 4;
constexpr uint8_t kLedGreen = 16;
constexpr uint8_t kLedBlue  = 17;
#endif

// ---- UI ---------------------------------------------------------------------
constexpr uint8_t  kBrightnessFull = 200;
constexpr uint8_t  kBrightnessDim  = 25;
constexpr uint32_t kDimAfterMs     = 5UL * 60UL * 1000UL;
constexpr uint32_t kToastMs        = 3500;
constexpr uint32_t kPrintTimeoutMs = 60000;  // discovery + verify + print

}  // namespace cfg
