#pragma once
#include "controller/fdc1004.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include <initializer_list>

namespace fdcCases {
using founderModules::Fdc1004;

// Synthetic I2C target. Test inputs are converter counts indexed by CIN1..4.
// Count one repeated-start pointer/read pair as one register operation.
struct Target {
  uint16_t vendor = 0x5449, chip = 0x1004;
  uint16_t config[4] = {};
  int32_t input[4] = {};
  uint32_t triggered[4] = {};
  uint32_t now = 0, lastTrigger = 0, conversion = 0;
  unsigned operations = 0, writes = 0, resets = 0, triggers = 0, frames = 0;
  int slot = -1, nack = -1, shortRead = -1;
  bool readHigh = false, stuckReset = false, stuckDone = false, wrongDone = false;
  bool corruptLow = false, wrongConfig = false, wrongRate = false;
  uint8_t tx[3] = {}, n = 0, left = 0;
  uint16_t result = 0;

  void beginTransmission(uint8_t address) {
    assert(address == 0x50);
    ++operations;
    n = 0;
  }
  size_t write(uint8_t byte) {
    assert(n < 3);
    tx[n++] = byte;
    return 1;
  }
  size_t write(const uint8_t* bytes, size_t len) {
    for (size_t i = 0; i < len; ++i) write(bytes[i]);
    return len;
  }
  int endTransmission(bool stop = true) {
    assert((n == 3 && stop) || (n == 1 && !stop));
    if (tx[0] == nack) return 2;
    if (!stop) return 0;
    ++writes;
    const uint16_t value = (tx[1] << 8) | tx[2];
    if (tx[0] == 0x0C && value == 0x8000) {
      ++resets;
      slot = -1;
      readHigh = false;
      return 0;
    }
    assert(resets && slot == -1);
    if (tx[0] >= 8 && tx[0] <= 11) {
      config[tx[0] - 8] = value;
    } else {
      assert(tx[0] == 0x0C);
      const uint16_t singleShots[] = {0x0480, 0x0440, 0x0420, 0x0410};
      for (int i = 0; i < 4; ++i) if (value == singleShots[i]) slot = i;
      assert(slot >= 0);
      ++triggers;
      triggered[slot] = lastTrigger = now;
      const unsigned channel = config[slot] >> 13;
      assert(channel < 4 && (config[slot] & 0x1C1F) == 0x1000);
      const int code = (config[slot] >> 5) & 31;
      const int32_t residual = input[channel] - code * 1638400;
      const int32_t clipped = residual > 8388607 ? 8388607 : residual < -8388608 ? -8388608 : residual;
      conversion = uint32_t(clipped) & 0xFFFFFF;
    }
    return 0;
  }
  int requestFrom(uint8_t address, uint8_t length) {
    assert(address == 0x50 && length == 2 && n == 1);
    const int reg = tx[0];
    if (reg == shortRead) return 1;
    left = 2;
    if (reg == 0xFE) result = vendor;
    else if (reg == 0xFF) result = chip;
    else if (reg == 0x0C) {
      if (slot < 0) result = stuckReset ? 0x8000 : 0;
      else {
        assert(now - lastTrigger >= 10);
        result = wrongRate ? 0x0800 : 0x0400;
        if (!stuckDone) result |= wrongDone ? 0x0F : (8 >> slot);
      }
    } else if (reg >= 8 && reg <= 11) {
      result = config[reg - 8] ^ (wrongConfig ? 0x20 : 0);
    } else {
      assert(slot >= 0 && reg == 2 * slot + int(readHigh));
      if (!readHigh) {
        result = uint16_t(conversion >> 8);
        readHigh = true;
      } else {
        result = uint16_t(conversion << 8) | int(corruptLow);
        if (slot == 3) ++frames;
        readHigh = false;
        slot = -1;
      }
    }
    return 2;
  }
  int read() {
    assert(left);
    return --left ? result >> 8 : result & 255;
  }
};

struct Fixture {
  Fdc1004 driver;
  Target bus;
  void tick(uint32_t increment = 10) {
    bus.now += increment;
    const unsigned before = bus.operations;
    const bool due = driver.due(bus.now);
    driver.step(bus, bus.now);
    assert(bus.operations - before <= unsigned(due));
  }
  void frame(uint32_t increment = 10) {
    const unsigned before = bus.frames;
    for (int i = 0; i < 500 && bus.frames == before; ++i) tick(increment);
    assert(bus.frames == before + 1);
  }
  void fault(const char* reason) {
    const uint32_t errors = driver.errors();
    for (int i = 0; i < 300 && driver.errors() == errors; ++i) tick();
    assert(driver.errors() == errors + 1 && !driver.identified());
    assert(!strcmp(driver.status(), reason));
    for (unsigned i = 0; i < 4; ++i) assert(!driver.zone(i).valid);
    tick(999);
    assert(driver.due(bus.now + 1));
  }
};

static void mappingAndTiming() {
  Fixture f;
  auto& d = f.driver;
  assert(!d.identified() && !d.zone(4).valid && !d.zone(0).valid);
  assert(!d.setCapdac(4, 0) && !d.setCapdac(1, -2) && !d.setCapdac(0, 32));
  for (unsigned i = 0; i < 4; ++i) assert(d.setCapdac(i, i));
  f.bus.input[0] = 0x4AFFFF;  // Raw -1 count after CAPDAC code 3.
  f.bus.input[1] = 0x2A0000;
  f.bus.input[2] = 0x190001;
  f.bus.input[3] = 0x080055;
  f.bus.now = UINT32_MAX - 70;
  for (int i = 0; i < 7; ++i) f.tick();
  assert(f.bus.triggers == 1 && f.bus.lastTrigger == UINT32_MAX && d.identified());
  assert(!d.due(8) && d.due(9));
  f.tick(9);
  f.bus.stuckDone = true;
  f.tick(1);
  f.bus.stuckDone = false;
  assert(!d.due(13) && d.due(14));
  for (unsigned i = 0; i < 30 && f.bus.triggers < 4; ++i) f.tick(5);
  assert(f.bus.triggers == 4 && !d.zone(0).valid);
  f.frame(5);
  assert(!strcmp(d.status(), "ok") && !d.errors());
  const uint16_t expected[] = {0x7000, 0x5020, 0x3040, 0x1060};
  const int32_t counts[] = {0x080055, 1, -0x080000, -1};
  for (unsigned i = 0; i < 4; ++i) {
    const auto& z = d.zone(i);
    assert(f.bus.config[i] == expected[i] && z.valid && !z.saturated && z.capdac == i);
    assert(z.raw == counts[i] && z.pf == z.filtered && z.sampled == f.bus.triggered[i]);
    assert(z.pf == f.bus.input[3 - i] / 524288.0f);
  }
  const uint32_t old = d.zone(0).sampled;
  f.frame(80);
  assert(d.zone(0).sampled != old && !d.errors() && f.bus.resets == 1);
  assert(d.zone(3).sampled - d.zone(0).sampled == 1440);
  assert(d.setCapdac(0, 0) && d.zone(0).valid);
  for (int i = 0; i < 7; ++i) f.tick();
  assert(f.bus.slot == 0);
  assert(d.setCapdac(0, 1) && !d.zone(0).valid);
  f.frame();
  assert(f.bus.resets == 2 && d.zone(0).capdac == 1 && d.zone(0).pf == 0x080055 / 524288.0f);
}

static void filteringAndRanges() {
  Fixture f;
  auto& d = f.driver;
  const int32_t unit = 524288;
  for (int sample : {2, 9, 3}) {
    f.bus.input[3] = sample * unit;
    f.frame();
  }
  assert(d.zone(0).pf == 3 && d.zone(0).filtered == 3);
  f.bus.input[3] = unit;
  f.frame();
  assert(d.zone(0).pf == 1 && d.zone(0).filtered == 3);
  f.bus.input[3] = 105 * unit;
  f.bus.input[2] = 12 * unit + unit / 2;
  f.frame();
  assert(!strcmp(d.status(), "ranging"));
  assert(!d.zone(0).valid && d.zone(0).saturated && d.zone(0).raw == 8388607);
  assert(!d.zone(1).valid && !d.zone(1).saturated && d.zone(2).valid);
  for (int i = 0; i < 8; ++i) f.frame(80);
  assert(d.zone(0).capdac == 31 && d.zone(0).valid && d.zone(0).filtered == 105);
  assert(d.zone(1).capdac == 4 && d.zone(1).valid && d.zone(1).pf == 12.5f);
  f.bus.input[3] = 112 * unit;
  f.frame();
  assert(!strcmp(d.status(), "saturated") && !d.zone(0).valid && isnan(d.zone(0).pf));
  f.bus.input[3] = unit;
  f.frame();
  assert(d.zone(0).raw == -8388608 && d.zone(0).saturated);
  for (int i = 0; i < 8; ++i) f.frame();
  assert(d.zone(0).valid && d.zone(0).filtered == 1 && !d.zone(0).saturated);
  assert(d.setCapdac(0, 0));
  f.bus.input[3] = 15 * unit;
  f.frame();
  assert(!d.zone(0).valid && d.zone(0).saturated && isnan(d.zone(0).filtered));
  assert(d.setCapdac(0, -1));
  f.frame();
  f.frame();
  assert(d.zone(0).valid && d.zone(0).pf == 15 && d.zone(0).capdac == 4 && !d.errors());
}

static void recovery() {
  Fixture f;
  auto& bus = f.bus;
  bus.now = UINT32_MAX - 100;
  bus.vendor = 0;
  f.fault("wrong_id");
  bus.vendor = 0x5449;
  bus.chip = 0x1005;
  f.fault("wrong_id");
  bus.chip = 0x1004;
  bus.shortRead = 0xFF;
  f.fault("io_error");
  assert(bus.writes == 0);
  bus.shortRead = -1;
  bus.stuckReset = true;
  f.fault("timeout");
  bus.stuckReset = false;
  bus.wrongConfig = true;
  f.fault("config_error");
  assert(!bus.triggers);
  bus.wrongConfig = false;
  bus.stuckDone = true;
  f.fault("timeout");
  bus.stuckDone = false;
  bus.wrongDone = true;
  f.fault("unexpected_done");
  bus.wrongDone = false;
  bus.wrongRate = true;
  f.fault("control_error");
  bus.wrongRate = false;
  bus.corruptLow = true;
  f.fault("data_error");
  bus.corruptLow = false;
  bus.nack = 0x0B;
  f.fault("io_error");
  bus.nack = -1;
  f.frame();
  assert(f.driver.zone(3).valid);
  bus.shortRead = 0x07;
  f.fault("io_error");
  bus.shortRead = -1;
  const unsigned writes = bus.writes;
  bus.vendor = 1;
  f.fault("wrong_id");
  assert(bus.writes == writes);
  bus.vendor = 0x5449;
  f.frame(80);
  assert(f.driver.errors() == 12 && f.driver.identified() && f.driver.zone(0).valid);
  for (int i = 0; i < 5; ++i) f.tick();
  assert(bus.slot == 0);
  f.tick(500);
  assert(!strcmp(f.driver.status(), "timeout"));
  f.tick(1000);
  f.tick(4000);
  assert(!strcmp(f.driver.status(), "sweep_timeout"));
  f.frame();
  assert(f.driver.identified() && f.driver.zone(3).valid && f.driver.errors() == 14);
}

static void run() {
  mappingAndTiming();
  filteringAndRanges();
  recovery();
  puts("FDC1004 simulated register, four-zone, timing, CAPDAC, median and recovery tests passed");
}
}  // namespace fdcCases
