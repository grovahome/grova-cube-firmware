#pragma once

#include <cassert>
#include "fake_vl53l0x.h"

struct TestWire : FakeVl53l0x {
  std::vector<uint8_t> tx, rx;
  unsigned cursor = 0, transfers = 0;
  int dropByte = -1, failRead = -1, nackTransfer = -1;

  void beginTransmission(uint8_t address) {
    assert(address == 0x29);
    tx.clear();
  }

  unsigned write(uint8_t value) {
    if (int(tx.size()) == dropByte) return 0;
    tx.push_back(value);
    return 1;
  }

  int endTransmission(bool = true) {
    if (int(++transfers) == nackTransfer) return 3;
    return FakeVl53l0x::endTransmission(tx);
  }

  int requestFrom(uint8_t address, uint8_t count) {
    assert(address == 0x29);
    cursor = 0;
    return FakeVl53l0x::requestFrom(tx, count, rx);
  }

  int read() {
    if (int(cursor) == failRead || cursor >= rx.size()) return -1;
    return rx[cursor++];
  }
};

static TestWire Wire;
