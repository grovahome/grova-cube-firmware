#pragma once

#include <Wire.h>

#include "controller/single_sensor.h"
#include "modules/physical_signals.h"

namespace founderDevices {
// The caller owns Wire and mux selection. Each pass performs one short batch
// of transfers. NVM, calibration and single-shot conversion waits yield the bus.
// Register sequence adapted from Pololu VL53L0X Arduino 1.3.1 and STSW-IMG005.
// See the notices below and docs/third-party/VL53L0X.txt for redistribution.
class Vl53l0xSensor final : public SingleSensor {
 public:
  static constexpr uint8_t Address = 0x29;

  bool pending() const override { return phase_ != Phase::Identify && phase_ != Phase::Idle; }
  void reset() override {
    phase_ = Phase::Identify;
    issue_ = Issue::None;
  }

  Progress step(uint32_t now, float& millimeters, uint32_t& sampledAtMs) override {
    // Other chips share 0x29. Check all three identification bytes even when
    // resuming a configuration after the mux has been deselected.
    uint8_t id[3];
    if (!readBytes(0xC0, id, sizeof(id)) || id[0] != 0xEE || id[1] != 0xAA || id[2] != 0x10) {
      reset();
      return Progress::Failed;
    }
    page_ = 0;
    auto result = advance(now, millimeters, sampledAtMs);
    // Always return to the identification page, including on an aborted
    // private-register operation. Retry a failed restore once before yielding.
    if (!selectPage(0)) {
      selectPage(0);
      result = Progress::Failed;
    }
    if (result == Progress::Failed) reset();
    return result;
  }

 private:
  enum class Phase : uint8_t {
    Identify, RequestSpads, WaitSpads, ApplySpads, Tune, StartCalibration,
    WaitVhv, WaitPhase, Idle, Ranging
  };
  static constexpr uint8_t Start = 0x00, Sequence = 0x01, Clear = 0x0B, Interrupt = 0x13;
  static constexpr uint8_t RangeStatus = 0x14, SpadMap = 0xB0, RangeSequence = 0xE8;
  static constexpr uint32_t TimeoutMs = 1000;
  Phase phase_ = Phase::Identify;
  uint8_t page_ = 0, stopVariable_ = 0, spadInfo_ = 0, tuningIndex_ = 0;
  uint32_t started_ = 0;

  static bool readBytes(uint8_t reg, uint8_t* bytes, uint8_t length) {
    Wire.beginTransmission(Address);
    if (Wire.write(reg) != 1) {
      Wire.endTransmission();
      return false;
    }
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(Address, length) != length) return false;
    for (uint8_t i = 0; i < length; ++i) {
      const int value = Wire.read();
      if (value < 0) return false;
      bytes[i] = uint8_t(value);
    }
    return true;
  }

  static bool read(uint8_t reg, uint8_t& value) { return readBytes(reg, &value, 1); }

  static bool writeBytes(uint8_t reg, const uint8_t* bytes, uint8_t length) {
    Wire.beginTransmission(Address);
    bool queued = Wire.write(reg) == 1;
    for (uint8_t i = 0; queued && i < length; ++i) queued = Wire.write(bytes[i]) == 1;
    return Wire.endTransmission() == 0 && queued;
  }

  static bool write(uint8_t reg, uint8_t value) { return writeBytes(reg, &value, 1); }

  bool selectPage(uint8_t page) {
    if (page == page_) return true;
    if (page) page_ = page;  // Even an unacknowledged switch may have taken effect.
    if (!write(0xFF, page)) return false;
    page_ = page;
    return true;
  }

  static bool modify(uint8_t reg, uint8_t mask, uint8_t bits) {
    uint8_t previous;
    return read(reg, previous) && write(reg, (previous & ~mask) | bits);
  }

  // The factory stop variable on page 1 must be restored before each shot.
  bool accessStopVariable(bool restore) {
    return write(0x80, 1) && selectPage(1) && write(0x00, 0) &&
           (restore ? write(0x91, stopVariable_) : read(0x91, stopVariable_)) &&
           write(0x00, 1) && selectPage(0) && write(0x80, 0);
  }

  bool applySpads() {
    // Retain only the requested number of factory-qualified reference SPADs.
    // The first twelve positions are non-aperture detectors.
    uint8_t map[6];
    uint8_t remaining = spadInfo_ & 0x7F;
    const uint8_t first = (spadInfo_ & 0x80) ? 12 : 0;
    if (!remaining || !readBytes(SpadMap, map, sizeof(map))) return false;
    for (int i = 0; i < 48; ++i) {
      const uint8_t bit = 1U << (i % 8);
      if (i < first || !remaining) map[i / 8] &= ~bit;
      else if (map[i / 8] & bit) --remaining;
    }
    return !remaining && selectPage(1) && write(0x4F, 0) && write(0x4E, 0x2C) &&
           selectPage(0) && write(0xB6, 0xB4) && writeBytes(SpadMap, map, sizeof(map));
  }

  Progress tune() {
    // ST DefaultTuningSettings in order. Each entry names its page so a batch
    // can end anywhere without leaving the sensor on a private page.
    struct Setting { uint8_t page, reg, value; };
    static constexpr Setting settings[] = {
      {1, 0x00, 0x00}, {0, 0x09, 0x00}, {0, 0x10, 0x00}, {0, 0x11, 0x00},
      {0, 0x24, 0x01}, {0, 0x25, 0xFF}, {0, 0x75, 0x00}, {1, 0x4E, 0x2C},
      {1, 0x48, 0x00}, {1, 0x30, 0x20}, {0, 0x30, 0x09}, {0, 0x54, 0x00},
      {0, 0x31, 0x04}, {0, 0x32, 0x03}, {0, 0x40, 0x83}, {0, 0x46, 0x25},
      {0, 0x60, 0x00}, {0, 0x27, 0x00}, {0, 0x50, 0x06}, {0, 0x51, 0x00},
      {0, 0x52, 0x96}, {0, 0x56, 0x08}, {0, 0x57, 0x30}, {0, 0x61, 0x00},
      {0, 0x62, 0x00}, {0, 0x64, 0x00}, {0, 0x65, 0x00}, {0, 0x66, 0xA0},
      {1, 0x22, 0x32}, {1, 0x47, 0x14}, {1, 0x49, 0xFF}, {1, 0x4A, 0x00},
      {0, 0x7A, 0x0A}, {0, 0x7B, 0x00}, {0, 0x78, 0x21}, {1, 0x23, 0x34},
      {1, 0x42, 0x00}, {1, 0x44, 0xFF}, {1, 0x45, 0x26}, {1, 0x46, 0x05},
      {1, 0x40, 0x40}, {1, 0x0E, 0x06}, {1, 0x20, 0x1A}, {1, 0x43, 0x40},
      {0, 0x34, 0x03}, {0, 0x35, 0x44}, {1, 0x31, 0x04}, {1, 0x4B, 0x09},
      {1, 0x4C, 0x05}, {1, 0x4D, 0x04}, {0, 0x44, 0x00}, {0, 0x45, 0x20},
      {0, 0x47, 0x08}, {0, 0x48, 0x28}, {0, 0x67, 0x00}, {0, 0x70, 0x04},
      {0, 0x71, 0x01}, {0, 0x72, 0xFE}, {0, 0x76, 0x00}, {0, 0x77, 0x00},
      {1, 0x0D, 0x01}, {0, 0x80, 0x01}, {0, 0x01, 0xF8}, {1, 0x8E, 0x01},
      {1, 0x00, 0x01}, {0, 0x80, 0x00},
    };
    constexpr unsigned count = sizeof(settings) / sizeof(settings[0]);
    for (int i = 0; i < 8 && tuningIndex_ < count; ++i) {
      const auto& entry = settings[tuningIndex_++];
      if (!selectPage(entry.page) || !write(entry.reg, entry.value)) return Progress::Failed;
    }
    if (tuningIndex_ == count) phase_ = Phase::StartCalibration;
    return Progress::Waiting;
  }

  Progress wait(Phase phase, uint32_t now) {
    phase_ = phase;
    started_ = now;
    return Progress::Waiting;
  }

  Progress advance(uint32_t now, float& millimeters, uint32_t& sampledAtMs) {
    uint8_t value;
    switch (phase_) {
      case Phase::Identify:
        if (!modify(0x89, 1, 1) || !write(0x88, 0) || !accessStopVariable(false)) return Progress::Failed;
        return wait(Phase::RequestSpads, now);
      case Phase::RequestSpads: {
        const uint8_t signalLimit[] = {0, 0x20};  // 0.25 MCPS in Q9.7
        if (!modify(0x60, 0x12, 0x12) || !writeBytes(0x44, signalLimit, sizeof(signalLimit)) ||
            !write(Sequence, 0xFF) || !write(0x80, 1) || !selectPage(1) || !write(0x00, 0) ||
            !selectPage(6) || !modify(0x83, 4, 4) || !selectPage(7) || !write(0x81, 1) ||
            !write(0x80, 1) || !write(0x94, 0x6B) || !write(0x83, 0)) return Progress::Failed;
        return wait(Phase::WaitSpads, now);
      }
      case Phase::WaitSpads:
        if (now - started_ >= TimeoutMs || !selectPage(7) || !read(0x83, value)) return Progress::Failed;
        if (!value) return Progress::Waiting;
        if (value == 0xFF || !write(0x83, 1) || !read(0x92, spadInfo_) || !write(0x81, 0) ||
            !selectPage(6) || !modify(0x83, 4, 0) || !selectPage(1) || !write(0x00, 1) ||
            !selectPage(0) || !write(0x80, 0)) return Progress::Failed;
        return wait(Phase::ApplySpads, now);
      case Phase::ApplySpads:
        if (!applySpads()) return Progress::Failed;
        tuningIndex_ = 0;
        return wait(Phase::Tune, now);
      case Phase::Tune:
        return tune();
      case Phase::StartCalibration: {
        // With the fixed tuning above, disabling TCC gives 578 final-range
        // macro clocks including pre-range. Encoded as 0x0290 (~34 ms budget).
        const uint8_t timeout[] = {0x02, 0x90};
        if (!write(0x0A, 4) || !modify(0x84, 0x10, 0) || !write(Clear, 1) ||
            !write(Sequence, RangeSequence) || !writeBytes(0x71, timeout, sizeof(timeout)) ||
            !write(Sequence, 1) || !write(Start, 0x41)) return Progress::Failed;
        return wait(Phase::WaitVhv, now);
      }
      case Phase::WaitVhv:
      case Phase::WaitPhase:
        if (now - started_ >= TimeoutMs || !read(Interrupt, value)) return Progress::Failed;
        if (!(value & 0x1F)) return Progress::Waiting;
        if ((value & 0x1F) != 4 || !write(Clear, 1) || !write(Start, 0)) return Progress::Failed;
        if (phase_ == Phase::WaitVhv) {
          if (!write(Sequence, 2) || !write(Start, 1)) return Progress::Failed;
          return wait(Phase::WaitPhase, now);
        }
        if (!write(Sequence, RangeSequence) || !read(Sequence, value) || value != RangeSequence)
          return Progress::Failed;
        phase_ = Phase::Idle;
        return Progress::Ready;
      case Phase::Idle:
        // A reset or an uncleared previous interrupt must not yield a stale reading.
        if (!read(Sequence, value) || value != RangeSequence || !read(Interrupt, value) ||
            (value & 0x1F) || !accessStopVariable(true) || !write(Start, 1)) return Progress::Failed;
        return wait(Phase::Ranging, now);
      case Phase::Ranging:
        return pollRange(now, millimeters, sampledAtMs);
    }
    return Progress::Failed;
  }

  Progress pollRange(uint32_t now, float& millimeters, uint32_t& sampledAtMs) {
    uint8_t value;
    if (now - started_ >= TimeoutMs || !read(Start, value) || value == 0xFF) return Progress::Failed;
    if (value & 1) return Progress::Waiting;
    if (!read(Interrupt, value) || value == 0xFF) return Progress::Failed;
    if (!(value & 0x1F)) return Progress::Waiting;
    uint8_t result[12];
    if (!readBytes(RangeStatus, result, sizeof(result)) || !write(Clear, 1)) return Progress::Failed;
    phase_ = Phase::Idle;
    // ST DEVICEERROR_RANGECOMPLETE is 11 in bits 6:3. Only a completed
    // result can be compared with the supported distance limits.
    if ((value & 0x1F) != 4 || ((result[0] >> 3) & 0x0F) != 11) {
      issue_ = Issue::InvalidRange;
      return Progress::Invalid;
    }
    const uint16_t mm = (uint16_t(result[10]) << 8) | result[11];
    const auto& bounds = physicalSignals::VL53L0XBounds;
    if (mm < bounds.minimum || mm > bounds.maximum) {
      issue_ = Issue::OutOfRange;
      return Progress::Invalid;
    }
    issue_ = Issue::None;
    millimeters = mm;
    sampledAtMs = started_;
    return Progress::Sample;
  }
};
}  // namespace founderDevices

/*
Copyright (c) 2017-2022 Pololu Corporation.  For more information, see

https://www.pololu.com/
https://forum.pololu.com/

Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without
restriction, including without limitation the rights to use,
copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following
conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.

=================================================================

Most of the functionality of this library is based on the VL53L0X
API provided by ST (STSW-IMG005), and some of the explanatory
comments are quoted or paraphrased from the API source code, API
user manual (UM2039), and the VL53L0X datasheet.

The following applies to source code reproduced or derived from
the API:

-----------------------------------------------------------------

Copyright © 2016, STMicroelectronics International N.V.  All
rights reserved.

Redistribution and use in source and binary forms, with or
without modification, are permitted provided that the following
conditions are met:
* Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.
* Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the following
disclaimer in the documentation and/or other materials provided
with the distribution.
* Neither the name of STMicroelectronics nor the
names of its contributors may be used to endorse or promote
products derived from this software without specific prior
written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, AND
NON-INFRINGEMENT OF INTELLECTUAL PROPERTY RIGHTS ARE DISCLAIMED.
IN NO EVENT SHALL STMICROELECTRONICS INTERNATIONAL N.V. BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT
OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
DAMAGE.

-----------------------------------------------------------------
*/
