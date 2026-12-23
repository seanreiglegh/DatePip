// =============================================================================
//  DatePip Rev 4 — PhomemoM110.cpp
//  Revision: 4.3.5
//  Copyright (C) 2026 Sean Reigle
//  SPDX-License-Identifier: GPL-3.0-or-later
// -----------------------------------------------------------------------------
//  GATT: service FF00, write FF02, notify FF03 (all three are required).
//
//  Identification. A device is only accepted after it answers a Phomemo
//  status query: battery 1F 11 08 (or firmware 1F 11 07) must produce a reply
//  frame starting 1A. Command bytes and reply format are from phomymo
//  (ble.js QUERY_COMMANDS / handleNotification).
//
//  Auto-discovery only probes devices whose advertised name looks like a
//  Phomemo printer (M110/M120/M200/M220/M221/M02, "PHOMEMO", or a Q-serial).
//  Devices that only advertise service FF00 are listed on the Choose printer
//  screen but never written to unless the user picks them.
//
//  Print job (phomemo-tools / pyphomemo / phomymo printM110):
//    1B 4E 0D <speed>  1B 4E 04 <density>  1F 11 0A
//    1D 76 30 00 <wB lo hi> <h lo hi>  <raster, 128-byte chunks, 20 ms apart>
//    1F F0 05 00 1F F0 03 00
//  Completion: the printer notifies 1A 0F 0C when the page is done and
//  1A 0B B8 when the job is cancelled (phomymo waitForPrintComplete).
// -----------------------------------------------------------------------------
//  Revision history (most recent first)
//    4.3.5 2026-12-21 FIX: a link lost during the status query counted as "not a
//                     printer", which cleared the saved printer and skipped it
//                     until reboot. A lost link is now NoConnect; the saved
//                     printer is cleared only after 3 failed checks in a row on
//                     a live link; rejections expire after 10 minutes and Auto
//                     clears them.
//                     FIX: wait for a disconnect to finish before connecting
//                     again (NimBLE refuses a connect until then), so choosing a
//                     printer while another is connected works first time.
//                     The saved address is retried after each fruitless scan.
//    4.3.2 2026-12-19 GPL-3.0-or-later licence header.
//    4.3.1 2026-12-19 Renamed to DatePip (BLE host name "DatePip").
//    4.3  2026-12-19  Scan list keeps up to 20 devices (Choose printer scrolls).
//    4.2  2026-12-19  FIX: Rev 4.0/4.1 accepted any device advertising FF00
//                     and fell back to "any writable characteristic", so it
//                     could connect to and write label data to a non-printer
//                     while reporting success. Now: FF02 + FF03 required, no
//                     fallback, Phomemo status-query verification before a
//                     device is saved or printed to, rejected devices are
//                     remembered until reboot, saved non-printers are
//                     cleared, unknown address types try public then random,
//                     and a print is only "Confirmed" on 1A 0F 0C.
//                     Added scan + manual selection for the Choose printer
//                     screen and a serial log of every device seen.
//    4.0  2026-12-18  Initial version for Rev 4.
// =============================================================================
#include "PhomemoM110.h"

#include <algorithm>
#include <cctype>

#include "Config.h"
#include "Settings.h"

namespace {

constexpr uint32_t kMaxBackoffMs     = 30000;
constexpr uint8_t  kSavedAddrTries   = 3;
constexpr uint8_t  kSavedVerifyTries = 3;
constexpr uint32_t kRejectForMs      = 10UL * 60UL * 1000UL;
constexpr uint32_t kDisconnectWaitMs = 2000;
constexpr uint8_t  kMaxAutoProbes    = 3;
constexpr size_t   kMaxCandidates    = 20;
constexpr size_t   kMaxRejected      = 16;
constexpr uint32_t kVerifyTimeoutMs  = 1500;
constexpr uint32_t kCompleteTimeoutMs = 8000;
constexpr uint32_t kSettleMs         = 500;

constexpr uint8_t kQueryBattery[]  = {0x1F, 0x11, 0x08};
constexpr uint8_t kQueryFirmware[] = {0x1F, 0x11, 0x07};

class ClientCallbacks : public NimBLEClientCallbacks {
 public:
  explicit ClientCallbacks(PhomemoM110* owner) : owner_(owner) {}
  void onDisconnect(NimBLEClient* /*client*/, int reason) override { owner_->onBleDisconnect(reason); }

 private:
  PhomemoM110* owner_;
};

ClientCallbacks* g_callbacks = nullptr;

std::string upper(std::string s) {
  for (char& c : s) c = char(toupper(static_cast<unsigned char>(c)));
  return s;
}

bool looksLikePhomemoSerial(const std::string& n) {
  if (n.size() < 10 || n.size() > 18 || n[0] != 'Q') return false;
  bool digit = false, alpha = false;
  for (char c : n) {
    if (c >= '0' && c <= '9') digit = true;
    else if (c >= 'A' && c <= 'Z') alpha = true;
    else return false;
  }
  return digit && alpha;
}

uint8_t scoreDevice(const std::string& name, bool advertisesFf00) {
  const std::string n = upper(name);
  for (const char* p : {"M110", "M120", "M200", "M220", "M221", "M02", "PHOMEMO"}) {
    if (n.find(p) != std::string::npos) return 3;
  }
  if (looksLikePhomemoSerial(name)) return 2;
  if (advertisesFf00) return 1;
  return 0;
}

}  // namespace

const char* printerStateText(PrinterState s) {
  switch (s) {
    case PrinterState::Off:        return "Printer off";
    case PrinterState::Searching:  return "Searching...";
    case PrinterState::Connecting: return "Connecting...";
    case PrinterState::Ready:      return "Printer ready";
    case PrinterState::Printing:   return "Printing...";
    case PrinterState::NotFound:   return "Printer not found";
  }
  return "?";
}

// ---------------------------------------------------------------- public API

bool PhomemoM110::begin() {
  if (task_) return true;
  if (!NimBLEDevice::init("DatePip")) {
    Serial.println("[m110] NimBLE init failed");
    return false;
  }
  g_callbacks = new ClientCallbacks(this);
  queue_ = xQueueCreate(1, sizeof(Job));
  rx_    = xQueueCreate(256, 1);
  mutex_ = xSemaphoreCreateMutex();
  if (!queue_ || !rx_ || !mutex_) return false;
  state_ = PrinterState::Searching;
  // Core 0 alongside the BLE host; priority 1 keeps it below the radio tasks.
  return xTaskCreatePinnedToCore(taskEntry, "m110", 8192, this, 1, &task_, 0) == pdPASS;
}

bool PhomemoM110::submit(LabelBitmap* bitmap, uint8_t density) {
  if (!queue_ || !bitmap) return false;
  bool expected = false;
  if (!jobInFlight_.compare_exchange_strong(expected, true)) return false;
  Job job{bitmap, density};
  if (xQueueSend(queue_, &job, 0) != pdTRUE) {
    jobInFlight_ = false;
    return false;
  }
  return true;
}

size_t PhomemoM110::scanResults(PrinterCandidate* out, size_t max) const {
  if (!mutex_) return 0;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  const size_t n = std::min(max, scanResults_.size());
  for (size_t i = 0; i < n; ++i) out[i] = scanResults_[i];
  xSemaphoreGive(mutex_);
  return n;
}

void PhomemoM110::select(const PrinterCandidate& c) {
  if (!mutex_) return;
  xSemaphoreTake(mutex_, portMAX_DELAY);
  selection_ = c;
  xSemaphoreGive(mutex_);
  selectResult_  = SelectResult::Checking;
  selectPending_ = true;
}

void PhomemoM110::onBleDisconnect(int reason) {
  disconnected_ = true;
  linkClosed_   = true;
  Serial.printf("[m110] disconnected, reason %d\n", reason);
}

void PhomemoM110::onNotifyBytes(const uint8_t* data, size_t len) {
  Serial.print("[m110] notify:");
  for (size_t i = 0; i < len; ++i) {
    Serial.printf(" %02X", data[i]);
    xQueueSend(rx_, &data[i], 0);
  }
  Serial.println();
}

// ---------------------------------------------------------------- task

void PhomemoM110::taskEntry(void* arg) { static_cast<PhomemoM110*>(arg)->taskLoop(); }

bool PhomemoM110::linkUp() const {
  return client_ && tx_ && !disconnected_.load() && client_->isConnected();
}

void PhomemoM110::dropLink() {
  tx_ = nullptr;
  if (!client_ || !client_->isConnected()) return;
  linkClosed_ = false;
  if (!client_->disconnect()) return;
  // disconnect() only starts the process, and NimBLE rejects connect() until
  // it is complete.
  const uint32_t start = millis();
  while (!linkClosed_.load() && millis() - start < kDisconnectWaitMs) vTaskDelay(pdMS_TO_TICKS(10));
  vTaskDelay(pdMS_TO_TICKS(30));  // the callback runs just before NimBLE updates its own state
}

void PhomemoM110::unreject(const std::string& addr) {
  const std::string a = upper(addr);
  rejected_.erase(std::remove_if(rejected_.begin(), rejected_.end(),
                                 [&a](const Rejected& r) { return r.addr == a; }),
                  rejected_.end());
}

bool PhomemoM110::isRejected(const std::string& addr) {
  const uint32_t now = millis();
  rejected_.erase(std::remove_if(rejected_.begin(), rejected_.end(),
                                 [now](const Rejected& r) { return now - r.atMs > kRejectForMs; }),
                  rejected_.end());
  const std::string a = upper(addr);
  return std::any_of(rejected_.begin(), rejected_.end(), [&a](const Rejected& r) { return r.addr == a; });
}

void PhomemoM110::reject(const std::string& addr) {
  const std::string a = upper(addr);
  if (isRejected(a)) return;
  if (rejected_.size() >= kMaxRejected) rejected_.erase(rejected_.begin());
  rejected_.push_back({a, millis()});
}

void PhomemoM110::taskLoop() {
  for (;;) {
    if (forgetRequested_.exchange(false)) {
      Serial.println("[m110] forgetting saved printer");
      dropLink();
      settings::clearPrinter();
      rejected_.clear();
      savedAddrFailures_ = 0;
      savedVerifyFails_  = 0;
      backoffMs_         = 2000;
      nextAttemptMs_     = millis();
    }

    if (disconnected_.exchange(false) && tx_) {
      // Attribute pointers die with the connection. The M110 also drops the
      // link briefly after a print, so retry soon.
      tx_            = nullptr;
      backoffMs_     = 2000;
      nextAttemptMs_ = millis() + 1500;
    }

    if (scanRequested_.exchange(false)) {
      scanning_ = true;
      std::vector<PrinterCandidate> found = scanCandidates();
      xSemaphoreTake(mutex_, portMAX_DELAY);
      scanResults_.swap(found);
      xSemaphoreGive(mutex_);
      scanning_ = false;
      ++scanGen_;
    }

    if (selectPending_.exchange(false)) {
      xSemaphoreTake(mutex_, portMAX_DELAY);
      const PrinterCandidate c = selection_;
      xSemaphoreGive(mutex_);
      const std::string addr = upper(c.addr);
      unreject(addr);
      dropLink();
      state_ = PrinterState::Connecting;
      const Attempt r = tryDevice(NimBLEAddress(addr, c.addrType));
      if (r == Attempt::Ok) {
        settings::savePrinter(String(addr.c_str()), c.addrType);
        savedAddrFailures_ = 0;
        savedVerifyFails_  = 0;
        state_         = PrinterState::Ready;
        selectResult_  = SelectResult::Verified;
        Serial.printf("[m110] selected and verified %s\n", addr.c_str());
      } else {
        if (r == Attempt::NotPrinter) reject(addr);
        selectResult_  = r == Attempt::NotPrinter ? SelectResult::NotPrinter : SelectResult::NoConnect;
        state_         = PrinterState::NotFound;
        nextAttemptMs_ = millis() + 2000;
        Serial.printf("[m110] selection %s rejected (%s)\n", addr.c_str(),
                      r == Attempt::NotPrinter ? "not a Phomemo printer" : "no connection");
      }
      ++selectGen_;
    }

    if (!linkUp()) {
      if (int32_t(millis() - nextAttemptMs_) >= 0) {
        if (connectPrinter()) {
          backoffMs_ = 2000;
          state_     = PrinterState::Ready;
        } else {
          state_         = PrinterState::NotFound;
          nextAttemptMs_ = millis() + backoffMs_;
          backoffMs_     = std::min<uint32_t>(backoffMs_ * 2, kMaxBackoffMs);
        }
      }
    } else if (state_.load() != PrinterState::Printing) {
      state_ = PrinterState::Ready;
    }

    Job job{};
    if (xQueueReceive(queue_, &job, pdMS_TO_TICKS(200)) == pdTRUE) {
      for (int attempt = 0; attempt < 2 && !linkUp(); ++attempt) connectPrinter();

      PrintResult res = PrintResult::Failed;
      if (linkUp()) {
        state_ = PrinterState::Printing;
        res    = sendJob(job);
      }
      LabelBitmap::destroy(job.bitmap);
      if (res == PrintResult::Failed) nextAttemptMs_ = millis() + 1500;
      lastResult_  = res;
      ++jobsDone_;
      state_       = linkUp() ? PrinterState::Ready : PrinterState::NotFound;
      jobInFlight_ = false;
      static const char* const kNames[] = {"none", "CONFIRMED", "UNCONFIRMED", "CANCELLED", "FAILED"};
      Serial.printf("[m110] job %s\n", kNames[uint8_t(res)]);
    }
  }
}

// ---------------------------------------------------------------- discovery

std::vector<PrinterCandidate> PhomemoM110::scanCandidates() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(60);  // leave airtime for Wi-Fi
  NimBLEScanResults results = scan->getResults(cfg::kBleScanMs, false);

  std::vector<PrinterCandidate> out;
  int unnamed = 0;
  Serial.printf("[scan] %d devices\n", results.getCount());
  for (int i = 0; i < results.getCount(); ++i) {
    const NimBLEAdvertisedDevice* d = results.getDevice(i);
    const std::string name = d->haveName() ? d->getName() : std::string();
    const bool ff00  = d->isAdvertisingService(NimBLEUUID(cfg::kM110ServiceUuid));
    const uint8_t sc = scoreDevice(name, ff00);
    const std::string addr = upper(d->getAddress().toString());
    Serial.printf("[scan] %s type %u rssi %4d score %u%s '%s'\n", addr.c_str(), d->getAddress().getType(),
                  d->getRSSI(), sc, ff00 ? " FF00" : "", name.c_str());
    if (name.empty() && !ff00) {
      ++unnamed;
      continue;
    }
    PrinterCandidate c;
    strlcpy(c.name, name.empty() ? "(no name)" : name.c_str(), sizeof(c.name));
    strlcpy(c.addr, addr.c_str(), sizeof(c.addr));
    c.addrType = d->getAddress().getType();
    c.rssi     = int8_t(d->getRSSI());
    c.score    = sc;
    out.push_back(c);
  }
  scan->clearResults();

  std::sort(out.begin(), out.end(), [](const PrinterCandidate& a, const PrinterCandidate& b) {
    return a.score != b.score ? a.score > b.score : a.rssi > b.rssi;
  });
  if (out.size() > kMaxCandidates) out.resize(kMaxCandidates);
  Serial.printf("[scan] %u listed, %d unnamed skipped\n", unsigned(out.size()), unnamed);
  return out;
}

bool PhomemoM110::bindCharacteristics() {
  NimBLERemoteService* svc = client_->getService(NimBLEUUID(cfg::kM110ServiceUuid));
  if (!svc) {
    Serial.println("[m110] no service FF00");
    return false;
  }
  NimBLERemoteCharacteristic* tx = svc->getCharacteristic(NimBLEUUID(cfg::kM110WriteUuid));
  NimBLERemoteCharacteristic* rx = svc->getCharacteristic(NimBLEUUID(cfg::kM110NotifyUuid));
  if (!tx || !(tx->canWrite() || tx->canWriteNoResponse()) || !rx || !rx->canNotify()) {
    Serial.println("[m110] FF02 write / FF03 notify characteristics missing");
    return false;
  }
  if (!rx->subscribe(true, [this](NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
        onNotifyBytes(data, len);
      })) {
    Serial.println("[m110] subscribe to FF03 failed");
    return false;
  }

  tx_           = tx;
  txNoResponse_ = tx->canWriteNoResponse();
  const uint16_t mtu = client_->getMTU();
  chunk_ = std::min<size_t>(cfg::kM110MaxChunk, mtu > 3 ? mtu - 3 : 20);
  Serial.printf("[m110] bound: mtu %u chunk %u %s\n", mtu, unsigned(chunk_),
                txNoResponse_ ? "write-no-rsp" : "write-rsp");
  return true;
}

bool PhomemoM110::verifyPrinter() {
  for (const uint8_t* q : {kQueryBattery, kQueryFirmware}) {
    flushRx();
    if (!write(q, 3)) return false;
    if (waitFrame(kVerifyTimeoutMs, false) != Frame::None) {
      Serial.println("[m110] verified: device answered a Phomemo status query");
      return true;
    }
  }
  Serial.println("[m110] no Phomemo status reply - not a Phomemo printer");
  return false;
}

PhomemoM110::Attempt PhomemoM110::tryDevice(const NimBLEAddress& addr) {
  if (!client_) {
    client_ = NimBLEDevice::createClient();
    if (!client_) return Attempt::NoConnect;
    client_->setClientCallbacks(g_callbacks, false);
    client_->setConnectTimeout(cfg::kBleConnectTimeoutMs);
  }
  dropLink();
  disconnected_ = false;

  Serial.printf("[m110] trying %s (type %u)\n", addr.toString().c_str(), addr.getType());
  if (!client_->connect(addr, true, false, true)) return Attempt::NoConnect;
  if (!bindCharacteristics() || !verifyPrinter()) {
    // Only a device that stayed connected can be judged "not a printer".
    const bool lost = disconnected_.load() || !client_->isConnected();
    if (lost) Serial.println("[m110] link lost during the check - will retry");
    dropLink();
    return lost ? Attempt::NoConnect : Attempt::NotPrinter;
  }
  return Attempt::Ok;
}

bool PhomemoM110::connectPrinter() {
  const SettingsData s = settings::get();

  if (!s.printerAddr.isEmpty() && savedAddrFailures_ < kSavedAddrTries) {
    state_ = PrinterState::Connecting;
    const std::string addr(s.printerAddr.c_str());
    uint8_t types[2];
    int     nTypes = 0;
    if (s.printerAddrType == cfg::kAddrTypeUnknown) {
      types[nTypes++] = BLE_ADDR_PUBLIC;
      types[nTypes++] = BLE_ADDR_RANDOM;
    } else {
      types[nTypes++] = s.printerAddrType;
    }
    for (int i = 0; i < nTypes; ++i) {
      const Attempt r = tryDevice(NimBLEAddress(addr, types[i]));
      if (r == Attempt::Ok) {
        savedAddrFailures_ = 0;
        savedVerifyFails_  = 0;
        if (types[i] != s.printerAddrType) settings::savePrinter(s.printerAddr, types[i]);
        Serial.printf("[m110] connected to saved printer %s\n", addr.c_str());
        return true;
      }
      if (r == Attempt::NotPrinter) {
        if (++savedVerifyFails_ < kSavedVerifyTries) return false;  // keep it and try again
        savedVerifyFails_ = 0;
        Serial.printf("[m110] saved device %s is not a Phomemo printer - clearing it\n", addr.c_str());
        reject(addr);
        settings::clearPrinter();
        return false;
      }
    }
    ++savedAddrFailures_;
    return false;
  }

  state_ = PrinterState::Searching;
  const std::vector<PrinterCandidate> found = scanCandidates();
  uint8_t probes = 0;
  for (const PrinterCandidate& c : found) {
    if (c.score < 2 || isRejected(c.addr)) continue;  // never probe unnamed FF00-only devices
    if (probes++ >= kMaxAutoProbes) break;
    state_ = PrinterState::Connecting;
    const Attempt r = tryDevice(NimBLEAddress(std::string(c.addr), c.addrType));
    if (r == Attempt::Ok) {
      settings::savePrinter(String(c.addr), c.addrType);
      savedAddrFailures_ = 0;
      savedVerifyFails_  = 0;
      Serial.printf("[m110] found and verified %s '%s'\n", c.addr, c.name);
      return true;
    }
    if (r == Attempt::NotPrinter) reject(c.addr);
  }
  savedAddrFailures_ = 0;  // nothing found: go back to the saved address, if any
  return false;
}

// ---------------------------------------------------------------- printing

void PhomemoM110::flushRx() {
  uint8_t b;
  while (xQueueReceive(rx_, &b, 0) == pdTRUE) {
  }
}

PhomemoM110::Frame PhomemoM110::waitFrame(uint32_t timeoutMs, bool wantCompletion) {
  uint8_t w[3] = {0, 0, 0};
  int n = 0;
  const uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    uint8_t b;
    if (xQueueReceive(rx_, &b, pdMS_TO_TICKS(50)) != pdTRUE) {
      if (!client_ || !client_->isConnected()) return Frame::None;
      continue;
    }
    w[0] = w[1];
    w[1] = w[2];
    w[2] = b;
    if (n < 3) ++n;
    if (n == 3 && w[0] == 0x1A) {
      if (w[1] == 0x0F && w[2] == 0x0C) return Frame::Complete;
      if (w[1] == 0x0B && w[2] == 0xB8) return Frame::Cancelled;
      if (!wantCompletion) return Frame::Status;
    }
  }
  return Frame::None;
}

bool PhomemoM110::write(const uint8_t* data, size_t len) {
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (!linkUp()) return false;
    if (tx_->writeValue(data, len, !txNoResponse_)) return true;
    vTaskDelay(pdMS_TO_TICKS(15));
  }
  return false;
}

PrintResult PhomemoM110::sendJob(const Job& job) {
  const LabelBitmap& b = *job.bitmap;
  const uint8_t density = job.density < 1 ? 1 : (job.density > 15 ? 15 : job.density);

  const uint8_t speed[]  = {0x1B, 0x4E, 0x0D, cfg::kM110Speed};
  const uint8_t dens[]   = {0x1B, 0x4E, 0x04, density};
  const uint8_t media[]  = {0x1F, 0x11, cfg::kM110MediaGapLabel};
  const uint8_t header[] = {0x1D, 0x76, 0x30, 0x00,
                            uint8_t(b.widthBytes & 0xFF), uint8_t(b.widthBytes >> 8),
                            uint8_t(b.height & 0xFF),     uint8_t(b.height >> 8)};
  const uint8_t footer[] = {0x1F, 0xF0, 0x05, 0x00, 0x1F, 0xF0, 0x03, 0x00};

  flushRx();
  if (!write(speed, sizeof(speed))) return PrintResult::Failed;
  vTaskDelay(pdMS_TO_TICKS(cfg::kM110CmdDelayMs));
  if (!write(dens, sizeof(dens))) return PrintResult::Failed;
  vTaskDelay(pdMS_TO_TICKS(cfg::kM110CmdDelayMs));
  if (!write(media, sizeof(media))) return PrintResult::Failed;
  vTaskDelay(pdMS_TO_TICKS(cfg::kM110CmdDelayMs));
  if (!write(header, sizeof(header))) return PrintResult::Failed;

  const size_t total = b.size();
  for (size_t off = 0; off < total; off += chunk_) {
    const size_t n = std::min(chunk_, total - off);
    if (!write(b.data + off, n)) {
      Serial.printf("[m110] raster write failed at %u/%u\n", unsigned(off), unsigned(total));
      return PrintResult::Failed;
    }
    vTaskDelay(pdMS_TO_TICKS(cfg::kM110ChunkDelayMs));
  }

  vTaskDelay(pdMS_TO_TICKS(cfg::kM110PreFooterMs));
  if (!write(footer, sizeof(footer))) return PrintResult::Failed;

  const Frame f = waitFrame(kCompleteTimeoutMs, true);
  vTaskDelay(pdMS_TO_TICKS(kSettleMs));
  switch (f) {
    case Frame::Complete:  return PrintResult::Confirmed;
    case Frame::Cancelled: return PrintResult::Cancelled;
    default:               return PrintResult::Unconfirmed;
  }
}
