#pragma once

#include <math.h>
#include <stdint.h>

namespace founderModules {

// One instance per isolated Soil R02 port. The caller owns founderBus::Scope
// for one step only. Register definitions follow TI SNOSCY5C, tables 6-1..6-5.
class Fdc1004 {
 public:
  struct Zone {
    int32_t raw = 0;
    uint8_t capdac = 0;
    float pf = NAN, filtered = NAN;
    uint32_t sampled = 0;
    bool valid = false, saturated = false, acquired = false;
  };

  bool identified() const { return identified_; }
  bool startsSweep() const { return phase_ == Phase::Manufacturer; }
  uint32_t errors() const { return errors_; }
  const char* status() const { return status_; }
  bool due(uint32_t now) const { return now - waitingSince_ >= waitMs_; }
  const Zone& zone(unsigned index) const {
    static const Zone unavailable;
    return index < 4 ? zones_[index] : unavailable;
  }

  // Index 0 is Z01 (bottom). Code -1 enables automatic ranging.
  bool setCapdac(unsigned index, int code) {
    if (index >= 4 || code < -1 || code > 31) return false;
    const bool automatic = code < 0;
    if (automatic == automatic_[index] && (automatic || code == codes_[index])) return true;
    automatic_[index] = automatic;
    if (!automatic) codes_[index] = uint8_t(code);
    // A pending result belongs to the old configuration. Discard the partial
    // sweep and reset after identification to clear any outstanding DONE bit.
    zones_[index] = Zone{};
    previous_[index] = NAN;
    phase_ = Phase::Manufacturer;
    resetRequired_ = true;
    status_ = "probing";
    return true;
  }

  // At most one register operation, including when the conversion is late.
  template <class Bus>
  void step(Bus& bus, uint32_t now) {
    if (!due(now)) return;
    waitMs_ = 0;
    if (phase_ != Phase::Manufacturer && now - sweepStart_ >= 4000) return fail(now, "sweep_timeout");
    if ((phase_ == Phase::WaitReset || phase_ == Phase::WaitDone ||
         phase_ == Phase::ReadHigh || phase_ == Phase::ReadLow) && now - started_ >= 500)
      return fail(now, "timeout");

    uint16_t value = 0;
    switch (phase_) {
      case Phase::Manufacturer:
        sweepStart_ = now;
        slot_ = 0;
        if (!read(bus, 0xFE, value)) return fail(now, "io_error");
        if (value != 0x5449) return fail(now, "wrong_id");
        phase_ = Phase::Device;
        break;
      case Phase::Device:
        if (!read(bus, 0xFF, value)) return fail(now, "io_error");
        if (value != 0x1004) return fail(now, "wrong_id");
        identified_ = true;
        if (resetRequired_) status_ = "measuring";
        phase_ = resetRequired_ ? Phase::Reset : Phase::Configure;
        break;
      case Phase::Reset:
        if (!write(bus, Control, 0x8000)) return fail(now, "io_error");
        started_ = now;
        wait(now, 10);
        phase_ = Phase::WaitReset;
        break;
      case Phase::WaitReset:
        if (!read(bus, Control, value)) return fail(now, "io_error");
        if (value & 0x8000) return wait(now, 5);
        if (value != 0) return fail(now, "reset_error");
        resetRequired_ = false;
        phase_ = Phase::Configure;
        break;
      case Phase::Configure:
        if (!write(bus, 0x08 + slot_, configuration())) return fail(now, "io_error");
        phase_ = Phase::Verify;
        break;
      case Phase::Verify:
        if (!read(bus, 0x08 + slot_, value)) return fail(now, "io_error");
        if (value != configuration()) return fail(now, "config_error");
        phase_ = Phase::Trigger;
        break;
      case Phase::Trigger:
        // RATE=01 (100 S/s), REPEAT=0, exactly one MEAS bit.
        if (!write(bus, Control, 0x0400 | (0x80 >> slot_))) return fail(now, "io_error");
        started_ = now;
        wait(now, 10);
        phase_ = Phase::WaitDone;
        break;
      case Phase::WaitDone:
        if (!read(bus, Control, value)) return fail(now, "io_error");
        // Reject reset, reserved bits, a different rate or a repeated sequence.
        if ((value & 0xFF00) != 0x0400) return fail(now, "control_error");
        if (!(value & 0x0F)) return wait(now, 5);
        if ((value & 0x0F) != (0x08 >> slot_)) return fail(now, "unexpected_done");
        phase_ = Phase::ReadHigh;
        break;
      case Phase::ReadHigh:
        if (!read(bus, 2 * slot_, high_)) return fail(now, "io_error");
        phase_ = Phase::ReadLow;
        break;
      case Phase::ReadLow: {
        if (!read(bus, 2 * slot_ + 1, value)) return fail(now, "io_error");
        if (value & 0xFF) return fail(now, "data_error");
        const int32_t bits = (int32_t(high_) << 8) | (value >> 8);
        pending_[slot_].raw = bits >= 0x800000 ? bits - 0x1000000 : bits;
        pending_[slot_].sampled = started_;
        if (++slot_ < 4) {
          phase_ = Phase::Configure;
        } else {
          publish();
          phase_ = Phase::Manufacturer;
          wait(sweepStart_, 1000);
        }
        break;
      }
    }
  }

 private:
  static constexpr uint8_t Address = 0x50, Control = 0x0C;
  enum class Phase : uint8_t {
    Manufacturer, Device, Reset, WaitReset, Configure, Verify, Trigger, WaitDone, ReadHigh, ReadLow
  };
  struct Conversion {
    int32_t raw;
    uint32_t sampled;
  };
  Conversion pending_[4] = {};
  Zone zones_[4];
  float previous_[4] = {NAN, NAN, NAN, NAN};
  uint8_t codes_[4] = {};
  bool automatic_[4] = {true, true, true, true};
  bool identified_ = false, resetRequired_ = true;
  Phase phase_ = Phase::Manufacturer;
  uint8_t slot_ = 0;
  uint16_t high_ = 0, waitMs_ = 0;
  uint32_t waitingSince_ = 0, sweepStart_ = 0, started_ = 0, errors_ = 0;
  const char* status_ = "probing";

  uint16_t configuration() const {
    // CHA = CIN4..CIN1 for Z01..Z04. CHB = CAPDAC, even at code zero.
    return uint16_t(((3 - slot_) << 13) | (4 << 10) | (codes_[slot_] << 5));
  }
  void wait(uint32_t since, uint16_t ms) {
    waitingSince_ = since;
    waitMs_ = ms;
  }
  void fail(uint32_t now, const char* reason) {
    if (errors_ != UINT32_MAX) ++errors_;
    identified_ = false;
    resetRequired_ = true;
    status_ = reason;
    for (unsigned i = 0; i < 4; ++i) {
      zones_[i] = Zone{};
      previous_[i] = NAN;
    }
    phase_ = Phase::Manufacturer;
    wait(now, 1000);
  }
  static float median(float a, float b, float c) {
    if (a <= b) return c < a ? a : (c > b ? b : c);
    return c < b ? b : (c > a ? a : c);
  }
  void publish() {
    // Never expose a profile assembled from different sweeps.
    bool ranging = false, saturated = false;
    for (unsigned i = 0; i < 4; ++i) {
      Zone& z = zones_[i];
      const float last = z.pf;
      z.raw = pending_[i].raw;
      z.acquired = true;
      z.sampled = pending_[i].sampled;
      z.capdac = codes_[i];
      const float residual = z.raw / 524288.0f;
      z.saturated = fabsf(residual) >= 15.0f;
      // Recenter before the specified limit where possible. Move four
      // codes per sweep even if the converter clipped the residual.
      if (automatic_[i]) {
        if (residual >= 12.5f) codes_[i] = z.capdac < 28 ? z.capdac + 4 : 31;
        if (residual <= -12.5f) codes_[i] = z.capdac > 3 ? z.capdac - 4 : 0;
      }
      const bool changed = z.capdac != codes_[i];
      ranging |= changed;
      saturated |= z.saturated && !changed;
      z.valid = !z.saturated && !changed;
      z.pf = z.valid ? residual + 3.125f * z.capdac : NAN;
      z.filtered = z.valid && isfinite(previous_[i]) ? median(previous_[i], last, z.pf) : z.pf;
      previous_[i] = z.valid ? last : NAN;
    }
    status_ = saturated ? "saturated" : ranging ? "ranging" : "ok";
  }

  template <class Bus>
  static bool read(Bus& bus, uint8_t reg, uint16_t& value) {
    bus.beginTransmission(Address);
    if (bus.write(reg) != 1) {
      bus.endTransmission();
      return false;
    }
    if (bus.endTransmission(false) != 0 || bus.requestFrom(Address, uint8_t(2)) != 2) return false;
    const int high = bus.read(), low = bus.read();
    if (high < 0 || low < 0) return false;
    value = uint16_t((high << 8) | low);
    return true;
  }
  template <class Bus>
  static bool write(Bus& bus, uint8_t reg, uint16_t value) {
    bus.beginTransmission(Address);
    const uint8_t bytes[] = {reg, uint8_t(value >> 8), uint8_t(value)};
    const bool queued = bus.write(bytes, sizeof(bytes)) == sizeof(bytes);
    return bus.endTransmission() == 0 && queued;
  }
};

}  // namespace founderModules
