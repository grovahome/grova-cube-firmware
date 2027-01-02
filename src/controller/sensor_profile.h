#pragma once

#include <Wire.h>
#include <math.h>
#include <string.h>
#include <strings.h>

#include "controller/i2c_bus.h"
#include "controller/sensor_catalog.h"

namespace founderProfiles {
enum class Protocol : uint8_t { BH1750, TMP102, MCP9808, Register };

// The saved representation has no pointers, bools or implicit padding.
// Only Register uses the raw decoding fields. No profile supplies code,
// arbitrary command sequences, timing loops or bus configuration.
struct Profile {
  char model[29] = {};
  uint8_t address = 0;
  Protocol protocol = Protocol::Register;
  uint8_t reg = 0;
  SignalId signal = SIGNAL_COUNT;
  uint8_t bytes = 0, isSigned = 0, littleEndian = 0, shift = 0;
  float scale = 1, offset = 0;
};
static_assert(sizeof(Profile) == 48, "Check stored profile layout before changing it");

inline bool same(const Profile& a, const Profile& b) {
  return a.address == b.address && a.protocol == b.protocol && a.signal == b.signal &&
         a.reg == b.reg && a.bytes == b.bytes && a.isSigned == b.isSigned &&
         a.littleEndian == b.littleEndian && a.shift == b.shift &&
         a.scale == b.scale && a.offset == b.offset && !strncmp(a.model, b.model, sizeof(a.model));
}

inline bool valid(const Profile& p) {
  namespace catalog = founderDevices::catalog;
  // Check the raw representation before evaluating an enum from storage.
  uint32_t id;
  static_assert(sizeof(id) == sizeof(p.signal), "Profile signal ID width");
  memcpy(&id, &p.signal, sizeof(id));
  if (id >= SIGNAL_COUNT || !catalog::sensorAddress(p.address) ||
      !catalog::validModelName(p.model) || (p.model[0] >= '0' && p.model[0] <= '9') ||
      !strcasecmp(p.model, "SHT41") || !strcasecmp(p.model, catalog::Bmp280.name)) return false;
  for (const auto& candidate : catalog::Candidates) {
    if (candidate.address == p.address || !strcasecmp(candidate.model.name, p.model)) return false;
  }
  if (p.protocol == Protocol::Register) {
    return strcasecmp(p.model, "BH1750") && strcasecmp(p.model, "TMP102") &&
           strcasecmp(p.model, "MCP9808") && (p.bytes == 1 || p.bytes == 2) &&
           p.isSigned <= 1 && p.littleEndian <= 1 && p.shift < p.bytes * 8 &&
           p.scale != 0 && fabsf(p.scale) <= 1000000 && fabsf(p.offset) <= 1000000;
  }
  if (p.reg || p.bytes || p.isSigned || p.littleEndian || p.shift || p.scale != 1 || p.offset != 0) return false;
  switch (p.protocol) {
    case Protocol::BH1750:
      return !strcmp(p.model, "BH1750") && (p.address == 0x23 || p.address == 0x5C) &&
             p.signal == SIGNAL_LIGHT_LUX;
    case Protocol::TMP102:
      return !strcmp(p.model, "TMP102") && p.address >= 0x48 && p.address <= 0x4B &&
             p.signal == SIGNAL_CLIMATE_TEMPERATURE_C;
    case Protocol::MCP9808:
      return !strcmp(p.model, "MCP9808") && p.address >= 0x18 && p.address <= 0x1F &&
             p.signal == SIGNAL_CLIMATE_TEMPERATURE_C;
    default: return false;
  }
}

// Called on the selected port. Probe only addresses, never EEPROM contents.
// The M24C32-DF array and ID page respond together on both R02 modules.
// Reserve this pair even while the measuring chip is unavailable. A lone
// 0x5C remains usable by a BH1750 on another port. No module type is inferred.
inline founderBus::ProbeResult probeModuleConflict(uint8_t address) {
  using founderBus::ProbeResult;
  constexpr uint8_t array = 0x54, idPage = 0x5C, soil = 0x50;
  if (address == idPage) return founderBus::probeAddress(array);
  if (address == soil) {
    const auto first = founderBus::probeAddress(array);
    if (first != ProbeResult::Present) return first;
  } else if (address != array) {
    return ProbeResult::Absent;
  }
  return founderBus::probeAddress(idPage);
}

// The caller holds the selected lane only for the duration of step().
// An ACK alone never marks the device ready. For chips without an ID the
// operator selects the model and the first plausible reading confirms the link.
class Sensor final : public founderDevices::SingleSensor {
 public:
  void configure(const Profile& profile) {
    enabled_ = valid(profile);
    if (enabled_) profile_ = profile;
    reset();
  }
  bool matches(const Profile& profile) const { return enabled_ && same(profile_, profile); }
  void reset() override {
    ready_ = converting_ = first_ = false;
    issue_ = Issue::None;
  }
  bool pending() const override { return converting_ || first_; }
  bool waiting(uint32_t now) const { return converting_ && now - startedAt_ < 180; }

  Progress step(uint32_t now, float& value, uint32_t& sampledAtMs) override {
    if (!enabled_) return Progress::Failed;
    if (waiting(now)) return Progress::Waiting;
    // A module can replace an installed profile between conversions, even
    // during a one-shot measurement. An uncertain probe also blocks access.
    if (probeModuleConflict(profile_.address) != founderBus::ProbeResult::Absent) return failed();
    if (first_) {
      first_ = false;
      value = firstValue_;
      sampledAtMs = startedAt_;
      return Progress::Sample;
    }
    float next = NAN;
    if (!converting_) startedAt_ = now;
    if (profile_.protocol == Protocol::BH1750) {
      if (!converting_) {
        if (!send(0x20, true)) return failed();  // One-time high-resolution mode.
        converting_ = true;
        return Progress::Waiting;
      }
      converting_ = false;
      uint16_t raw;
      if (!receive(2, raw)) return failed();
      if (raw != 0xFFFF) next = raw / 1.2f;  // Saturation is not a usable measurement.
    } else if (!readRegisters(next)) {
      return failed();
    }
    const auto& range = physicalSignals::find(profile_.signal)->mqtt;
    if (!(next >= range.minimum && next <= range.maximum)) {
      if (!ready_) return failed();
      issue_ = Issue::OutOfRange;
      return Progress::Invalid;
    }
    issue_ = Issue::None;
    // The normal device service separates discovery from sampling. Publish
    // this same verified measurement on the next turn, with its original time.
    if (!ready_) {
      ready_ = first_ = true;
      firstValue_ = next;
      return Progress::Ready;
    }
    value = next;
    sampledAtMs = startedAt_;
    return Progress::Sample;
  }

 private:
  Profile profile_;
  bool enabled_ = false, ready_ = false, converting_ = false, first_ = false;
  uint32_t startedAt_ = 0;
  float firstValue_ = NAN;

  Progress failed() {
    reset();
    return Progress::Failed;
  }
  bool send(uint8_t byte, bool stop) const {
    Wire.beginTransmission(profile_.address);
    const bool queued = Wire.write(byte) == 1;
    return Wire.endTransmission(stop || !queued) == 0 && queued;
  }
  bool receive(uint8_t bytes, uint16_t& raw) const {
    if (Wire.requestFrom(profile_.address, bytes) != bytes) return false;
    raw = 0;
    for (uint8_t i = 0; i < bytes; ++i) {
      const int byte = Wire.read();
      if (byte < 0) return false;
      raw = uint16_t((raw << 8) | byte);
    }
    return true;
  }
  bool read(uint8_t reg, uint16_t& raw, uint8_t bytes = 2) const {
    return send(reg, false) && receive(bytes, raw);
  }
  static int32_t signedValue(uint16_t raw, unsigned bits) {
    const int32_t span = int32_t(1) << bits;
    return raw >= span / 2 ? raw - span : raw;
  }
  bool readRegisters(float& value) const {
    uint16_t raw, config;
    switch (profile_.protocol) {
      case Protocol::TMP102: {
        // Require both resolution bits, continuous conversions and zero reserved bits.
        if (!read(1, config) || (config & 0x610F) != 0x6000 || !read(0, raw)) return false;
        const bool extended = config & 0x10;
        if (extended ? (raw & 7) != 1 : (raw & 15) != 0) return false;
        const auto temp = signedValue(raw >> (extended ? 3 : 4), extended ? 13 : 12) / 16.0f;
        if (temp >= -55 && temp <= 150) value = temp;
        return true;
      }
      case Protocol::MCP9808: {
        // Verify manufacturer, part (any revision) and active mode on each read.
        if (!read(6, raw) || raw != 0x0054 || !read(7, raw) || (raw >> 8) != 0x04 ||
            !read(1, config) || (config & 0x0100) || !read(5, raw)) return false;
        const auto temp = signedValue(raw & 0x1FFF, 13) / 16.0f;
        if (temp >= -40 && temp <= 125) value = temp;
        return true;
      }
      case Protocol::Register: {
        if (!read(profile_.reg, raw, profile_.bytes)) return false;
        if (profile_.littleEndian && profile_.bytes == 2) raw = uint16_t((raw >> 8) | (raw << 8));
        raw >>= profile_.shift;
        const int32_t number = profile_.isSigned ? signedValue(raw, profile_.bytes * 8 - profile_.shift) : raw;
        value = number * profile_.scale + profile_.offset;
        return true;
      }
      default: return false;
    }
  }
};
}  // namespace founderProfiles
