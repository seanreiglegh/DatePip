// =============================================================================
//  DatePip Rev 4 — PhomemoM110.h
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  Phomemo M110 driver over BLE (NimBLE-Arduino 2.x).
//
//  All BLE work runs in one FreeRTOS task so a slow scan or connect never
//  freezes the touchscreen. A device is only used after it answers a Phomemo
//  status query; a print only counts as printed when the printer reports the
//  page complete.
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 Rejections expire; saved printer needs repeated failures
//                     before it is cleared; dropLink() waits for the link to close.
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed DateStamp -> DatePip (header only).
//    4.2  2026-12-19  Verify the printer (status query) before saving or
//                     printing; wait for the page-complete report; scan and
//                     manual selection; remember rejected devices.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#pragma once

#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <string>
#include <vector>

#include "Printer.h"

class PhomemoM110 : public LabelPrinter {
 public:
  PhomemoM110() = default;

  bool begin() override;
  bool submit(LabelBitmap* bitmap, uint8_t density) override;
  PrinterState state() const override { return state_.load(); }
  bool busy() const override { return jobInFlight_.load(); }
  uint32_t    jobsDone() const override { return jobsDone_.load(); }
  PrintResult lastResult() const override { return lastResult_.load(); }

  void     requestScan() override { scanRequested_.store(true); }
  bool     scanning() const override { return scanning_.load(); }
  uint32_t scanGeneration() const override { return scanGen_.load(); }
  size_t   scanResults(PrinterCandidate* out, size_t max) const override;
  void     select(const PrinterCandidate& c) override;
  uint32_t selectGeneration() const override { return selectGen_.load(); }
  SelectResult selectResult() const override { return selectResult_.load(); }

  void forget() override { forgetRequested_.store(true); }
  const char* modelName() const override { return "Phomemo M110"; }

  // Called from the NimBLE host task.
  void onBleDisconnect(int reason);
  void onNotifyBytes(const uint8_t* data, size_t len);

 private:
  struct Job {
    LabelBitmap* bitmap;
    uint8_t      density;
  };
  enum class Attempt : uint8_t { Ok, NoConnect, NotPrinter };
  enum class Frame : uint8_t { None, Status, Complete, Cancelled };

  static void taskEntry(void* arg);
  void taskLoop();

  bool linkUp() const;
  bool connectPrinter();
  Attempt tryDevice(const NimBLEAddress& addr);
  bool bindCharacteristics();
  bool verifyPrinter();
  void dropLink();
  std::vector<PrinterCandidate> scanCandidates();
  bool isRejected(const std::string& addr);
  void unreject(const std::string& addr);
  void reject(const std::string& addr);

  PrintResult sendJob(const Job& job);
  bool write(const uint8_t* data, size_t len);
  void flushRx();
  Frame waitFrame(uint32_t timeoutMs, bool wantCompletion);

  QueueHandle_t                queue_  = nullptr;   // print jobs
  QueueHandle_t                rx_     = nullptr;   // notification bytes
  TaskHandle_t                 task_   = nullptr;
  SemaphoreHandle_t            mutex_  = nullptr;   // guards scan results + pending selection
  NimBLEClient*                client_ = nullptr;
  NimBLERemoteCharacteristic*  tx_     = nullptr;
  bool                         txNoResponse_ = true;
  size_t                       chunk_  = 20;

  std::atomic<PrinterState> state_{PrinterState::Off};
  std::atomic<uint32_t>     jobsDone_{0};
  std::atomic<PrintResult>  lastResult_{PrintResult::None};
  std::atomic<bool>         forgetRequested_{false};
  std::atomic<bool>         jobInFlight_{false};
  std::atomic<bool>         disconnected_{false};
  std::atomic<bool>         linkClosed_{true};    // set by the disconnect callback

  std::atomic<bool>         scanRequested_{false};
  std::atomic<bool>         scanning_{false};
  std::atomic<uint32_t>     scanGen_{0};
  std::vector<PrinterCandidate> scanResults_;

  std::atomic<bool>         selectPending_{false};
  PrinterCandidate          selection_;
  std::atomic<uint32_t>     selectGen_{0};
  std::atomic<SelectResult> selectResult_{SelectResult::None};

  struct Rejected {
    std::string addr;
    uint32_t    atMs;
  };
  std::vector<Rejected>     rejected_;   // devices that failed verification (task only)

  uint32_t nextAttemptMs_     = 0;
  uint32_t backoffMs_         = 2000;
  uint8_t  savedAddrFailures_ = 0;   // could not connect
  uint8_t  savedVerifyFails_  = 0;   // connected, but did not answer as a printer
};
