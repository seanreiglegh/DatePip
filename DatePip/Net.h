// =============================================================================
//  DatePip Rev 4 — Net.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Wi-Fi station mode, SNTP time, and a setup portal.
//  The portal runs only in setup mode: a WPA2 access point whose random
//  password is shown on the device screen. In normal operation no web server
//  is listening.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <Arduino.h>

namespace net {

enum class Mode : uint8_t { Off, Connecting, Online, Portal };

void begin();            // station mode if Wi-Fi is saved, otherwise portal
void loop();             // call often
void startPortal(const char* reason = nullptr);

Mode   mode();
bool   online();
bool   timeValid();      // SNTP has set a plausible clock
String ip();

// Portal details for the on-screen instructions.
const String& apSsid();
const String& apPassword();
const String& portalReason();
bool          restartPending();

}  // namespace net
