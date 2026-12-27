#pragma once

#include <cstdint>
#include <vector>

// The owning Wire stub selects the lane and decides whether 0x29 is present.
struct FakeVl53l0x {
  uint8_t model = 0xEE, page = 0, status = 11;
  uint16_t range = 342;
  bool stuck = false, startStuck = false, spadStuck = false, calibrationStuck = false;
  unsigned writes = 0, samples = 0, reads = 0, calibrations = 0;
  int nackRegister = -1, shortRegister = -1;
  uint8_t reg[8][256] = {};

  FakeVl53l0x() {
    reg[0][0xC1] = 0xAA;
    reg[0][0xC2] = 0x10;
    reg[1][0x91] = 0xCA;
    reg[7][0x92] = 5;
    for (int i = 0; i < 6; ++i) reg[0][0xB0 + i] = 0xFF;
  }

  int endTransmission(const std::vector<uint8_t>& tx) {
    if (tx.empty()) return 0;
    if (tx[0] == nackRegister) return 3;
    if (tx.size() == 1) return 0;
    ++writes;
    if (tx[0] == 0xFF) {
      if (tx.size() != 2 || tx[1] >= 8) return 4;
      page = tx[1];
      return 0;
    }
    for (unsigned i = 1; i < tx.size(); ++i) reg[page][uint8_t(tx[0] + i - 1)] = tx[i];
    if (page == 7 && tx[0] == 0x83 && !tx[1] && !spadStuck) reg[7][0x83] = 1;
    if (page != 0) return 0;
    if (tx[0] == 0x0B && tx[1] == 1) reg[0][0x13] = 0;
    if (tx[0] == 0x00 && (tx[1] & 1)) {
      const auto sequence = reg[0][0x01];
      if (sequence == 0xE8) {
        ++samples;
        if (!startStuck) reg[0][0x00] = 0;
        if (!stuck) reg[0][0x13] = 4;
      } else if ((sequence == 1 && tx[1] == 0x41) || (sequence == 2 && tx[1] == 1)) {
        ++calibrations;
        if (!calibrationStuck) reg[0][0x13] = 4;
      } else {
        return 3;
      }
    }
    return 0;
  }

  int requestFrom(const std::vector<uint8_t>& tx, uint8_t count, std::vector<uint8_t>& rx) {
    rx.clear();
    if (tx.size() != 1) return 0;
    reg[0][0xC0] = model;
    if (page == 0 && tx[0] == 0x14 && count == 12) {
      ++reads;
      reg[0][0x14] = uint8_t(status << 3);
      reg[0][0x1E] = uint8_t(range >> 8);
      reg[0][0x1F] = uint8_t(range);
    }
    for (unsigned i = 0; i < count; ++i) rx.push_back(reg[page][uint8_t(tx[0] + i)]);
    if (tx[0] == shortRegister && !rx.empty()) rx.pop_back();
    return int(rx.size());
  }
};
