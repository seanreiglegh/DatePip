// =============================================================================
//  DatePip Rev 4 — Ui.cpp
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Main screen (landscape 320 x 240):
//    header  : time | printer status | Wi-Fi bars
//    big     : TODAY (full width)
//    row     : two use-by buttons (+N days, shows resulting date) | PICK DATE
//    footer  : status / toast, or the "DatePip" name in teal when idle | SETUP
//  Only changed regions are redrawn to avoid flicker on the SPI panel.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 "+1 day" on the use-by buttons; Pick a date redraws when
//                     the day changes; Setup, Choose printer and Pick a date
//                     return to the home screen and dim after 5 idle minutes.
//    4.3.4 2026-12-20 Firmware version shown in grey after "DatePip" in the
//                     idle footer.
//    4.3.3 2026-12-20 Layout: TODAY full width; PICK DATE takes the third
//                     use-by button's place (two quick use-by buttons).
//                     Footer shows "DatePip" in the accent teal when there is
//                     no status message; any message replaces it.
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed to DatePip (start-up screen).
//    4.3  2026-12-19  Pick date screen (main screen PICK DATE button): - / +
//                     with hold-to-repeat, 0..90 days, prints a date or
//                     use-by label. Choose printer list scrolls (up to 20
//                     devices) with up/down arrows. Main screen: TODAY
//                     button narrowed to make room for PICK DATE; long
//                     device names are shortened to clear the address.
//    4.2  2026-12-19  Print results come from the printer: "Printed" only
//                     when it reports the page complete; otherwise "Sent,
//                     not confirmed" / "cancelled" / "failed".
//                     New Choose printer screen (Setup): scans, lists nearby
//                     devices, verifies the one you tap. Replaces Forget
//                     printer; "Auto" on that screen does the same job.
//    4.1.1 2026-12-19 Layout fixes found by rendering the UI off-device:
//                     setup-portal network name was clipped at the right
//                     edge (now 9pt bold); saved printer address overflowed
//                     the Forget printer button (now Font2); portal step 2
//                     text shortened to fit.
//    4.1  2026-12-19  Freenove FNK0104B support: WS2812 status LED, no touch
//                     calibration on capacitive boards (Setup shows Restart
//                     instead of Calibrate), board name on splash screen.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#include "Ui.h"

#include <time.h>

#include <algorithm>

#include "Config.h"
#include "Label.h"
#include "Lcd.h"
#include "Net.h"
#include "Settings.h"

LGFX lcd;  // declared in Lcd.h

namespace {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
constexpr uint16_t kBg       = rgb(16, 20, 26);
constexpr uint16_t kPanel    = rgb(34, 40, 50);
constexpr uint16_t kKey      = rgb(58, 66, 80);
constexpr uint16_t kText     = 0xFFFF;
constexpr uint16_t kMuted    = rgb(150, 160, 172);
constexpr uint16_t kAccent   = rgb(0, 140, 125);
constexpr uint16_t kGood     = rgb(60, 190, 90);
constexpr uint16_t kWarn     = rgb(245, 165, 35);
constexpr uint16_t kBad      = rgb(225, 65, 55);
constexpr uint16_t kDisabled = rgb(60, 64, 72);

enum class Screen : uint8_t { Main, Printing, Settings, Portal, Picker, DatePick };

enum BtnId : uint8_t {
  kNone = 0, kToday, kUse0, kUse1, kUse2, kSetup,
  kDensDown, kDensUp, kTest, kChoose, kWifi, kCal, kFlip, kBack,
  kCancelPortal,
  kRescan, kAuto, kPickBack, kPickUp, kPickDown,
  kPickDate, kDateMinus, kDatePlus, kDatePrint, kDateBack,
  kRow0,  // kRow0 + i for list rows (must stay last)

};

struct Button {
  int16_t x, y, w, h;
  uint8_t id;
};

constexpr Button kMainBtns[] = {
    {8, 34, 304, 100, kToday},
    {8, 142, 96, 62, kUse0}, {112, 142, 96, 62, kUse1}, {216, 142, 96, 62, kPickDate},
    {232, 210, 80, 28, kSetup},
};
constexpr int kMainToday = 0, kMainUse0 = 1, kMainPick = 3, kMainSetup = 4;
static_assert(cfg::kUseByButtons == kMainPick - kMainUse0, "use-by buttons sit between TODAY and PICK DATE");
constexpr Button kSetBtns[] = {
    {150, 36, 54, 44, kDensDown}, {258, 36, 54, 44, kDensUp},
    {8, 88, 148, 44, kTest},      {164, 88, 148, 44, kChoose},
    {8, 140, 148, 44, kWifi},     {164, 140, 148, 44, kCal},
    {8, 192, 148, 44, kFlip},     {164, 192, 148, 44, kBack},
};
constexpr Button kPortalBtns[] = {{212, 204, 100, 32, kCancelPortal}};
constexpr Button kPickBtns[]   = {{8, 206, 96, 30, kRescan}, {112, 206, 96, 30, kAuto}, {216, 206, 96, 30, kPickBack}};
constexpr Button kPickArrows[] = {{274, 32, 38, 70, kPickUp}, {274, 132, 38, 70, kPickDown}};
constexpr int    kPickRows     = 5;     // visible rows
constexpr int    kMaxCands     = 20;    // rows held for scrolling
constexpr int    kRowY0        = 32;
constexpr int    kRowH         = 34;
constexpr int    kRowW         = 260;
constexpr Button kDateBtns[]   = {{8, 36, 80, 80, kDateMinus}, {232, 36, 80, 80, kDatePlus},
                                  {8, 170, 96, 64, kDateBack}, {112, 170, 200, 64, kDatePrint}};

LabelPrinter* g_printer = nullptr;
Screen        g_screen  = Screen::Main;
bool          g_fullRedraw = true;

// Touch state.
bool     g_down = false;
int32_t  g_downX = 0, g_downY = 0, g_lastX = 0, g_lastY = 0;
uint8_t  g_upCount = 0;
uint8_t  g_repeatId = 0;         // button being auto-repeated while held
uint32_t g_nextRepeatMs = 0;
uint8_t  g_repeatCount = 0;
uint32_t g_lastTouchMs = 0;
bool     g_dim = false;
bool     g_swallow = false;

// Main-screen change detection.
struct MainSig {
  int          minute = -1;
  int          day    = -1;
  PrinterState ps     = PrinterState::Off;
  net::Mode    nm     = net::Mode::Off;
  bool         tvalid = false;
  bool         busy   = false;
  uint32_t     toast  = 0;
};
MainSig g_sig;

// Toast line in the footer.
char     g_toast[64] = "";
uint16_t g_toastColor = kText;
uint32_t g_toastUntil = 0;
uint32_t g_toastGen = 0;

// Print tracking.
uint32_t     g_baseDone = 0, g_printStartMs = 0;

// Choose printer screen.
PrinterCandidate g_cands[kMaxCands];
size_t           g_nCands = 0;
size_t           g_pickTop = 0;     // first visible row
uint32_t         g_pickScanGen = 0;
uint32_t         g_pickSelGen = 0;
bool             g_pickScanning = false;
bool             g_pickChecking = false;
PrinterState g_printPs = PrinterState::Off;

// Pick date screen.
int g_pickDays = 1;   // remembered while powered
int g_pickToday = -1; // day the shown date was worked out from

// RGB LED (active-low).
uint32_t g_ledUntil = 0;

void led(bool r, bool g, bool b) {
#if defined(DS_BOARD_FNK0104B)
  const uint8_t v = cfg::kLedPixelLevel;
  rgbLedWrite(cfg::kLedPixelPin, r ? v : 0, g ? v : 0, b ? v : 0);
#else
  digitalWrite(cfg::kLedRed, r ? LOW : HIGH);
  digitalWrite(cfg::kLedGreen, g ? LOW : HIGH);
  digitalWrite(cfg::kLedBlue, b ? LOW : HIGH);
#endif
}

void ledFor(bool r, bool g, bool b, uint32_t ms) {
  led(r, g, b);
  g_ledUntil = ms ? millis() + ms : 0;
}

void toast(const char* msg, uint16_t color) {
  strlcpy(g_toast, msg, sizeof(g_toast));
  g_toastColor = color;
  g_toastUntil = millis() + cfg::kToastMs;
  ++g_toastGen;
}

void text(const char* s, int x, int y, const lgfx::IFont* f, uint16_t fg,
          textdatum_t datum = textdatum_t::middle_center) {
  lcd.setFont(f);
  lcd.setTextSize(1);
  lcd.setTextColor(fg);
  lcd.setTextDatum(datum);
  lcd.drawString(s, x, y);
}

void drawButton(const Button& b, const char* l1, const char* l2, uint16_t fill, uint16_t fg,
                const lgfx::IFont* f1, const lgfx::IFont* f2 = &fonts::FreeSans9pt7b) {
  lcd.fillRoundRect(b.x, b.y, b.w, b.h, 8, fill);
  const int cx = b.x + b.w / 2;
  const int cy = b.y + b.h / 2;
  if (l2 && *l2) {
    text(l1, cx, cy - b.h / 6 - 2, f1, fg);
    text(l2, cx, cy + b.h / 4, f2, fg == kText ? kText : fg);
  } else {
    text(l1, cx, cy, f1, fg);
  }
}

const Button* findButton(const Button* list, size_t n, uint8_t id) {
  for (size_t i = 0; i < n; ++i)
    if (list[i].id == id) return &list[i];
  return nullptr;
}

uint8_t hitTest(int32_t x, int32_t y) {
  const Button* list = nullptr;
  size_t n = 0;
  switch (g_screen) {
    case Screen::Main:     list = kMainBtns;   n = sizeof(kMainBtns) / sizeof(Button);   break;
    case Screen::Settings: list = kSetBtns;    n = sizeof(kSetBtns) / sizeof(Button);    break;
    case Screen::Portal:   list = kPortalBtns; n = sizeof(kPortalBtns) / sizeof(Button); break;
    case Screen::Printing: return kNone;
    case Screen::Picker:
      if (!g_pickScanning && !g_pickChecking) {
        for (int i = 0; i < kPickRows && g_pickTop + i < g_nCands; ++i) {
          const int ry = kRowY0 + i * kRowH;
          if (x >= 8 && x < 8 + kRowW && y >= ry && y < ry + kRowH - 2) return uint8_t(kRow0 + i);
        }
        for (const Button& b : kPickArrows) {
          if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.id;
        }
      }
      list = kPickBtns;
      n    = sizeof(kPickBtns) / sizeof(Button);
      break;
    case Screen::DatePick:
      list = kDateBtns;
      n    = sizeof(kDateBtns) / sizeof(Button);
      break;
  }
  for (size_t i = 0; i < n; ++i) {
    const Button& b = list[i];
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.id;
  }
  return kNone;
}

uint16_t printerColor(PrinterState ps) {
  switch (ps) {
    case PrinterState::Ready:
    case PrinterState::Printing: return kGood;
    case PrinterState::NotFound: return kBad;
    default:                     return kWarn;
  }
}

// ---------------------------------------------------------------- calibration
#if DS_TOUCH_NEEDS_CALIBRATION
void runCalibration() {
  lcd.fillScreen(TFT_BLACK);
  text("Touch calibration", 160, 90, &fonts::FreeSansBold12pt7b, TFT_WHITE);
  text("Tap each arrow as it appears", 160, 130, &fonts::FreeSans9pt7b, TFT_WHITE);
  delay(1500);
  uint16_t cal[8];
  lcd.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 16);
  lcd.setTouchCalibrate(cal);
  settings::saveTouchCal(cal);
  int32_t x, y;
  while (lcd.getTouch(&x, &y)) delay(20);  // wait for release
}
#endif

// ---------------------------------------------------------------- main screen
void drawHeader(const struct tm& now, bool tvalid) {
  lcd.fillRect(0, 0, 320, 28, kPanel);
  char buf[24];
  if (tvalid) {
    int h = now.tm_hour % 12;
    if (h == 0) h = 12;
    snprintf(buf, sizeof(buf), "%d:%02d %s", h, now.tm_min, now.tm_hour < 12 ? "AM" : "PM");
  } else {
    strlcpy(buf, "--:--", sizeof(buf));
  }
  text(buf, 8, 14, &fonts::FreeSansBold9pt7b, kText, textdatum_t::middle_left);

  const PrinterState ps = g_printer->state();
  const char* pt = printerStateText(ps);
  lcd.setFont(&fonts::FreeSans9pt7b);
  const int w = lcd.textWidth(pt);
  text(pt, 286, 14, &fonts::FreeSans9pt7b, kText, textdatum_t::middle_right);
  lcd.fillCircle(286 - w - 9, 14, 4, printerColor(ps));

  const uint16_t wc = net::online() ? kGood : (net::mode() == net::Mode::Connecting ? kWarn : kBad);
  lcd.fillRect(296, 18, 4, 4, wc);
  lcd.fillRect(302, 13, 4, 9, wc);
  lcd.fillRect(308, 8, 4, 14, wc);
}

void drawMainButtons(time_t now, bool enabled) {
  const SettingsData s = settings::get();
  struct tm t;
  localtime_r(&now, &t);
  char l2[32];

  const uint16_t big = enabled ? kAccent : kDisabled;
  const uint16_t fg  = enabled ? kText : kMuted;
  if (net::timeValid()) {
    snprintf(l2, sizeof(l2), "%s, ", label::dayName(t));
    const size_t len = strlen(l2);
    label::formatShort(t, l2 + len, sizeof(l2) - len);
    // "Thursday, Thu Dec 18" -> "Thursday, Dec 18"
    char* p = l2 + len;
    if (strlen(p) > 4) memmove(p, p + 4, strlen(p + 4) + 1);
  } else {
    strlcpy(l2, "Waiting for time", sizeof(l2));
  }
  drawButton(kMainBtns[kMainToday], "TODAY", l2, big, fg, &fonts::FreeSansBold24pt7b, &fonts::FreeSans12pt7b);
  drawButton(kMainBtns[kMainPick], "PICK", "DATE", enabled ? kKey : kDisabled, fg, &fonts::FreeSansBold12pt7b,
             &fonts::FreeSansBold12pt7b);

  for (int i = 0; i < cfg::kUseByButtons; ++i) {
    char l1[16];
    snprintf(l1, sizeof(l1), "+%u %s", unsigned(s.useBy[i]), s.useBy[i] == 1 ? "day" : "days");
    if (net::timeValid()) {
      struct tm ub;
      const time_t u = label::addDays(now, s.useBy[i]);
      localtime_r(&u, &ub);
      label::formatShort(ub, l2, sizeof(l2));
    } else {
      l2[0] = 0;
    }
    drawButton(kMainBtns[kMainUse0 + i], l1, l2, enabled ? kKey : kDisabled, fg, &fonts::FreeSansBold12pt7b);
  }
}

void drawFooter(PrinterState ps, bool tvalid) {
  lcd.fillRect(0, 206, 230, 34, kBg);
  const char* msg = "";
  uint16_t color = kMuted;
  if (g_toast[0]) {
    msg   = g_toast;
    color = g_toastColor;
  } else if (net::mode() == net::Mode::Connecting) {
    msg = "Joining Wi-Fi...";
  } else if (!tvalid) {
    msg = "Getting network time...";
  } else if (ps == PrinterState::NotFound) {
    msg   = "Turn on the M110";
    color = kWarn;
  }
  if (msg[0]) {
    text(msg, 10, 224, &fonts::FreeSans9pt7b, color, textdatum_t::middle_left);
  } else {
    text("DatePip", 10, 223, &fonts::FreeSansBold12pt7b, kAccent, textdatum_t::middle_left);
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    const int x = 10 + lcd.textWidth("DatePip") + 8;
    text(DS_FW_VERSION, x, 225, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_left);
  }
  drawButton(kMainBtns[kMainSetup], "SETUP", nullptr, kPanel, kText, &fonts::FreeSansBold9pt7b);
}

void updateMain(bool full) {
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);

  MainSig s;
  s.tvalid = net::timeValid();
  s.minute = t.tm_hour * 60 + t.tm_min;
  s.day    = t.tm_year * 400 + t.tm_yday;
  s.ps     = g_printer->state();
  s.nm     = net::mode();
  s.busy   = g_printer->busy();
  s.toast  = g_toastGen;

  const bool enabled = s.tvalid && !s.busy;
  if (full) {
    lcd.fillScreen(kBg);
    drawHeader(t, s.tvalid);
    drawMainButtons(now, enabled);
    drawFooter(s.ps, s.tvalid);
  } else {
    if (s.minute != g_sig.minute || s.ps != g_sig.ps || s.nm != g_sig.nm || s.tvalid != g_sig.tvalid)
      drawHeader(t, s.tvalid);
    if (s.day != g_sig.day || s.tvalid != g_sig.tvalid || s.busy != g_sig.busy)
      drawMainButtons(now, enabled);
    if (s.toast != g_sig.toast || s.nm != g_sig.nm || s.tvalid != g_sig.tvalid || s.ps != g_sig.ps)
      drawFooter(s.ps, s.tvalid);
  }
  g_sig = s;
}

// ---------------------------------------------------------------- printing
void drawPrintStatus(PrinterState ps) {
  lcd.fillRect(0, 196, 320, 44, kBg);
  text(printerStateText(ps), 160, 214, &fonts::FreeSans12pt7b, printerColor(ps));
}

void startPrint(uint8_t useByDays) {
  if (!net::timeValid()) {
    toast("Waiting for network time", kWarn);
    return;
  }
  if (g_printer->busy()) {
    toast("Printer is busy", kWarn);
    return;
  }

  LabelSpec spec;
  spec.made      = time(nullptr);
  spec.useByDays = useByDays;
  label::render(spec);
  LabelBitmap* bmp = label::pack();
  if (!bmp) {
    toast("Out of memory", kBad);
    return;
  }
  if (!g_printer->submit(bmp, settings::get().density)) {
    LabelBitmap::destroy(bmp);
    toast("Printer is busy", kWarn);
    return;
  }

  g_baseDone     = g_printer->jobsDone();
  g_printStartMs = millis();
  g_printPs      = g_printer->state();
  g_screen       = Screen::Printing;
  ledFor(false, false, true, 0);

  lcd.fillScreen(kBg);
  text(useByDays ? "Printing use-by label" : "Printing today's label", 160, 24,
       &fonts::FreeSansBold12pt7b, kText);
  lcd.drawRect(79, 59, 162, 122, kMuted);
  label::canvas().pushRotateZoom(&lcd, 160, 120, 0, 0.5f, 0.5f);
  drawPrintStatus(g_printPs);
}

void loopPrinting() {
  const PrinterState ps = g_printer->state();
  if (ps != g_printPs) {
    g_printPs = ps;
    drawPrintStatus(ps);
  }
  if (g_printer->jobsDone() != g_baseDone) {
    switch (g_printer->lastResult()) {
      case PrintResult::Confirmed:
        ledFor(false, true, false, 1500);
        toast("Printed", kGood);
        break;
      case PrintResult::Unconfirmed:
        ledFor(true, true, false, 4000);
        toast("Sent, not confirmed", kWarn);
        break;
      case PrintResult::Cancelled:
        ledFor(true, false, false, 4000);
        toast("Printer cancelled the job", kBad);
        break;
      default:
        ledFor(true, false, false, 4000);
        toast("Print failed - is the M110 on?", kBad);
        break;
    }
  } else if (millis() - g_printStartMs > cfg::kPrintTimeoutMs) {
    ledFor(true, true, false, 4000);
    toast("Printer did not respond", kWarn);
  } else {
    return;
  }
  g_screen     = Screen::Main;
  g_fullRedraw = true;
}

// ---------------------------------------------------------------- settings
void drawDensity() {
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", unsigned(settings::get().density));
  lcd.fillRect(205, 36, 52, 44, kBg);
  text(buf, 231, 58, &fonts::FreeSansBold18pt7b, kText);
}

void drawSettings() {
  const SettingsData s = settings::get();
  lcd.fillScreen(kBg);
  lcd.fillRect(0, 0, 320, 28, kPanel);
  text("Setup", 8, 14, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);
  String info = "FW " DS_FW_VERSION "   IP " + net::ip();
  text(info.c_str(), 312, 14, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_right);

  text("Darkness", 10, 58, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);
  drawButton(kSetBtns[0], "-", nullptr, kKey, kText, &fonts::FreeSansBold18pt7b);
  drawButton(kSetBtns[1], "+", nullptr, kKey, kText, &fonts::FreeSansBold18pt7b);
  drawDensity();

  drawButton(kSetBtns[2], "Test print", nullptr, kAccent, kText, &fonts::FreeSansBold12pt7b);
  drawButton(kSetBtns[3], "Choose printer", s.printerAddr.isEmpty() ? "auto-detect" : s.printerAddr.c_str(),
             kKey, kText, &fonts::FreeSansBold9pt7b, &fonts::Font2);
  drawButton(kSetBtns[4], "Wi-Fi setup", nullptr, kKey, kText, &fonts::FreeSansBold12pt7b);
  drawButton(kSetBtns[5], DS_TOUCH_NEEDS_CALIBRATION ? "Calibrate" : "Restart", nullptr, kKey, kText,
             &fonts::FreeSansBold12pt7b);
  drawButton(kSetBtns[6], "Flip screen", nullptr, kKey, kText, &fonts::FreeSansBold12pt7b);
  drawButton(kSetBtns[7], "Back", nullptr, kPanel, kText, &fonts::FreeSansBold12pt7b);
}

// ---------------------------------------------------------------- choose printer
void drawPickerTitle(const char* status, uint16_t color) {
  lcd.fillRect(0, 0, 320, 28, kPanel);
  text("Choose printer", 8, 14, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);
  text(status, 312, 14, &fonts::FreeSans9pt7b, color, textdatum_t::middle_right);
}

void drawPickerList() {
  lcd.fillRect(0, 28, 320, 176, kBg);
  if (g_pickScanning) {
    text("Scanning for 6 seconds...", 160, 100, &fonts::FreeSans12pt7b, kMuted);
    text("Printer on? Phone app closed?", 160, 132, &fonts::FreeSans9pt7b, kMuted);
    return;
  }
  if (g_nCands == 0) {
    text("Nothing found.", 160, 90, &fonts::FreeSansBold12pt7b, kText);
    text("Turn the printer on, close the", 160, 124, &fonts::FreeSans9pt7b, kMuted);
    text("phone app, then tap Rescan.", 160, 146, &fonts::FreeSans9pt7b, kMuted);
    return;
  }
  const String saved = settings::get().printerAddr;
  for (int i = 0; i < kPickRows && g_pickTop + i < g_nCands; ++i) {
    const PrinterCandidate& c = g_cands[g_pickTop + i];
    const int y = kRowY0 + i * kRowH;
    const bool isSaved = saved.length() && saved.equalsIgnoreCase(c.addr);
    lcd.fillRoundRect(8, y, kRowW, kRowH - 4, 6, isSaved ? kAccent : kKey);
    const uint16_t dot = c.score >= 2 ? kGood : (c.score == 1 ? kWarn : kMuted);
    lcd.fillCircle(20, y + (kRowH - 4) / 2, 5, dot);
    // Shorten the name until it clears the address column.
    char name[25];
    strlcpy(name, c.name, sizeof(name));
    lcd.setFont(&fonts::Font2);
    const int addrW = lcd.textWidth(c.addr);
    lcd.setFont(&fonts::FreeSansBold9pt7b);
    const int maxNameW = kRowW - 6 - addrW - 10 - 24;
    size_t len = strlen(name);
    while (len > 1 && lcd.textWidth(name) > maxNameW) {
      name[--len] = 0;
      if (len > 2) {
        name[len - 1] = '.';
        name[len - 2] = '.';
      }
    }
    text(name, 32, y + (kRowH - 4) / 2, &fonts::FreeSansBold9pt7b, kText, textdatum_t::middle_left);
    text(c.addr, 8 + kRowW - 6, y + (kRowH - 4) / 2, &fonts::Font2, isSaved ? kText : kMuted,
         textdatum_t::middle_right);
  }

  // Scroll arrows and position.
  const bool canUp   = g_pickTop > 0;
  const bool canDown = g_pickTop + kPickRows < g_nCands;
  for (int k = 0; k < 2; ++k) {
    const Button& b = kPickArrows[k];
    const bool on = k == 0 ? canUp : canDown;
    lcd.fillRoundRect(b.x, b.y, b.w, b.h, 6, on ? kKey : kPanel);
    const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    const uint16_t c = on ? kText : kDisabled;
    if (k == 0) lcd.fillTriangle(cx - 10, cy + 6, cx + 10, cy + 6, cx, cy - 8, c);
    else        lcd.fillTriangle(cx - 10, cy - 6, cx + 10, cy - 6, cx, cy + 8, c);
  }
  char pos[16];
  const size_t last = std::min(g_nCands, g_pickTop + kPickRows);
  snprintf(pos, sizeof(pos), "%u-%u", unsigned(g_pickTop + 1), unsigned(last));
  text(pos, 293, 112, &fonts::Font2, kMuted);
  snprintf(pos, sizeof(pos), "of %u", unsigned(g_nCands));
  text(pos, 293, 124, &fonts::Font2, kMuted);
}

void drawPicker() {
  lcd.fillScreen(kBg);
  drawPickerTitle(g_pickScanning ? "scanning" : "", kMuted);
  drawPickerList();
  drawButton(kPickBtns[0], "Rescan", nullptr, kKey, kText, &fonts::FreeSansBold9pt7b);
  drawButton(kPickBtns[1], "Auto", nullptr, kKey, kText, &fonts::FreeSansBold9pt7b);
  drawButton(kPickBtns[2], "Back", nullptr, kPanel, kText, &fonts::FreeSansBold9pt7b);
}

void startPickerScan() {
  g_pickScanning = true;
  g_nCands       = 0;
  g_pickScanGen  = g_printer->scanGeneration();
  g_printer->requestScan();
}

void enterPicker() {
  g_screen       = Screen::Picker;
  g_pickChecking = false;
  startPickerScan();
  drawPicker();
}

void loopPicker() {
  if (g_pickScanning && g_printer->scanGeneration() != g_pickScanGen) {
    g_pickScanning = false;
    g_nCands       = g_printer->scanResults(g_cands, kMaxCands);
    g_pickTop      = 0;
    char buf[24];
    snprintf(buf, sizeof(buf), "%u found", unsigned(g_nCands));
    drawPickerTitle(buf, kMuted);
    drawPickerList();
  }
  if (g_pickChecking && g_printer->selectGeneration() != g_pickSelGen) {
    g_pickChecking = false;
    switch (g_printer->selectResult()) {
      case SelectResult::Verified:
        drawPickerTitle("Verified", kGood);
        ledFor(false, true, false, 1500);
        break;
      case SelectResult::NotPrinter:
        drawPickerTitle("Not a printer", kBad);
        ledFor(true, false, false, 3000);
        break;
      default:
        drawPickerTitle("No connection", kBad);
        ledFor(true, false, false, 3000);
        break;
    }
    drawPickerList();
  }
}

void pickRow(size_t visibleRow) {
  const size_t i = g_pickTop + visibleRow;
  if (i >= g_nCands) return;
  g_pickSelGen   = g_printer->selectGeneration();
  g_pickChecking = true;
  g_printer->select(g_cands[i]);
  drawPickerTitle("Checking...", kWarn);
  const int y = kRowY0 + int(visibleRow) * kRowH;
  lcd.drawRoundRect(8, y, kRowW, kRowH - 4, 6, kText);
}

void scrollPicker(int delta) {
  if (g_nCands <= size_t(kPickRows)) return;
  const int maxTop = int(g_nCands) - kPickRows;
  const int top    = std::max(0, std::min(maxTop, int(g_pickTop) + delta));
  if (size_t(top) == g_pickTop) return;
  g_pickTop = size_t(top);
  drawPickerList();
}

// ---------------------------------------------------------------- pick date
void drawDateValue() {
  lcd.fillRect(90, 36, 140, 80, kBg);
  lcd.fillRect(0, 120, 320, 44, kBg);
  char big[12];
  if (g_pickDays == 0) {
    text("Today", 160, 66, &fonts::FreeSansBold18pt7b, kText);
  } else {
    snprintf(big, sizeof(big), "+%d", g_pickDays);
    text(big, 160, 62, &fonts::FreeSansBold24pt7b, kText);
    text(g_pickDays == 1 ? "day" : "days", 160, 100, &fonts::FreeSans9pt7b, kMuted);
  }
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  g_pickToday = t.tm_yday;
  const time_t when = label::addDays(now, g_pickDays);
  localtime_r(&when, &t);
  char line[40];
  snprintf(line, sizeof(line), "%s, ", label::dayName(t));
  const size_t len = strlen(line);
  label::formatLong(t, line + len, sizeof(line) - len);
  text(line, 160, 142, &fonts::FreeSansBold12pt7b, g_pickDays ? kText : kMuted);
  drawButton(kDateBtns[3], g_pickDays ? "PRINT USE BY" : "PRINT DATE", nullptr, kAccent, kText,
             &fonts::FreeSansBold12pt7b);
}

void drawDatePick() {
  lcd.fillScreen(kBg);
  lcd.fillRect(0, 0, 320, 28, kPanel);
  text("Pick a date", 8, 14, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);
  text("hold to repeat", 312, 14, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_right);
  drawButton(kDateBtns[0], "-", nullptr, kKey, kText, &fonts::FreeSansBold24pt7b);
  drawButton(kDateBtns[1], "+", nullptr, kKey, kText, &fonts::FreeSansBold24pt7b);
  drawButton(kDateBtns[2], "Back", nullptr, kPanel, kText, &fonts::FreeSansBold12pt7b);
  drawDateValue();
}

void stepDate(int delta) {
  const int v = std::max(0, std::min(int(cfg::kMaxUseByDays), g_pickDays + delta));
  if (v == g_pickDays) return;
  g_pickDays = v;
  drawDateValue();
}

void loopDatePick() {
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  if (t.tm_yday != g_pickToday) drawDateValue();  // midnight passed
}

// ---------------------------------------------------------------- portal
void drawPortal() {
  lcd.fillScreen(kBg);
  lcd.fillRect(0, 0, 320, 28, kPanel);
  text("Wi-Fi setup", 8, 14, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);

  const String& ssid = net::apSsid();
  const String& pass = net::apPassword();
  const String qr = "WIFI:T:WPA;S:" + ssid + ";P:" + pass + ";;";
  lcd.fillRect(6, 36, 148, 148, TFT_WHITE);
  lcd.qrcode(qr.c_str(), 10, 40, 140);

  text("1. Scan, or join:", 164, 46, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_left);
  text(ssid.c_str(), 164, 68, &fonts::FreeSansBold9pt7b, kText, textdatum_t::middle_left);
  text("Password:", 164, 96, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_left);
  text(pass.c_str(), 164, 118, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);
  text("2. Then open:", 164, 148, &fonts::FreeSans9pt7b, kMuted, textdatum_t::middle_left);
  text("192.168.4.1", 164, 170, &fonts::FreeSansBold12pt7b, kText, textdatum_t::middle_left);

  const String& reason = net::portalReason();
  if (reason.length()) text(reason.c_str(), 10, 220, &fonts::FreeSans9pt7b, kWarn, textdatum_t::middle_left);
  if (settings::hasWifi()) drawButton(kPortalBtns[0], "Cancel", nullptr, kKey, kText, &fonts::FreeSansBold9pt7b);
}

// ---------------------------------------------------------------- actions
void enterSettings() {
  g_screen = Screen::Settings;
  drawSettings();
}

void onButton(uint8_t id) {
  const SettingsData s = settings::get();
  switch (id) {
    case kToday: startPrint(0); break;
    case kUse0:  startPrint(s.useBy[0]); break;
    case kUse1:  startPrint(s.useBy[1]); break;
    case kUse2:  startPrint(s.useBy[2]); break;
    case kSetup: enterSettings(); break;
    case kPickDate:
      if (!net::timeValid()) {
        toast("Waiting for network time", kWarn);
        break;
      }
      g_screen = Screen::DatePick;
      drawDatePick();
      break;
    case kDateMinus: stepDate(-1); break;
    case kDatePlus:  stepDate(+1); break;
    case kDatePrint: startPrint(uint8_t(g_pickDays)); break;
    case kDateBack:
      g_screen     = Screen::Main;
      g_fullRedraw = true;
      break;
    case kPickUp:   scrollPicker(-1); break;
    case kPickDown: scrollPicker(+1); break;

    case kDensDown:
      if (s.density > 1) settings::saveDensity(s.density - 1);
      drawDensity();
      break;
    case kDensUp:
      if (s.density < 15) settings::saveDensity(s.density + 1);
      drawDensity();
      break;
    case kTest:
      startPrint(0);
      break;
    case kChoose:
      enterPicker();
      break;
    case kRescan:
      if (!g_pickScanning && !g_pickChecking) {
        startPickerScan();
        drawPicker();
      }
      break;
    case kAuto:
      if (!g_pickChecking) {
        g_printer->forget();
        drawPickerTitle("Auto on", kGood);
        delay(300);  // let the printer task clear the saved address first
        drawPickerList();
      }
      break;
    case kPickBack:
      enterSettings();
      break;
    case kWifi:
      net::startPortal("Enter new Wi-Fi details");
      g_screen = Screen::Portal;
      drawPortal();
      break;
    case kCal:
#if DS_TOUCH_NEEDS_CALIBRATION
      runCalibration();
      enterSettings();
#else
      ESP.restart();
#endif
      break;
    case kFlip:
      settings::saveFlip(!s.flipScreen);
      lcd.setRotation(s.flipScreen ? 1 : 3);
      enterSettings();
      break;
    case kBack:
      g_screen     = Screen::Main;
      g_fullRedraw = true;
      break;
    case kCancelPortal:
      ESP.restart();
      break;
    default:
      if (id >= kRow0 && id < kRow0 + kPickRows) pickRow(size_t(id - kRow0));
      break;
  }
}

bool isRepeatable(uint8_t id) {
  return id == kDateMinus || id == kDatePlus || id == kPickUp || id == kPickDown;
}

void handleTouch() {
  int32_t x, y;
  const bool down = lcd.getTouch(&x, &y) > 0;
  const uint32_t now = millis();

  if (down) {
    g_upCount     = 0;
    g_lastTouchMs = now;
    if (g_dim) {
      lcd.setBrightness(cfg::kBrightnessFull);
      g_dim     = false;
      g_swallow = true;  // the wake-up touch does not press a button
    }
    if (!g_down) {
      g_down  = true;
      g_downX = x;
      g_downY = y;
      // -/+ and scroll arrows act on press and repeat while held.
      const uint8_t id = g_swallow ? uint8_t(kNone) : hitTest(x, y);
      if (isRepeatable(id)) {
        g_repeatId     = id;
        g_repeatCount  = 0;
        g_nextRepeatMs = now + 450;
        onButton(id);
      }
    } else if (g_repeatId && int32_t(now - g_nextRepeatMs) >= 0 && hitTest(x, y) == g_repeatId) {
      onButton(g_repeatId);
      if (g_repeatCount < 255) ++g_repeatCount;
      g_nextRepeatMs = now + (g_repeatCount > 8 ? 60 : 140);
    }
    g_lastX = x;
    g_lastY = y;
    return;
  }

  // Resistive panels drop out briefly mid-press; require 3 clean "up" reads.
  if (g_down && ++g_upCount >= 3) {
    g_down = false;
    if (g_swallow) {
      g_swallow = false;
    } else if (g_repeatId) {
      g_repeatId = 0;  // already acted on press
    } else {
      const uint8_t a = hitTest(g_downX, g_downY);
      if (a != kNone && a == hitTest(g_lastX, g_lastY)) onButton(a);
    }
  }

  if (!g_dim && g_screen != Screen::Printing && g_screen != Screen::Portal &&
      now - g_lastTouchMs > cfg::kDimAfterMs) {
    if (g_screen != Screen::Main) {
      g_screen     = Screen::Main;
      g_fullRedraw = true;
    }
    lcd.setBrightness(cfg::kBrightnessDim);
    g_dim = true;
  }
}

}  // namespace

namespace ui {

void begin(LabelPrinter* printer) {
  g_printer = printer;
#if !defined(DS_BOARD_FNK0104B)
  pinMode(cfg::kLedRed, OUTPUT);
  pinMode(cfg::kLedGreen, OUTPUT);
  pinMode(cfg::kLedBlue, OUTPUT);
#endif
  led(false, false, false);

  SettingsData s = settings::get();
  lcd.init();
  lcd.setRotation(s.flipScreen ? 3 : 1);
  lcd.setBrightness(cfg::kBrightnessFull);
  lcd.fillScreen(kBg);
  text("DatePip", 160, 96, &fonts::FreeSansBold24pt7b, kText);
  text("FW " DS_FW_VERSION "  -  " DS_BOARD_NAME, 160, 140, &fonts::FreeSans9pt7b, kMuted);

#if DS_TOUCH_NEEDS_CALIBRATION
  if (s.touchCalValid) lcd.setTouchCalibrate(s.touchCal);
  text("Hold the screen now to recalibrate touch", 160, 206, &fonts::FreeSans9pt7b, kMuted);

  bool hold = false;
  const uint32_t t0 = millis();
  while (millis() - t0 < 1500) {
    int32_t x, y;
    if (lcd.getTouch(&x, &y)) {
      hold = true;
      break;
    }
    delay(20);
  }
  if (!s.touchCalValid || hold) runCalibration();
#else
  delay(1200);  // show the splash briefly
#endif

  g_lastTouchMs = millis();
  g_fullRedraw  = true;
}

void loop() {
  if (g_ledUntil && int32_t(millis() - g_ledUntil) >= 0) {
    led(false, false, false);
    g_ledUntil = 0;
  }
  if (g_toastUntil && int32_t(millis() - g_toastUntil) >= 0) {
    g_toast[0]   = 0;
    g_toastUntil = 0;
    ++g_toastGen;
  }

  // Setup mode can start from boot (no Wi-Fi saved) or from the settings screen.
  if (net::mode() == net::Mode::Portal && g_screen != Screen::Portal) {
    g_screen = Screen::Portal;
    lcd.setBrightness(cfg::kBrightnessFull);
    g_dim = false;
    drawPortal();
  }

  handleTouch();

  switch (g_screen) {
    case Screen::Main:
      updateMain(g_fullRedraw);
      g_fullRedraw = false;
      break;
    case Screen::Printing:
      loopPrinting();
      break;
    case Screen::Picker:
      loopPicker();
      break;
    case Screen::DatePick:
      loopDatePick();
      break;
    case Screen::Settings:
    case Screen::Portal:
      break;
  }
}

}  // namespace ui
