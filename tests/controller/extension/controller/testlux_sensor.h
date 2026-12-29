#pragma once

#include <Wire.h>

#include "controller/single_conversion_sensor.h"

namespace founderDevices {
// Test-only implementation of the generated hooks. No sensor driver from
// this directory is on the production build's include path.
struct TestLuxProtocol {
  static bool identify(uint8_t address) {
    return address == Wire.testLuxAddress && (Wire.mask & Wire.testLuxMask);
  }
  static bool start(uint8_t address) {
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
  }
  static ConversionReading read(uint8_t address, float& value) {
    if (Wire.requestFrom(address, uint8_t(1)) != 1) return ConversionReading::Failed;
    const int raw = Wire.read();
    if (raw < 0) return ConversionReading::Failed;
    value = raw;
    return ConversionReading::Sample;
  }
};
}  // namespace founderDevices
