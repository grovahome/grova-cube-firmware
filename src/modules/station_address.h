#pragma once

#include <WiFi.h>
#include <esp_system.h>
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"
#include "modules/station_ipv4.h"

namespace stationIpv4 {
inline IPAddress driverAddress(uint32_t n) {
  return IPAddress(uint8_t(n >> 24), uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n));
}

class Station {
  static constexpr const char* key() { return "station-ipv4"; }
  static constexpr uint32_t Timeout = 120000;
  struct Record {
    uint32_t version;
    uint32_t credentials;
    Settings network;
    uint32_t checksum;
  };
  Settings saved{}, candidate{};
  bool otherProfile = false;
  uint32_t started = 0, stableSince = 0;
  bool needsDhcp = false, applied = false, stable = false;
  char token[17]{};

  bool configure(const Settings& network) {
    // The first DHCP association uses the core's normal begin() path.
    // After any static attempt explicitly restart the DHCP client.
    if (!network.address && !needsDhcp) return true;
    needsDhcp = true;
    if (!WiFi.config(driverAddress(network.address), driverAddress(network.gateway),
                     driverAddress(network.mask), driverAddress(network.dns))) return false;
    needsDhcp = network.address != 0;
    return true;
  }

  bool store(Preferences& storage, uint32_t credentials, const Settings& network) {
    Record record{1, credentials, network, 0};
    record.checksum = founderStorage::bytesChecksum(&record, offsetof(Record, checksum));
    if (!founderStorage::saveFixed(storage, key(), record, storageOk)) return false;
    saved = network;
    otherProfile = false;
    return true;
  }

 public:
  bool storageOk = true;
  bool testing() const { return *token; }
  unsigned remainingSeconds(uint32_t now) const {
    const uint32_t elapsed = now - started;
    return !testing() || elapsed >= Timeout ? 0 : (Timeout - elapsed + 999) / 1000;
  }
  bool fixed() const { return saved.address != 0; }
  const char* trialId() const { return token; }

  void load(Preferences& storage, uint32_t credentials) {
    *this = Station{};
    const auto state = founderStorage::probeKey(storage, key());
    if (state == founderStorage::KeyState::Missing) return;
    Record record{};
    storageOk = state == founderStorage::KeyState::Present &&
      storage.getBytesLength(key()) == sizeof(record) &&
      storage.getBytes(key(), &record, sizeof(record)) == sizeof(record) &&
      record.version == 1 &&
      record.checksum == founderStorage::bytesChecksum(&record, offsetof(Record, checksum)) &&
      (valid(record.network) || (!record.network.address && !record.network.gateway &&
                                 !record.network.mask && !record.network.dns));
    if (storageOk && record.credentials == credentials) saved = record.network;
    else if (storageOk) otherProfile = record.network.address != 0;
  }

  // A replacement Wi-Fi trial always starts on DHCP.
  bool associate(bool replacement) {
    return configure(replacement ? Settings{} : saved);
  }

  bool retire(Preferences& storage, uint32_t credentials) {
    return (!fixed() && !otherProfile && storageOk) || store(storage, credentials, {});
  }

  bool start(const Settings& next, uint32_t now) {
    if (testing() || !valid(next)) return false;
    candidate = next;
    stable = applied = false;
    started = now;
    uint8_t bytes[8];
    esp_fill_random(bytes, sizeof(bytes));
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < sizeof(bytes); ++i) {
      token[i * 2] = hex[bytes[i] >> 4];
      token[i * 2 + 1] = hex[bytes[i] & 15];
    }
    return true;
  }

  // Return a failure to the caller for restoration of the saved network.
  const char* service(uint32_t now, bool paused) {
    if (!testing()) return nullptr;
    if (!paused || now - started >= Timeout) return "address_timeout";
    if (!applied && now - started >= 1000) {
      if (!configure(candidate)) return "address_driver";
      applied = true;
    }
    if (!applied || WiFi.status() != WL_CONNECTED || !(WiFi.localIP() == driverAddress(candidate.address))) {
      stable = false;
    } else if (!stable) {
      stableSince = now;
      stable = true;
    }
    return nullptr;
  }

  bool canConfirm(uint32_t now) const {
    return testing() && applied && stable && now - started < Timeout && now - stableSince >= 2000 &&
           WiFi.status() == WL_CONNECTED && WiFi.localIP() == driverAddress(candidate.address);
  }

  bool confirm(Preferences& storage, uint32_t credentials, const char* id, uint32_t now) {
    if (!canConfirm(now) || !id || strcmp(id, token) || !store(storage, credentials, candidate)) return false;
    cancel();
    return true;
  }

  void cancel() {
    *token = 0;
    stable = applied = false;
    candidate = {};
  }
};
}  // namespace stationIpv4
