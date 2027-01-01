#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "../vl53l0x/fake_vl53l0x.h"
#include "fake_bosch280.h"
#define I2C_BUFFER_LENGTH 128
unsigned long millis();
struct FakeWire {
  bool sht[8] = {}, badCrc = false, shtRoot = false;
  int16_t shtTemperatureOffset[8] = {};
  bool oled=true,failOledData=false;
  size_t oledBytes=0;
  unsigned oledDataWrites=0;
  void (*onOledDataWrite)() = nullptr;
  std::array<uint8_t, 3> oledPosition{};
  bool oledPowered = true;
  uint8_t oledContrast = 0;
  bool mux = true, rtc = true, failMask = false, rejectMaskByte = false;
  bool rtcShortCalendar = false;
  bool muxProbeTimeout = false;
  unsigned muxWrites = 0, rootProbes = 0;
  int rootTimeoutAddress = -1;
  uint8_t timedOutMask = 0;
  unsigned downstreamTimeouts = 0;
  bool veml = false, scd = false;
  FakeVl53l0x vl, vl2;
  bool vlRoot = false, vl6 = false, vl7 = false;
  FakeVl53l0x* distanceChip() {
    if (vlRoot || (vl6 && mask == 0x40)) return &vl;
    return vl7 && mask == 0x80 ? &vl2 : nullptr;
  }
  struct {
    bool present = false, resetNack = false, resetStuck = false, wrongMode = false;
    uint8_t id = 0xB2, control = 0, status = 0x08;
    uint32_t raw = 0;
    int nackRegister = -1, shortRegister = -1;
    unsigned resets = 0, enabled = 0, polls = 0, reads = 0, nacks = 0;
    unsigned long resetAt = 0;
  } ltr;
  bool aht = false, ahtCalibrated = false, ahtStuckBusy = false, ahtShortRead = false;
  unsigned ahtResets = 0, ahtMeasurements = 0, ahtReads = 0;
  unsigned long ahtReadyAt = 0;
  FakeBosch280 bosch;
  uint8_t testLuxMask = 0, testLuxAddress = 0xff;  // Temporary single-value extension profile.
  unsigned testLuxSelections = 0;
  bool testLuxRoot = false;
  bool wrongVemlConfig = false;
  unsigned shtReads = 0, shtCommands = 0;
  std::array<unsigned long, 8> shtCommandAt{};
  std::array<bool, 8> shtResponsePending{}, shtSerialRequested{};
  std::array<uint32_t, 8> shtSerial{};
  unsigned shtSerialLength = 6;
  uint64_t scdSerial = 123;
  unsigned long vemlStartedAt = 0, vemlFirstReadAt = 0;
  unsigned shtReadsAtVemlStart = 0, shtReadsAtVemlFirstRead = 0;
  unsigned vemlRegisterOperations = 0;
  unsigned scdStops = 0, scdStarts = 0, shtReadsAtScdStop = 0;
  unsigned scdPolls = 0, scdPollFailures = 0;
  bool scdDataReady = true, scdFailPoll = false;
  int failRegister = -1;
  uint8_t mask = 0, address = 0, pointer = 0;
  std::array<uint8_t, 256> memory{};
  std::vector<uint8_t> tx, rx;
  unsigned cursor = 0;
  void begin(int, int, int) {}
  int timeoutMs = 0;
  void (*onTimeout)(int) = nullptr;
  void setTimeOut(int ms) { timeoutMs = ms; }
  void beginTransmission(uint8_t a) {
    address = a;
    tx.clear();
  }
  size_t write(uint8_t b) {
    if (address == 0x70 && rejectMaskByte) return 0;
    tx.push_back(b);
    return 1;
  }
  int endTransmission(bool = true) {
    if (address != 0x70 && (mask & timedOutMask)) {
      ++downstreamTimeouts;
      if (onTimeout) onTimeout(timeoutMs);
      return 5;
    }
    if (!mask && tx.empty() && address != 0x70) {
      ++rootProbes;
      if (address == rootTimeoutAddress) {
        if (onTimeout) onTimeout(timeoutMs);
        return 5;
      }
    }
    if(address==0x3C){
      if(!oled || (failOledData&&!tx.empty()&&tx[0]==0x40))return 4;
      if (tx.size() == 4 && tx[0] == 0x00 && (tx[1] & 0xF0) == 0xB0) {
        oledPosition = {tx[1], tx[2], tx[3]};
      }
      if (!tx.empty() && tx[0] == 0x40) {
        if (tx.size() > I2C_BUFFER_LENGTH) return 1;
        if (onOledDataWrite) onOledDataWrite();
        oledBytes += tx.size() - 1;
        ++oledDataWrites;
      }
      if (tx.size() == 2 && tx[0] == 0x00 && (tx[1] == 0xAE || tx[1] == 0xAF)) {
        oledPowered = tx[1] == 0xAF;
      } else if (tx.size() > 4 && tx[0] == 0x00 &&
                 (tx[1] == 0xAE || (tx[1] == 0xFD && tx[3] == 0xAE))) {
        oledPowered = false;
      }
      if (tx.size() == 3 && tx[0] == 0x00 && tx[1] == 0x81) {
        oledContrast = tx[2];
      }
      return 0;
    }
    if (address == 0x70) {
      if (!tx.empty()) ++muxWrites;
      if (muxProbeTimeout && tx.empty()) return 5;
      if (!mux) return 2;
      if (failMask) return 4;
      if (tx.size()) {
        mask = tx[0];
        if (mask & testLuxMask) ++testLuxSelections;
      }
      return 0;
    }
    if (address == testLuxAddress) return testLuxRoot || (mask & testLuxMask) ? 0 : 2;
    if (address == 0x29) {
      auto* chip = distanceChip();
      return chip ? chip->endTransmission(tx) : 2;
    }
    if (address == 0x53) {
      if (!ltr.present || mask != 8) return 2;
      if (tx.empty()) return 0;
      if (tx[0] == ltr.nackRegister) {
        ++ltr.nacks;
        return 3;
      }
      if (tx.size() == 1) return 0;
      if (tx.size() != 2 || tx[0] != 0x00) return 4;
      if (tx[1] == 0x10) {
        ++ltr.resets;
        ltr.resetAt = millis();
        ltr.control = ltr.resetStuck ? 0x10 : 0;
        return ltr.resetNack ? 3 : 0;
      }
      if (tx[1] != 0x0A || !ltr.resets || millis() - ltr.resetAt < 10) return 4;
      ++ltr.enabled;
      ltr.control = ltr.wrongMode ? 0x02 : 0x0A;
      return 0;
    }
    if (address == 0x62) {
      if (!scd || mask != 4) return 2;
      if (tx == std::vector<uint8_t>{0x3f, 0x86}) {
        ++scdStops;
        shtReadsAtScdStop = shtReads;
      }
      return 0;
    }
    if (address == 0x38) {
      if (!aht || mask != 16) return 2;
      if (tx == std::vector<uint8_t>{0xBA}) {
        ahtCalibrated = false;
        ahtReadyAt = millis() + 20;
        ++ahtResets;
      } else if (tx == std::vector<uint8_t>{0xBE, 0x08, 0x00} && millis() >= ahtReadyAt) {
        ahtCalibrated = true;
        ahtReadyAt = millis() + 10;
      } else if (tx == std::vector<uint8_t>{0xAC, 0x33, 0x00} && millis() >= ahtReadyAt && ahtCalibrated) {
        ++ahtMeasurements;
        ahtReadyAt = millis() + 80;
      } else if (!tx.empty()) {
        return 4;
      }
      return 0;
    }
    if (address == 0x76) {
      return bosch.present && mask == 32 ? bosch.endTransmission(tx) : 2;
    }
    if (address == 0x10) {
      if (!veml || mask != 1) return 2;
      if (tx.size() == 3) ++vemlRegisterOperations;
      if (tx.size() == 3 && tx[0] == 0 && tx[1] == 0 && tx[2] == 0x10) {
        vemlStartedAt = millis();
        shtReadsAtVemlStart = shtReads;
      }
      return 0;
    }
    if (address == 0x44) {
      if (!mask && shtRoot) return 0;
      for (int i = 0; i < 8; ++i) {
        if ((mask & (1 << i)) && sht[i]) {
          if (tx.size() == 1 && (tx[0] == 0x89 || tx[0] == 0xFD)) {
            shtCommandAt[i] = millis();
            shtSerialRequested[i] = tx[0] == 0x89;
            shtResponsePending[i] = true;
            ++shtCommands;
          }
          return 0;
        }
      }
      return 2;
    }
    if (address != 0x51 || !rtc) {
      return 2;
    }
    if (tx.size()) {
      pointer = tx[0];
    }
    if (tx.size() > 1) {
      if (pointer == failRegister) {
        return 4;
      }
      for (unsigned i = 1; i < tx.size(); ++i) {
        memory[uint8_t(pointer + i - 1)] = tx[i];
      }
    }
    return 0;
  }
  int requestFrom(uint8_t a, uint8_t count) {
    if (a != 0x70 && (mask & timedOutMask)) {
      ++downstreamTimeouts;
      cursor = 0;
      rx.clear();
      return 0;
    }
    if (a == testLuxAddress && count == 2 && a == 0x23 && (mask & testLuxMask)) {
      cursor = 0;
      rx = {3, 0};  // BH1750, 640 lux
      return 2;
    }
    if (a == testLuxAddress && count == 1 && (mask & testLuxMask)) {
      cursor = 0;
      rx = {uint8_t(mask == 2 ? 70 : 110)};
      return 1;
    }
    if (a == 0x29) {
      cursor = 0;
      auto* chip = distanceChip();
      return chip ? chip->requestFrom(tx, count, rx) : 0;
    }
    if (a == 0x53) {
      if (!ltr.present || mask != 8 || tx.size() != 1) return 0;
      cursor = 0;
      if (tx[0] == 0x06 && count == 1) rx = {ltr.id};
      else if (tx[0] == 0x00 && count == 1) rx = {ltr.control};
      else if (tx[0] == 0x07 && count == 1) {
        ++ltr.polls;
        rx = {ltr.status};
      } else if (tx[0] == 0x10 && count == 3) {
        ++ltr.reads;
        rx = {uint8_t(ltr.raw), uint8_t(ltr.raw >> 8), uint8_t(ltr.raw >> 16)};
      } else return 0;
      if (tx[0] == ltr.shortRegister) rx.pop_back();
      return rx.size();
    }
    if (a == 0x76) {
      cursor = 0;
      return bosch.present && mask == 32 ? bosch.requestFrom(tx, count, rx) : 0;
    }
    if (a == 0x38) {
      if (!aht || mask != 16 || millis() < ahtReadyAt) return 0;
      const bool busy = ahtStuckBusy && ahtMeasurements && ahtCalibrated;
      const uint8_t status = (busy ? 0x80 : 0) | (ahtCalibrated ? 0x08 : 0);
      cursor = 0;
      if (count == 1) {
        rx = {status};
        return 1;
      }
      if (count != 6 || busy || ahtShortRead) return 0;
      rx = {status, 0x80, 0x00, 0x06, 0x00, 0x00};  // 50% RH, 25 C
      ++ahtReads;
      return 6;
    }
    if (a == 0x10) {
      if (!veml || mask != 1 || count != 2 || tx.size() != 1 || !vemlStartedAt) return 0;
      ++vemlRegisterOperations;
      if (tx[0] == 0x00) {
        rx = {uint8_t(wrongVemlConfig ? 1 : 0), 0x10};
        cursor = 0;
        return 2;
      }
      if (tx[0] != 0x04 || millis() - vemlStartedAt < 200) return 0;
      if (!vemlFirstReadAt) {
        vemlFirstReadAt = millis();
        shtReadsAtVemlFirstRead = shtReads;
      }
      rx = {27, 0};
      cursor = 0;
      return 2;
    }
    if (a == 0x44) {
      int lane = 0;
      while (lane < 8 && (!(mask & (1 << lane)) || !sht[lane])) {
        ++lane;
      }
      if (lane == 8) {
        return 0;
      }
      if (!shtResponsePending[lane] || millis() - shtCommandAt[lane] < 10) return 0;
      shtResponsePending[lane] = false;
      ++shtReads;
      auto crc = [](uint8_t a, uint8_t b) {
        uint8_t c = 0xff;
        for (uint8_t x : {a, b}) {
          c ^= x;
          for (int k = 0; k < 8; ++k) {
            c = (c & 128) ? (c << 1) ^ 0x31 : c << 1;
          }
        }
        return c;
      };
      const auto raw = uint16_t(0x6666 + shtTemperatureOffset[lane]);
      const auto high = uint8_t(raw >> 8), low = uint8_t(raw);
      if (shtSerialRequested[lane]) {
        if (lane == 0 && shtSerialLength < 6) return shtSerialLength;
        const auto serial = shtSerial[lane];
        const uint8_t a = serial >> 24, b = serial >> 16, c = serial >> 8, d = serial;
        rx = {a, b, crc(a, b), c, d, crc(c, d)};
      } else {
        rx = {high, low, crc(high, low), 0x80, 0x00, crc(0x80, 0x00)};
      }
      if (badCrc) {
        rx[2] ^= 1;
      }
      cursor = 0;
      return 6;
    }
    if (a != 0x51 || !rtc) {
      return 0;
    }
    if (rtcShortCalendar && pointer == 0x01 && count == 7) return 0;
    rx.clear();
    cursor = 0;
    for (int i = 0; i < count; ++i) {
      rx.push_back(memory[uint8_t(pointer + i)]);
    }
    return count;
  }
  uint8_t read() {
    return rx[cursor++];
  }
};
inline FakeWire Wire;

using TwoWire=FakeWire;
