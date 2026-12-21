// =============================================================================
//  DatePip Rev 4 — Printer.h
//  Revision: 4.3.2
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Printer abstraction. The UI only talks to LabelPrinter, so a different
//  printer (for example a Brother QL over TCP 9100) is a new class that
//  implements this interface; nothing in the UI or label code changes.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.2  2026-12-19  Print results are now reported as Confirmed /
//                     Unconfirmed / Cancelled / Failed instead of a bare
//                     printed/failed count. Added printer scan and manual
//                     selection (PrinterCandidate, requestScan, select).
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <Arduino.h>

#include <new>

// 1 bit per pixel, MSB = leftmost pixel, bit set = black dot.
struct LabelBitmap {
  uint16_t widthBytes = 0;
  uint16_t height     = 0;
  uint8_t* data       = nullptr;

  size_t size() const { return size_t(widthBytes) * height; }

  static LabelBitmap* create(uint16_t widthBytes, uint16_t height) {
    auto* b = new (std::nothrow) LabelBitmap();
    if (!b) return nullptr;
    b->widthBytes = widthBytes;
    b->height     = height;
    b->data       = static_cast<uint8_t*>(calloc(b->size(), 1));
    if (!b->data) {
      delete b;
      return nullptr;
    }
    return b;
  }

  static void destroy(LabelBitmap* b) {
    if (!b) return;
    free(b->data);
    delete b;
  }
};

enum class PrinterState : uint8_t {
  Off,         // begin() not called (e.g. Wi-Fi setup mode)
  Searching,   // scanning for a printer
  Connecting,  // connecting to / verifying a device
  Ready,       // connected to a verified printer, idle
  Printing,    // job in progress
  NotFound,    // last attempt failed; will retry with back-off
};

enum class PrintResult : uint8_t {
  None,
  Confirmed,    // printer reported the page complete
  Unconfirmed,  // data sent, but the printer never confirmed
  Cancelled,    // printer reported the job cancelled or rejected
  Failed,       // could not connect or the send failed
};

enum class SelectResult : uint8_t {
  None,
  Checking,
  Verified,     // device answered as a Phomemo printer and is now saved
  NotPrinter,   // connected, but it did not answer like a Phomemo printer
  NoConnect,    // could not connect
};

// One nearby BLE device from a scan, for the Choose printer screen.
struct PrinterCandidate {
  char    name[25] = "";
  char    addr[18] = "";
  uint8_t addrType = 0;
  int8_t  rssi     = -128;
  uint8_t score    = 0;   // 3 model name, 2 Phomemo serial, 1 service only, 0 other
};

class LabelPrinter {
 public:
  virtual ~LabelPrinter() = default;

  virtual bool begin() = 0;

  // Queue a bitmap. On success the printer takes ownership and frees it.
  // On failure (already busy, not started) ownership stays with the caller.
  virtual bool submit(LabelBitmap* bitmap, uint8_t density) = 0;

  virtual PrinterState state() const = 0;
  virtual bool busy() const = 0;

  // jobsDone() increments once per finished job; lastResult() says how it went.
  virtual uint32_t    jobsDone() const = 0;
  virtual PrintResult lastResult() const = 0;

  // Printer selection.
  virtual void     requestScan() = 0;
  virtual bool     scanning() const = 0;
  virtual uint32_t scanGeneration() const = 0;   // increments when a scan finishes
  virtual size_t   scanResults(PrinterCandidate* out, size_t max) const = 0;
  virtual void     select(const PrinterCandidate& c) = 0;
  virtual uint32_t selectGeneration() const = 0; // increments when a selection is decided
  virtual SelectResult selectResult() const = 0;

  // Forget the saved printer and discover again automatically.
  virtual void forget() = 0;

  virtual const char* modelName() const = 0;
};

const char* printerStateText(PrinterState s);
