// =============================================================================
//  DatePip Rev 4 — Settings.cpp
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed to DatePip. NVS namespace deliberately kept as
//                     "datestamp" so saved Wi-Fi, printer and settings survive.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#include "Settings.h"

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "Config.h"

namespace {

// Kept from the DateStamp name on purpose: changing it would wipe the
// settings saved by earlier firmware.
constexpr char kNs[] = "datestamp";

SemaphoreHandle_t g_mutex = nullptr;
SettingsData      g_data;

class Lock {
 public:
  Lock() { xSemaphoreTake(g_mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(g_mutex); }
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;
};

uint8_t clampDensity(uint8_t d) { return d < 1 ? 1 : (d > 15 ? 15 : d); }
uint8_t clampDays(uint8_t d) { return d < 1 ? 1 : (d > cfg::kMaxUseByDays ? cfg::kMaxUseByDays : d); }

void loadLocked() {
  Preferences p;
  p.begin(kNs, true);
  g_data.ssid            = p.getString("ssid", "");
  g_data.pass            = p.getString("pass", "");
  g_data.tz              = p.getString("tz", cfg::kDefaultTz);
  g_data.printerAddr     = p.getString("paddr", "");
  g_data.printerAddrType = p.getUChar("ptype", 0);
  g_data.density         = clampDensity(p.getUChar("dens", cfg::kDefaultDensity));
  for (int i = 0; i < 3; ++i) {
    char key[4] = {'u', 'b', char('0' + i), 0};
    g_data.useBy[i] = clampDays(p.getUChar(key, cfg::kDefaultUseBy[i]));
  }
  g_data.flipScreen = p.getBool("flip", false);
  g_data.touchCalValid =
      p.getBytes("tcal", g_data.touchCal, sizeof(g_data.touchCal)) == sizeof(g_data.touchCal);
  p.end();
  if (g_data.tz.isEmpty()) g_data.tz = cfg::kDefaultTz;
}

}  // namespace

namespace settings {

void begin() {
  if (!g_mutex) g_mutex = xSemaphoreCreateMutex();
  Lock l;
  loadLocked();
}

SettingsData get() {
  Lock l;
  return g_data;
}

bool hasWifi() {
  Lock l;
  return !g_data.ssid.isEmpty();
}

void saveWifi(const String& ssid, const String& pass) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.end();
  g_data.ssid = ssid;
  g_data.pass = pass;
}

void saveTz(const String& tz) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.putString("tz", tz);
  p.end();
  g_data.tz = tz;
}

void saveDensity(uint8_t density) {
  Lock l;
  density = clampDensity(density);
  Preferences p;
  p.begin(kNs, false);
  p.putUChar("dens", density);
  p.end();
  g_data.density = density;
}

void saveUseBy(const uint8_t days[3]) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  for (int i = 0; i < 3; ++i) {
    char key[4] = {'u', 'b', char('0' + i), 0};
    g_data.useBy[i] = clampDays(days[i]);
    p.putUChar(key, g_data.useBy[i]);
  }
  p.end();
}

void saveFlip(bool flip) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.putBool("flip", flip);
  p.end();
  g_data.flipScreen = flip;
}

void saveTouchCal(const uint16_t cal[8]) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.putBytes("tcal", cal, sizeof(uint16_t) * 8);
  p.end();
  memcpy(g_data.touchCal, cal, sizeof(uint16_t) * 8);
  g_data.touchCalValid = true;
}

void clearTouchCal() {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.remove("tcal");
  p.end();
  g_data.touchCalValid = false;
}

void savePrinter(const String& addr, uint8_t addrType) {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.putString("paddr", addr);
  p.putUChar("ptype", addrType);
  p.end();
  g_data.printerAddr     = addr;
  g_data.printerAddrType = addrType;
}

void clearPrinter() {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.remove("paddr");
  p.remove("ptype");
  p.end();
  g_data.printerAddr     = "";
  g_data.printerAddrType = 0;
}

void factoryReset() {
  Lock l;
  Preferences p;
  p.begin(kNs, false);
  p.clear();
  p.end();
  loadLocked();
}

}  // namespace settings
