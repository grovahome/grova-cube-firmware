#pragma once

#include <Wire.h>

namespace founderDevices {
namespace ltr390 {
// Register-level reads keep transport errors separate from UV counts. No
// per-probe allocation or restart of the shared Wire bus is needed.
constexpr uint8_t Address = 0x53;
constexpr uint8_t MainControl = 0x00, PartId = 0x06, MainStatus = 0x07, UvData = 0x10;
constexpr uint8_t Reset = 0x10, UvEnabled = 0x0A, DataReady = 0x08;

inline bool read(uint8_t reg, uint8_t* bytes, uint8_t size) {
  Wire.beginTransmission(Address);
  if (Wire.write(reg) != 1) {
    Wire.endTransmission();
    return false;
  }
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(Address, size) != size) return false;
  for (uint8_t i = 0; i < size; ++i) {
    const int value = Wire.read();
    if (value < 0) return false;
    bytes[i] = uint8_t(value);
  }
  return true;
}

inline bool writeControl(uint8_t value) {
  Wire.beginTransmission(Address);
  const bool queued = Wire.write(MainControl) == 1 && Wire.write(value) == 1;
  const auto status = Wire.endTransmission();
  // Reset can take effect before ACK. Only tolerate a NACK here, then
  // verify identity and standby on the next probe before enabling UV.
  return queued && (status == 0 || (value == Reset && (status == 2 || status == 3)));
}

inline bool identified() {
  uint8_t id;
  return read(PartId, &id, 1) && (id >> 4) == 0xB;
}

inline bool startReset() {
  return identified() && writeControl(Reset);
}

inline bool controlMatches(uint8_t expected) {
  uint8_t control;
  constexpr uint8_t mask = Reset | UvEnabled;
  return read(MainControl, &control, 1) && (control & mask) == expected;
}

inline bool enableUv() {
  return identified() && controlMatches(0) && writeControl(UvEnabled) && controlMatches(UvEnabled);
}

enum class Reading { Failed, Waiting, Sample };

inline Reading sample(float& uv) {
  // A sensor reset between probes leaves standby looking like a normal wait.
  // ALS mode can also set DataReady, but its readings are not UV samples.
  if (!controlMatches(UvEnabled)) return Reading::Failed;
  uint8_t status;
  if (!read(MainStatus, &status, 1) || status == 0xFF) return Reading::Failed;
  if (!(status & DataReady)) return Reading::Waiting;
  uint8_t bytes[3];
  if (!read(UvData, bytes, sizeof(bytes)) || (bytes[2] & 0xF0)) return Reading::Failed;
  const uint32_t raw = bytes[0] | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16);
  uv = raw / 2300.0f;
  return Reading::Sample;
}
}  // namespace ltr390
}  // namespace founderDevices
