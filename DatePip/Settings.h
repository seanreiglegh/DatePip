// =============================================================================
//  DatePip Rev 4 — Settings.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Persistent settings in NVS (Preferences). All access is guarded by a mutex
//  because the UI loop and the printer task both read and write settings.
//  Getters return copies, never references into shared state.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <Arduino.h>

struct SettingsData {
  String   ssid;
  String   pass;
  String   tz;
  String   printerAddr;        // "" = auto-discover on next connect
  uint8_t  printerAddrType = 0;
  uint8_t  density = 0;        // 1..15
  uint8_t  useBy[3] = {0, 0, 0};
  bool     flipScreen = false;
  bool     touchCalValid = false;
  uint16_t touchCal[8] = {0};
};

namespace settings {

void begin();                       // create mutex + load from NVS
SettingsData get();                 // copy of everything

bool hasWifi();
void saveWifi(const String& ssid, const String& pass);
void saveTz(const String& tz);
void saveDensity(uint8_t density);
void saveUseBy(const uint8_t days[3]);
void saveFlip(bool flip);
void saveTouchCal(const uint16_t cal[8]);
void clearTouchCal();
void savePrinter(const String& addr, uint8_t addrType);
void clearPrinter();
void factoryReset();                // wipes the whole namespace

}  // namespace settings
