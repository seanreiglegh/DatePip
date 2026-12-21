// =============================================================================
//  DatePip Rev 4 — Label.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Renders a label into an off-screen sprite (also used for the on-screen
//  preview) and packs it into the printer's 1bpp format.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <time.h>

#include "Lcd.h"
#include "Printer.h"

struct LabelSpec {
  time_t  made      = 0;   // local "today"
  uint8_t useByDays = 0;   // 0 = date-only label
};

namespace label {

bool begin();                          // allocates the sprite
void render(const LabelSpec& spec);    // draws into the sprite
LabelBitmap* pack();                   // new 1bpp bitmap from the sprite
lgfx::LGFX_Sprite& canvas();

// Text helpers shared with the UI.
void formatShort(const struct tm& t, char* out, size_t n);   // "Thu Dec 18"
void formatLong(const struct tm& t, char* out, size_t n);    // "Dec 18, 2026"
const char* dayName(const struct tm& t);                     // "Thursday"
time_t addDays(time_t base, int days);                       // DST-safe

}  // namespace label
