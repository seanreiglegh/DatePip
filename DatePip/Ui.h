// =============================================================================
//  DatePip Rev 4 — Ui.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Touch UI for the 320x240 CYD screen: main, printing, setup, Wi-Fi portal
//  and touch calibration screens. Runs entirely on the Arduino loop task.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include "Printer.h"

namespace ui {

void begin(LabelPrinter* printer);   // display, touch, calibration if needed
void loop();                         // call every few milliseconds

}  // namespace ui
