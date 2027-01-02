#pragma once

#include <cstdint>
#include <vector>

unsigned long millis();

// Register-level fixture for both variants, with the Bosch temperature and
// pressure example and a BME humidity vector checked against Adafruit 2.3.0.
struct FakeBosch280 {
  bool present = false, stuck = false, badSettings = false, signedHumidity = false;
  uint8_t id = 0x60;
  uint16_t rawHumidity = 0x7540;
  int nackRegister = -1, shortRegister = -1;
  unsigned resets = 0, samples = 0, shortReads = 0, nacks = 0;
  unsigned long resetAt = 0, configuredAt = 0;
  uint8_t humidityControl = 0;

  int endTransmission(const std::vector<uint8_t>& tx) {
    if (tx.empty()) return 0;
    if (tx[0] == nackRegister) {
      ++nacks;
      return 3;
    }
    if (tx.size() == 1) return 0;
    if (tx == std::vector<uint8_t>{0xE0, 0xB6}) {
      ++resets;
      resetAt = millis();
      configuredAt = humidityControl = 0;
      return 0;
    }
    if (!resets || stuck || millis() - resetAt < 10) return 4;
    if (id == 0x60 && tx == std::vector<uint8_t>{0xF2, 5}) {
      humidityControl = tx[1];
      return 0;
    }
    if (tx == std::vector<uint8_t>{0xF4, 0xB7} && (id == 0x58 || humidityControl == 5)) {
      configuredAt = millis();
      return 0;
    }
    return 4;
  }

  int requestFrom(const std::vector<uint8_t>& tx, uint8_t count, std::vector<uint8_t>& rx) {
    if (tx.size() != 1) return 0;
    const bool bmp = id == 0x58;
    const auto reg = tx[0];
    if (reg == 0xD0 && count == 1) {
      rx = {id};
    } else if (reg == 0xF3 && count == 1 && millis() - resetAt >= 10) {
      rx = {uint8_t(stuck)};
    } else if (reg == 0x88 && count == (bmp ? 24 : 26) && !stuck) {
      rx = {0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, 0x7D, 0x8E, 0x43, 0xD6, 0xD0, 0x0B,
            0x27, 0x0B, 0x8C, 0x00, 0xF9, 0xFF, 0x8C, 0x3C, 0xF8, 0xC6, 0x70, 0x17};
      if (!bmp) rx.insert(rx.end(), {0, 75});
    } else if (!bmp && reg == 0xE1 && count == 7 && !stuck) {
      if (signedHumidity) rx = {0x6A, 0x01, 0x06, 0xF0, 0x2C, 0x01, 0x81};
      else rx = {0x6A, 0x01, 0, 0x14, 0x25, 0x03, 30};
    } else if (!bmp && reg == 0xF2 && count == 3 && configuredAt) {
      rx = {humidityControl, 0, uint8_t(badSettings ? 0 : 0xB7)};
    } else if (bmp && reg == 0xF4 && count == 1 && configuredAt) {
      rx = {uint8_t(badSettings ? 0 : 0xB7)};
    } else if (reg == 0xF7 && count == (bmp ? 6 : 8) && configuredAt && millis() - configuredAt >= 120) {
      ++samples;
      rx = {0x65, 0x5A, 0xC0, 0x7E, 0xED, 0x00};
      if (!bmp) rx.insert(rx.end(), {uint8_t(rawHumidity >> 8), uint8_t(rawHumidity)});
    } else return 0;
    if (reg == shortRegister) {
      ++shortReads;
      rx.pop_back();
    }
    return rx.size();
  }
};
