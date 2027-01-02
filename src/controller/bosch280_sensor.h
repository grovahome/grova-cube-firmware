#pragma once

#include <Wire.h>
#include <math.h>

namespace founderDevices {
// Both Bosch variants share the temperature/pressure registers and trim layout.
// Keep the bus scoped to the caller's lane, including on a failed transfer.
class Bosch280Sensor {
 public:
  enum class Progress : uint8_t { Waiting, Ready, Failed };

  bool reset(uint8_t address) {
    address_ = address;
    uint8_t id;
    if (!read(0xD0, &id, 1) || (id != 0x60 && id != 0x58)) return false;
    bmp_ = id == 0x58;
    if (!write(0xE0, 0xB6)) return false;
    started_ = millis();
    phase_ = Phase::Calibration;
    return true;
  }

  bool isBmp() const { return bmp_; }

  bool pollDue(uint32_t now) const {
    switch (phase_) {
      case Phase::Calibration: return now - started_ >= 10;
      case Phase::Configure: return true;
      case Phase::Warmup: return now - started_ >= 120;
      case Phase::Complete: return false;
    }
    return false;
  }

  Progress poll() {
    if (phase_ == Phase::Calibration) {
      uint8_t status;
      if (!read(0xF3, &status, 1)) return Progress::Failed;
      if (status & 1) return uint32_t(millis()) - started_ < 250 ? Progress::Waiting : Progress::Failed;
      if (!readCalibration()) return Progress::Failed;
      phase_ = Phase::Configure;
      return Progress::Waiting;
    }
    if (phase_ == Phase::Configure) {
      // Reset leaves the sensor asleep. ctrl_hum takes effect on the ctrl_meas write.
      constexpr uint8_t X16 = 5, Normal = (X16 << 5) | (X16 << 2) | 3;
      if ((!bmp_ && !write(0xF2, X16)) || !write(0xF4, Normal)) return Progress::Failed;
      uint8_t settings[3];
      if (bmp_) {
        if (!read(0xF4, settings, 1) || settings[0] != Normal) return Progress::Failed;
      } else if (!read(0xF2, settings, 3) || (settings[0] & 7) != X16 || settings[2] != Normal) {
        return Progress::Failed;
      }
      started_ = millis();
      phase_ = Phase::Warmup;
      return Progress::Waiting;
    }
    phase_ = Phase::Complete;
    return Progress::Ready;
  }

  bool sample(float& temperature, float& humidity, float& pressureHpa) const {
    // A single burst latches all channels from one conversion. Never compensate a partial frame.
    uint8_t data[8];
    if (!read(0xF7, data, bmp_ ? 6 : 8)) return false;
    const uint32_t rawPressure = adc20(data);
    const uint32_t rawTemperature = adc20(data + 3);
    if (rawPressure == 0x80000 && rawTemperature == 0x80000) return false;  // Reset defaults.
    const double delta = rawTemperature / 16384.0 - t1 / 1024.0;
    const double fine = delta * t2 + delta * delta * t3 / 64.0;
    temperature = fine / 5120.0;
    pressureHpa = pressure(rawPressure, fine);
    humidity = bmp_ ? NAN : relativeHumidity((uint16_t(data[6]) << 8) | data[7], fine);
    return isfinite(temperature) && isfinite(pressureHpa) && pressureHpa > 0 && (bmp_ || isfinite(humidity));
  }

 private:
  enum class Phase : uint8_t { Calibration, Configure, Warmup, Complete };
  uint32_t started_ = 0;
  Phase phase_ = Phase::Complete;
  uint8_t address_ = 0;
  bool bmp_ = false;
  uint16_t t1, p1;
  int16_t t2, t3, p2, p3, p4, p5, p6, p7, p8, p9;
  uint8_t h1, h3;
  int16_t h2, h4, h5;
  int8_t h6;

  bool write(uint8_t reg, uint8_t value) const {
    Wire.beginTransmission(address_);
    const bool queued = Wire.write(reg) == 1 && Wire.write(value) == 1;
    return Wire.endTransmission() == 0 && queued;
  }

  bool read(uint8_t first, uint8_t* data, uint8_t size) const {
    Wire.beginTransmission(address_);
    if (Wire.write(first) != 1) {
      Wire.endTransmission();
      return false;
    }
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address_, size) != size) return false;
    for (uint8_t i = 0; i < size; ++i) {
      const int byte = Wire.read();
      if (byte < 0) return false;
      data[i] = uint8_t(byte);
    }
    return true;
  }

  static uint32_t adc20(const uint8_t* bytes) {
    return (uint32_t(bytes[0]) << 12) | (uint32_t(bytes[1]) << 4) | (bytes[2] >> 4);
  }
  static uint16_t littleEndian(const uint8_t* bytes) {
    return uint16_t(bytes[0]) | (uint16_t(bytes[1]) << 8);
  }
  static int16_t signed12(uint16_t value) {
    return value < 0x800 ? value : int(value) - 0x1000;
  }

  bool readCalibration() {
    uint8_t c[26];
    if (!read(0x88, c, bmp_ ? 24 : 26)) return false;
    t1 = littleEndian(c);
    t2 = int16_t(littleEndian(c + 2));
    t3 = int16_t(littleEndian(c + 4));
    p1 = littleEndian(c + 6);
    p2 = int16_t(littleEndian(c + 8));
    p3 = int16_t(littleEndian(c + 10));
    p4 = int16_t(littleEndian(c + 12));
    p5 = int16_t(littleEndian(c + 14));
    p6 = int16_t(littleEndian(c + 16));
    p7 = int16_t(littleEndian(c + 18));
    p8 = int16_t(littleEndian(c + 20));
    p9 = int16_t(littleEndian(c + 22));
    if (!t1 || t1 == UINT16_MAX || !p1 || p1 == UINT16_MAX) return false;
    if (bmp_) return true;
    uint8_t h[7];
    if (!read(0xE1, h, sizeof(h))) return false;
    h1 = c[25];
    h2 = int16_t(littleEndian(h));
    h3 = h[2];
    h4 = signed12((uint16_t(h[3]) << 4) | (h[4] & 0xF));
    h5 = signed12((uint16_t(h[5]) << 4) | (h[4] >> 4));
    h6 = int8_t(h[6]);
    return true;
  }

  // Bosch datasheet floating-point compensation, using the same t_fine for both channels.
  float pressure(uint32_t adc, double fine) const {
    const double d = fine / 2 - 64000;
    const double offset = d * d * p6 / 131072 + d * p5 / 2 + p4 * 65536.0;
    const double scale = p1 * (1 + (d * d * p3 / 524288 + d * p2) / 17179869184.0);
    if (scale <= 0) return NAN;
    const double pa = (1048576 - adc - offset / 4096) * 6250 / scale;
    const double correction = pa * pa * p9 / 2147483648.0 + pa * p8 / 32768 + p7;
    return (pa + correction / 16) / 100;
  }

  float relativeHumidity(uint16_t adc, double fine) const {
    const double d = fine - 76800;
    const double gain = h2 / 65536.0 * (1 + d * h6 / 67108864 * (1 + d * h3 / 67108864));
    const double rh = (adc - h4 * 64.0 - h5 * d / 16384) * gain;
    const double corrected = rh * (1 - h1 * rh / 524288);
    return corrected < 0 ? 0 : corrected > 100 ? 100 : corrected;
  }
};
}  // namespace founderDevices
