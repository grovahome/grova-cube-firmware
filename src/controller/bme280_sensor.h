#pragma once

#include <Adafruit_BME280.h>
#include <new>

namespace founderDevices {
// Retain the vendor compensation and sampling configuration while scheduling
// reset, calibration transfer and warm-up across separate sensor passes.
class Bme280Sensor final : public Adafruit_BME280 {
 public:
  static constexpr uint8_t ChipId = 0x60;
  enum class Progress { Waiting, Ready, Failed };

  bool reset(uint8_t address) {
    i2c_dev = new (std::nothrow) Adafruit_I2CDevice(address, &Wire);
    const uint8_t command[] = {0xE0, 0xB6};
    if (!i2c_dev || !i2c_dev->begin(false) || !i2c_dev->write(command, sizeof(command))) return false;
    _sensorID = ChipId;
    started_ = millis();
    phase_ = Phase::Calibration;
    return true;
  }

  bool pollDue(uint32_t now) const {
    switch (phase_) {
      case Phase::Calibration: return now - started_ >= 10;
      case Phase::Warmup: return now - started_ >= 120;
      case Phase::Complete: return false;
    }
    return false;
  }

  Progress poll() {
    if (phase_ == Phase::Warmup) {
      phase_ = Phase::Complete;
      return Progress::Ready;
    }
    uint8_t status = 0;
    if (!readRegisters(0xF3, &status, 1)) return Progress::Failed;
    if (status & 1) return uint32_t(millis()) - started_ < 250 ? Progress::Waiting : Progress::Failed;
    if (!readCalibration()) return Progress::Failed;
    setSampling();
    uint8_t settings[3];
    if (!readRegisters(0xF2, settings, sizeof(settings)) || (settings[0] & 7) != SAMPLING_X16 ||
        settings[2] != ((SAMPLING_X16 << 5) | (SAMPLING_X16 << 2) | MODE_NORMAL)) {
      return Progress::Failed;
    }
    started_ = millis();
    phase_ = Phase::Warmup;
    return Progress::Waiting;
  }

 private:
  enum class Phase : uint8_t { Calibration, Warmup, Complete };
  uint32_t started_ = 0;
  Phase phase_ = Phase::Complete;

  bool readRegisters(uint8_t first, uint8_t* bytes, size_t length) {
    return i2c_dev->write_then_read(&first, 1, bytes, length);
  }

  static uint16_t littleEndian(const uint8_t* bytes) {
    return uint16_t(bytes[0]) | (uint16_t(bytes[1]) << 8);
  }

  static int16_t signed12(uint16_t value) {
    return value < 0x800 ? value : int(value) - 0x1000;
  }

  bool readCalibration() {
    uint8_t pressureTemperature[26], humidity[7];
    if (!readRegisters(0x88, pressureTemperature, sizeof(pressureTemperature)) ||
        !readRegisters(0xE1, humidity, sizeof(humidity))) return false;
    const auto* coefficients = pressureTemperature;
    auto& c = _bme280_calib;
    c.dig_T1 = littleEndian(coefficients);
    c.dig_T2 = int16_t(littleEndian(coefficients + 2));
    c.dig_T3 = int16_t(littleEndian(coefficients + 4));
    c.dig_P1 = littleEndian(coefficients + 6);
    c.dig_P2 = int16_t(littleEndian(coefficients + 8));
    c.dig_P3 = int16_t(littleEndian(coefficients + 10));
    c.dig_P4 = int16_t(littleEndian(coefficients + 12));
    c.dig_P5 = int16_t(littleEndian(coefficients + 14));
    c.dig_P6 = int16_t(littleEndian(coefficients + 16));
    c.dig_P7 = int16_t(littleEndian(coefficients + 18));
    c.dig_P8 = int16_t(littleEndian(coefficients + 20));
    c.dig_P9 = int16_t(littleEndian(coefficients + 22));
    c.dig_H1 = coefficients[25];
    c.dig_H2 = int16_t(littleEndian(humidity));
    c.dig_H3 = humidity[2];
    c.dig_H4 = signed12((uint16_t(humidity[3]) << 4) | (humidity[4] & 0xF));
    c.dig_H5 = signed12((uint16_t(humidity[5]) << 4) | (humidity[4] >> 4));
    c.dig_H6 = int8_t(humidity[6]);
    return c.dig_T1 > 0 && c.dig_T1 < UINT16_MAX && c.dig_P1 > 0 && c.dig_P1 < UINT16_MAX;
  }
};
}  // namespace founderDevices
