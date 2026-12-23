// =============================================================================
//  DatePip Rev 4 — Net.cpp
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Note: with Bluetooth enabled the ESP32 requires Wi-Fi modem sleep, so this
//  file never calls WiFi.setSleep(false).
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 FIX: after a power cut the setup screen could stay up for
//                     good if the router was slow to return. With Wi-Fi saved and
//                     no phone joined, restart and retry after kPortalRetryMs.
//                     FIX: setup network suffix used the vendor half of the MAC,
//                     so boards could share a name; now the last two bytes.
//    4.3.3 2026-12-20 Setup page shows cfg::kUseByButtons use-by fields (2);
//                     slots beyond that keep their saved value.
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed to DatePip (setup page title and text).
//    4.2  2026-12-19  A typed-in printer address is saved with an unknown
//                     address type so the driver tries public and random.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#include "Net.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <time.h>

#include "Config.h"
#include "Settings.h"

namespace {

net::Mode g_mode = net::Mode::Off;
uint32_t  g_connectStartMs = 0;
bool      g_everConnected  = false;
uint32_t  g_restartAtMs    = 0;
uint32_t  g_portalActiveMs = 0;   // last time a phone was joined to the portal

String g_apSsid;
String g_apPass;
String g_reason;
String g_scanOptions;  // pre-rendered <option> list of nearby networks

DNSServer* g_dns = nullptr;
WebServer* g_web = nullptr;

String htmlEscape(const String& in) {
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); ++i) {
    const char c = in[i];
    switch (c) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += c;
    }
  }
  return out;
}

bool validTz(const String& tz) {
  if (tz.length() < 3 || tz.length() > 63) return false;
  for (size_t i = 0; i < tz.length(); ++i) {
    const char c = tz[i];
    if (!(isalnum(static_cast<unsigned char>(c)) || strchr(",.:+-<>/", c))) return false;
  }
  return true;
}

bool validMac(const String& s) {
  if (s.length() != 17) return false;
  for (size_t i = 0; i < 17; ++i) {
    if (i % 3 == 2) {
      if (s[i] != ':') return false;
    } else if (!isxdigit(static_cast<unsigned char>(s[i]))) {
      return false;
    }
  }
  return true;
}

void sendPage(int code, const String& body) {
  String page;
  page.reserve(body.length() + 700);
  page += F("<!doctype html><html><head><meta charset=utf-8>"
            "<meta name=viewport content='width=device-width,initial-scale=1'>"
            "<title>DatePip setup</title><style>"
            "body{font-family:system-ui,sans-serif;max-width:440px;margin:20px auto;padding:0 16px;color:#222}"
            "label{display:block;margin-top:16px;font-weight:600}"
            "input{width:100%;padding:10px;font-size:16px;box-sizing:border-box;margin-top:4px}"
            ".row{display:flex;gap:8px}.row input{flex:1}"
            "small{color:#666}button{margin-top:22px;width:100%;padding:13px;font-size:17px}"
            ".err{color:#b00020;font-weight:600}</style></head><body><h2>DatePip setup</h2>");
  page += body;
  page += F("<p><small>Firmware " DS_FW_VERSION "</small></p></body></html>");
  g_web->sendHeader("Cache-Control", "no-store");
  g_web->send(code, "text/html", page);
}

void handleRoot() {
  const SettingsData s = settings::get();
  String b;
  b.reserve(3000);
  b += F("<form method=post action=/save>");
  b += F("<label>Wi-Fi network</label><input name=ssid list=nets required maxlength=32 value=\"");
  b += htmlEscape(s.ssid);
  b += F("\"><datalist id=nets>");
  b += g_scanOptions;
  b += F("</datalist>");
  b += F("<label>Wi-Fi password</label><input name=pass type=password maxlength=63 autocomplete=off>"
         "<small>Leave blank to keep the saved password. For an open network, change the network "
         "name and leave this blank.</small>");
  b += F("<label>Time zone (POSIX TZ)</label><input name=tz list=tzs required maxlength=63 value=\"");
  b += htmlEscape(s.tz);
  b += F("\"><datalist id=tzs>"
         "<option value='PST8PDT,M3.2.0,M11.1.0'>US Pacific</option>"
         "<option value='MST7MDT,M3.2.0,M11.1.0'>US Mountain</option>"
         "<option value='MST7'>US Arizona</option>"
         "<option value='CST6CDT,M3.2.0,M11.1.0'>US Central</option>"
         "<option value='EST5EDT,M3.2.0,M11.1.0'>US Eastern</option>"
         "<option value='AKST9AKDT,M3.2.0,M11.1.0'>US Alaska</option>"
         "<option value='HST10'>US Hawaii</option>"
         "<option value='UTC0'>UTC</option></datalist>");
  b += F("<label>Use-by buttons (days)</label><div class=row>");
  for (int i = 0; i < cfg::kUseByButtons; ++i) {
    b += "<input name=ub" + String(i) + " type=number min=1 max=" + String(cfg::kMaxUseByDays) +
         " required value=" + String(s.useBy[i]) + ">";
  }
  b += F("</div><label>Printer address (optional)</label>"
         "<input name=paddr maxlength=17 placeholder='found automatically' value=\"");
  b += htmlEscape(s.printerAddr);
  b += F("\"><small>Format AA:BB:CC:DD:EE:FF. Leave blank to search for the M110.</small>"
         "<button type=submit>Save and restart</button></form>");
  sendPage(200, b);
}

void handleSave() {
  const SettingsData cur = settings::get();
  const String ssid  = g_web->arg("ssid");
  String       pass  = g_web->arg("pass");
  const String tz    = g_web->arg("tz");
  String       paddr = g_web->arg("paddr");
  paddr.trim();
  paddr.toUpperCase();

  String err;
  if (ssid.isEmpty() || ssid.length() > 32) err = "Wi-Fi network name must be 1 to 32 characters.";
  if (pass.isEmpty() && ssid == cur.ssid) pass = cur.pass;  // keep saved password
  if (!pass.isEmpty() && (pass.length() < 8 || pass.length() > 63))
    err = "Wi-Fi password must be 8 to 63 characters.";
  if (!validTz(tz)) err = "Time zone is not a valid POSIX TZ string.";
  if (!paddr.isEmpty() && !validMac(paddr)) err = "Printer address must look like AA:BB:CC:DD:EE:FF.";

  uint8_t days[3];
  for (int i = 0; i < 3; ++i) days[i] = cur.useBy[i];      // unused slots keep their value
  for (int i = 0; i < cfg::kUseByButtons; ++i) {
    const long d = g_web->arg("ub" + String(i)).toInt();
    if (d < 1 || d > cfg::kMaxUseByDays) err = "Use-by days must be 1 to " + String(cfg::kMaxUseByDays) + ".";
    days[i] = uint8_t(constrain(d, 1L, long(cfg::kMaxUseByDays)));
  }

  if (!err.isEmpty()) {
    sendPage(400, "<p class=err>" + htmlEscape(err) + "</p><p><a href=/>Back</a></p>");
    return;
  }

  settings::saveWifi(ssid, pass);
  settings::saveTz(tz);
  settings::saveUseBy(days);
  if (paddr.isEmpty()) {
    settings::clearPrinter();
  } else if (paddr != cur.printerAddr) {
    settings::savePrinter(paddr, cfg::kAddrTypeUnknown);
  }

  sendPage(200, F("<p>Saved. DatePip is restarting and will join your Wi-Fi.</p>"
                  "<p>You can close this page.</p>"));
  g_restartAtMs = millis() + 1500;
}

void handleRedirect() {
  g_web->sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  g_web->send(302, "text/plain", "");
}

void scanNetworks() {
  g_scanOptions = "";
  const int n = WiFi.scanNetworks(false, false);
  for (int i = 0; i < n && i < 20; ++i) {
    const String s = WiFi.SSID(i);
    if (s.isEmpty()) continue;
    g_scanOptions += "<option value=\"" + htmlEscape(s) + "\">";
  }
  WiFi.scanDelete();
}

}  // namespace

namespace net {

void begin() {
  const SettingsData s = settings::get();
  if (s.ssid.isEmpty()) {
    startPortal("No Wi-Fi saved yet");
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(cfg::kHostname);
  WiFi.setAutoReconnect(true);
  WiFi.begin(s.ssid.c_str(), s.pass.c_str());
  // SNTP needs the network stack, which WiFi.mode() brings up; calling this
  // earlier can abort on Arduino-ESP32 3.x/4.x.
  configTzTime(s.tz.c_str(), cfg::kNtp1, cfg::kNtp2, cfg::kNtp3);
  g_mode           = Mode::Connecting;
  g_connectStartMs = millis();
}

void startPortal(const char* reason) {
  g_reason = reason ? reason : "";
  WiFi.persistent(false);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);
  scanNetworks();

  // getEfuseMac() holds the MAC with its first byte lowest, so the device-
  // specific end of the address is in bits 32..47.
  const uint64_t mac = ESP.getEfuseMac();
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%02X%02X", unsigned((mac >> 32) & 0xFF), unsigned((mac >> 40) & 0xFF));
  g_apSsid = String(cfg::kApSsidPrefix) + suffix;
  char pw[9];
  snprintf(pw, sizeof(pw), "%08lu", (unsigned long)(esp_random() % 100000000UL));
  g_apPass = pw;

  WiFi.mode(WIFI_AP);
  WiFi.softAP(g_apSsid.c_str(), g_apPass.c_str());
  delay(100);

  if (!g_dns) g_dns = new DNSServer();
  g_dns->setErrorReplyCode(DNSReplyCode::NoError);
  g_dns->start(53, "*", WiFi.softAPIP());

  if (!g_web) {
    g_web = new WebServer(80);
    g_web->on("/", HTTP_GET, handleRoot);
    g_web->on("/save", HTTP_POST, handleSave);
    g_web->onNotFound(handleRedirect);
  }
  g_web->begin();
  g_portalActiveMs = millis();
  g_mode = Mode::Portal;
  Serial.printf("[net] portal %s up at %s\n", g_apSsid.c_str(), WiFi.softAPIP().toString().c_str());
}

void loop() {
  switch (g_mode) {
    case Mode::Connecting:
      if (WiFi.status() == WL_CONNECTED) {
        g_mode          = Mode::Online;
        g_everConnected = true;
        Serial.printf("[net] online %s\n", WiFi.localIP().toString().c_str());
      } else if (!g_everConnected && millis() - g_connectStartMs > cfg::kWifiConnectTimeoutMs) {
        startPortal("No Wi-Fi. Will retry soon.");
      }
      break;
    case Mode::Online:
      if (WiFi.status() != WL_CONNECTED) g_mode = Mode::Connecting;  // auto-reconnect handles it
      break;
    case Mode::Portal:
      g_dns->processNextRequest();
      g_web->handleClient();
      if (g_restartAtMs && int32_t(millis() - g_restartAtMs) >= 0) ESP.restart();
      if (WiFi.softAPgetStationNum() > 0) g_portalActiveMs = millis();
      if (!g_restartAtMs && settings::hasWifi() && millis() - g_portalActiveMs > cfg::kPortalRetryMs) {
        Serial.println("[net] portal unused, restarting to retry saved Wi-Fi");
        ESP.restart();
      }
      break;
    case Mode::Off:
      break;
  }
}

Mode mode() { return g_mode; }
bool online() { return g_mode == Mode::Online; }
bool timeValid() { return time(nullptr) >= cfg::kMinValidEpoch; }
String ip() { return g_mode == Mode::Online ? WiFi.localIP().toString() : String("-"); }
const String& apSsid() { return g_apSsid; }
const String& apPassword() { return g_apPass; }
const String& portalReason() { return g_reason; }
bool restartPending() { return g_restartAtMs != 0; }

}  // namespace net
