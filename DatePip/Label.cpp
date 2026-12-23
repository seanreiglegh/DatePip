// =============================================================================
//  DatePip Rev 4 — Label.cpp
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Layouts (320 x 240 dots = 40 x 30 mm):
//    Today:      weekday / "Dec 18, 2026"            (no caption)
//    Use-by:     "Fri Dec 18" / inverted USE BY band / big date / "+N days"
//  Only pure black and white are drawn (GFX fonts are not anti-aliased), so
//  packing is an exact white / not-white test with no dithering.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 "+1 day" instead of "+1 days".
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.3  2026-12-19  Removed the printed border from both layouts.
//    4.1  2026-12-19  Removed the "MADE" caption from both layouts; today's
//                     label is now weekday + date, larger. Sprite uses PSRAM
//                     when the board has it.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#include "Label.h"

#include "Config.h"

namespace {

lgfx::LGFX_Sprite g_canvas;
bool              g_ready = false;

constexpr const char* kDays[]   = {"Sunday", "Monday", "Tuesday", "Wednesday",
                                   "Thursday", "Friday", "Saturday"};
constexpr const char* kDays3[]  = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

constexpr int W = cfg::kLabelWidthPx;
constexpr int H = cfg::kLabelHeightPx;
constexpr int kMaxTextW = W - 24;

// Draw centred text, scaling the font down until it fits the width.
void drawFit(const lgfx::IFont* font, const char* text, int y, uint16_t fg) {
  static constexpr float kScales[] = {1.4f, 1.2f, 1.0f, 0.85f, 0.7f};
  g_canvas.setFont(font);
  g_canvas.setTextColor(fg);
  for (float s : kScales) {
    g_canvas.setTextSize(s);
    if (g_canvas.textWidth(text) <= kMaxTextW) break;
  }
  g_canvas.drawString(text, W / 2, y);
  g_canvas.setTextSize(1.0f);
}

}  // namespace

namespace label {

bool begin() {
  if (g_ready) return true;
  g_canvas.setColorDepth(8);
  g_canvas.setPsram(psramFound());
  g_ready = g_canvas.createSprite(W, H) != nullptr;
  if (g_ready) g_canvas.setTextDatum(textdatum_t::middle_center);
  return g_ready;
}

lgfx::LGFX_Sprite& canvas() { return g_canvas; }

const char* dayName(const struct tm& t) { return kDays[t.tm_wday % 7]; }

void formatShort(const struct tm& t, char* out, size_t n) {
  snprintf(out, n, "%s %s %d", kDays3[t.tm_wday % 7], kMonths[t.tm_mon % 12], t.tm_mday);
}

void formatLong(const struct tm& t, char* out, size_t n) {
  snprintf(out, n, "%s %d, %d", kMonths[t.tm_mon % 12], t.tm_mday, t.tm_year + 1900);
}

time_t addDays(time_t base, int days) {
  struct tm t;
  localtime_r(&base, &t);
  t.tm_mday += days;
  t.tm_hour  = 12;  // noon avoids DST-transition edge cases
  t.tm_min   = 0;
  t.tm_sec   = 0;
  t.tm_isdst = -1;
  return mktime(&t);
}

void render(const LabelSpec& spec) {
  if (!g_ready) return;
  g_canvas.fillScreen(TFT_WHITE);

  struct tm made;
  localtime_r(&spec.made, &made);
  char buf[40];

  if (spec.useByDays == 0) {
    drawFit(&fonts::FreeSansBold18pt7b, dayName(made), 78, TFT_BLACK);
    formatLong(made, buf, sizeof(buf));
    drawFit(&fonts::FreeSansBold24pt7b, buf, 158, TFT_BLACK);
    return;
  }

  struct tm useBy;
  const time_t ub = addDays(spec.made, spec.useByDays);
  localtime_r(&ub, &useBy);

  formatShort(made, buf, sizeof(buf));
  drawFit(&fonts::FreeSans12pt7b, buf, 34, TFT_BLACK);

  g_canvas.fillRect(10, 58, W - 20, 50, TFT_BLACK);
  drawFit(&fonts::FreeSansBold18pt7b, "USE BY", 84, TFT_WHITE);

  formatShort(useBy, buf, sizeof(buf));
  drawFit(&fonts::FreeSansBold24pt7b, buf, 152, TFT_BLACK);

  snprintf(buf, sizeof(buf), "+%u %s", unsigned(spec.useByDays), spec.useByDays == 1 ? "day" : "days");
  drawFit(&fonts::FreeSans9pt7b, buf, 208, TFT_BLACK);
}

LabelBitmap* pack() {
  if (!g_ready) return nullptr;
  LabelBitmap* b = LabelBitmap::create(W / 8, H);
  if (!b) return nullptr;
  uint8_t* out = b->data;
  for (int y = 0; y < H; ++y) {
    for (int bx = 0; bx < W / 8; ++bx) {
      uint8_t v = 0;
      for (int bit = 0; bit < 8; ++bit) {
        if (g_canvas.readPixel(bx * 8 + bit, y) != 0xFFFF) v |= uint8_t(0x80 >> bit);
      }
      *out++ = v;
    }
  }
  return b;
}

}  // namespace label
