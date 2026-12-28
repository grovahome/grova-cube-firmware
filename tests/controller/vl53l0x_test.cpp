#include "controller/vl53l0x_sensor.h"

#include <cassert>
#include <cstdio>

using Sensor = founderDevices::Vl53l0xSensor;
using Progress = Sensor::Progress;
using Issue = Sensor::Issue;

struct Fixture {
  Sensor sensor;
  uint32_t now = 0, sampledAt = 123;
  float value = -1;

  Fixture() { Wire = TestWire{}; }

  Progress next(uint32_t elapsed = 5) {
    now += elapsed;
    const unsigned before = Wire.transfers;
    const auto progress = sensor.step(now, value, sampledAt);
    assert(sensor.pending() == (progress == Progress::Waiting));
    assert(Wire.transfers - before <= 18);
    assert(Wire.page == 0);
    return progress;
  }

  Progress finish() {
    for (int i = 0; i < 24; ++i) {
      auto progress = next();
      if (progress != Progress::Waiting) return progress;
    }
    assert(false);
    return Progress::Failed;
  }
};

static void identification() {
  for (int byte = 0; byte < 3; ++byte) {
    Fixture f;
    if (byte == 0) Wire.model = 0xEA;  // A different model on the same address.
    else Wire.reg[0][0xC0 + byte] = 0;
    assert(f.next() == Progress::Failed && !Wire.writes);
  }
  Fixture f;
  Wire.shortRegister = 0xC0;
  assert(f.next() == Progress::Failed && !Wire.writes);
  Wire.shortRegister = -1;
  Wire.failRead = 2;
  assert(f.next() == Progress::Failed && !Wire.writes);
  Wire.failRead = -1;
  Wire.dropByte = 0;
  assert(f.next() == Progress::Failed && !Wire.writes);
  Wire.dropByte = -1;
  assert(f.next() == Progress::Waiting);
  const auto writes = Wire.writes;
  Wire.model = 0;
  assert(f.next() == Progress::Failed && Wire.writes == writes);
}

static void configuration() {
  Fixture f;
  Wire.reg[7][0x92] = 0x83;  // Three aperture SPADs, with one defective site.
  Wire.reg[0][0xB1] = 0xDF;
  assert(f.finish() == Progress::Ready);
  assert(Wire.calibrations == 2 && Wire.samples == 0 && Wire.reads == 0);
  assert(Wire.reg[0][0xB0] == 0 && Wire.reg[0][0xB1] == 0xD0);
  assert(Wire.reg[0][0xB2] == 0 && Wire.reg[0][0xB5] == 0);
  assert(Wire.reg[0][0x01] == 0xE8 && Wire.reg[0][0x0A] == 4);
  assert(Wire.reg[0][0x71] == 2 && Wire.reg[0][0x72] == 0x90);
  assert(Wire.reg[1][0x45] == 0x26 && Wire.reg[0][0x45] == 0x20);
  assert(Wire.reg[0][0x80] == 0 && Wire.reg[1][0x00] == 1);
  Wire.reg[1][0x91] = 0;
  assert(f.next() == Progress::Waiting && Wire.reg[1][0x91] == 0xCA);
  assert(f.next() == Progress::Sample && f.value == Wire.range);
  assert(Wire.reg[0][0x13] == 0 && Wire.reg[0][0xB1] == 0xD0);
  Wire.reg[0][0x01] = 0;
  assert(f.next() == Progress::Failed && Wire.samples == 1);
  assert(f.finish() == Progress::Ready);
  Wire.reg[0][0x13] = 4;
  assert(f.next() == Progress::Failed && Wire.reads == 1);

  for (auto info : {0, 0x7F, 0xFF}) {
    Fixture broken;
    Wire.reg[7][0x92] = uint8_t(info);
    assert(broken.finish() == Progress::Failed && !Wire.calibrations);
  }
}

static void singleShot() {
  Fixture f;
  assert(f.finish() == Progress::Ready);
  f.now = UINT32_MAX - 20;
  Wire.stuck = true;
  assert(f.next() == Progress::Waiting);
  const auto start = f.now;
  assert(f.next(50) == Progress::Waiting && !Wire.reads);
  Wire.reg[0][0x13] = 4;
  Wire.stuck = false;
  assert(f.next(15) == Progress::Sample && f.value == 342 && f.sampledAt == start);
  assert(Wire.samples == 1 && Wire.reads == 1);

  for (uint8_t status = 0; status < 16; ++status) {
    if (status == 11) continue;
    Wire.status = status;
    Wire.range = 1234;
    assert(f.finish() == Progress::Invalid);
    assert(f.sensor.readingIssue() == Issue::InvalidRange);
    assert(f.value == 342 && f.sampledAt == start && !Wire.reg[0][0x13]);
  }
  Wire.status = 11;
  for (auto mm : {0, 29, 2001, 8190, 8191, 65535}) {
    Wire.range = uint16_t(mm);
    assert(f.finish() == Progress::Invalid && f.value == 342 && f.sampledAt == start);
    assert(f.sensor.readingIssue() == Issue::OutOfRange);
  }
  assert(f.next() == Progress::Waiting);
  assert(f.sensor.readingIssue() == Issue::OutOfRange);
  Wire.range = 500;
  Wire.reg[0][0x13] = 0x0C;  // Error despite the ready bit.
  assert(f.next() == Progress::Invalid && f.value == 342 && f.sampledAt == start);
  assert(f.sensor.readingIssue() == Issue::InvalidRange);
  for (auto mm : {30, 259, 2000}) {
    Wire.range = uint16_t(mm);
    assert(f.finish() == Progress::Sample && f.value == float(mm));
    assert(f.sensor.readingIssue() == Issue::None);
  }
  Wire.range = 29;
  assert(f.finish() == Progress::Invalid && f.sensor.readingIssue() == Issue::OutOfRange);
  Wire.model = 0;
  assert(f.next() == Progress::Failed && f.sensor.readingIssue() == Issue::None);
}

static void timeouts() {
  {
    Fixture f;
    Wire.spadStuck = true;
    assert(f.next() == Progress::Waiting && f.next() == Progress::Waiting);
    assert(f.next() == Progress::Waiting && f.next(1000) == Progress::Failed);
    Wire.spadStuck = false;
    assert(f.finish() == Progress::Ready);
  }
  {
    Fixture f;
    Wire.calibrationStuck = true;
    for (int i = 0; i < 20 && !Wire.calibrations; ++i) assert(f.next() == Progress::Waiting);
    assert(Wire.calibrations && f.next() == Progress::Waiting);
    assert(f.next(1000) == Progress::Failed);
    Wire.calibrationStuck = false;
    assert(f.finish() == Progress::Ready);
  }
  for (bool stuckAtStart : {false, true}) {
    Fixture f;
    assert(f.finish() == Progress::Ready);
    Wire.startStuck = stuckAtStart;
    Wire.stuck = !stuckAtStart;
    f.now = UINT32_MAX - 100;
    assert(f.next() == Progress::Waiting);
    assert(f.next(999) == Progress::Waiting);
    assert(f.next(1) == Progress::Failed && !Wire.reads);
    assert(f.value == -1 && f.sampledAt == 123);
    Wire.startStuck = Wire.stuck = false;
    assert(f.finish() == Progress::Ready && f.finish() == Progress::Sample);
  }
}

static void cancel() {
  Fixture f;
  assert(f.finish() == Progress::Ready);
  assert(f.next() == Progress::Waiting);
  const auto transfers = Wire.transfers;
  f.sensor.reset();
  assert(!f.sensor.pending() && Wire.transfers == transfers);
  assert(f.finish() == Progress::Ready && !Wire.reads);
  Wire.range = 538;
  assert(f.finish() == Progress::Sample && f.value == 538 && Wire.reads == 1);
}

static void transportRecovery() {
  Fixture reference;
  assert(reference.finish() == Progress::Ready && reference.finish() == Progress::Sample);
  const unsigned transfers = Wire.transfers;
  // Lose one transaction at every possible point, including private-page
  // selection/restoration and the final interrupt clear. No reading may leak.
  for (unsigned i = 1; i <= transfers; ++i) {
    Fixture f;
    Wire.nackTransfer = int(i);
    auto progress = f.finish();
    if (progress == Progress::Ready) progress = f.finish();
    assert(progress == Progress::Failed && f.value == -1 && f.sampledAt == 123);
    assert(f.finish() == Progress::Ready && f.finish() == Progress::Sample);
  }
  Fixture f;
  assert(f.finish() == Progress::Ready);
  Wire.shortRegister = 0x14;
  assert(f.finish() == Progress::Failed && f.value == -1);
  Wire.shortRegister = -1;
  assert(f.finish() == Progress::Ready);
  Wire.failRead = 11;
  assert(f.finish() == Progress::Failed && f.value == -1);
  Wire.failRead = -1;
  Wire.dropByte = 1;
  assert(f.next() == Progress::Failed);
}

int main() {
  identification();
  configuration();
  singleShot();
  timeouts();
  cancel();
  transportRecovery();
  std::puts("VL53L0X identification, tuning, single-shot, invalid ranges, timeouts and recovery passed.");
}
