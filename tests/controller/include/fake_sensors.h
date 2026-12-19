#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <cassert>
struct sensors_event_t {
  float temperature = NAN, relative_humidity = NAN;
};
struct Adafruit_AHTX0 {
  bool begin(FakeWire*, int, int) {
    return false;
  }
  bool getEvent(sensors_event_t*, sensors_event_t*) {
    return false;
  }
};
struct Adafruit_I2CDevice {
  uint8_t address;
  FakeWire* bus;
  Adafruit_I2CDevice(uint8_t address, FakeWire* bus) : address(address), bus(bus) {}
  bool begin(bool) { return true; }
  bool write(const uint8_t* bytes, size_t length, bool stop = true) {
    bus->beginTransmission(address);
    for (size_t i = 0; i < length; ++i) bus->write(bytes[i]);
    return bus->endTransmission(stop) == 0;
  }
  bool write_then_read(const uint8_t* command, size_t size, uint8_t* response, size_t count) {
    if (!write(command, size, false) || bus->requestFrom(address, count) != int(count)) return false;
    for (size_t i = 0; i < count; ++i) response[i] = bus->read();
    return true;
  }
};
struct Adafruit_BME280 {
  enum { SAMPLING_X16 = 5, MODE_NORMAL = 3 };
  ~Adafruit_BME280() { delete i2c_dev; }
  void setSampling() {
    assert(Wire.mask == 32 && Wire.bme && !Wire.bmeStuck && !Wire.bmeShortCalibration);
    assert(_bme280_calib.dig_T1 == 27504 && _bme280_calib.dig_T3 == -1000 && _bme280_calib.dig_P1 == 36477);
    assert(_bme280_calib.dig_H4 == -244 && _bme280_calib.dig_H5 == 18 && _bme280_calib.dig_H6 == -127);
    Wire.bmeConfiguredAt = millis();
  }
  float readTemperature() {
    assert(Wire.mask == 32 && Wire.bmeConfiguredAt && millis() - Wire.bmeConfiguredAt >= 120);
    ++Wire.bmeSamples;
    return 23.5f;
  }
  float readHumidity() {
    return 48.0f;
  }
  float readPressure() {
    return 101200.0f;
  }
 protected:
  Adafruit_I2CDevice* i2c_dev = nullptr;
  int32_t _sensorID = 0;
  struct {
    uint16_t dig_T1, dig_P1;
    int16_t dig_T2, dig_T3, dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
    uint8_t dig_H1, dig_H3;
    int16_t dig_H2, dig_H4, dig_H5;
    int8_t dig_H6;
  } _bme280_calib{};
};
struct Adafruit_BMP280 {
  Adafruit_BMP280(FakeWire*) {}
  bool begin(int) {
    return false;
  }
  float readTemperature() {
    return NAN;
  }
  float readPressure() {
    return NAN;
  }
};
enum { VEML_LUX_NORMAL_NOWAIT };
struct Adafruit_VEML7700 {
  bool begin(FakeWire* bus) {
    if (!bus->veml || bus->mask != 1) return false;
    bus->vemlStartedAt = millis();
    bus->shtReadsAtVemlStart = bus->shtReads;
    return true;
  }
  float readLux(int method) {
    assert(method == VEML_LUX_NORMAL_NOWAIT && Wire.mask == 1);
    if (!Wire.vemlFirstReadAt) {
      Wire.vemlFirstReadAt = millis();
      Wire.shtReadsAtVemlFirstRead = Wire.shtReads;
    }
    return 12.5f;
  }
};
struct Adafruit_LTR390 {
  bool begin(FakeWire*) {
    return false;
  }
  void enable(bool) {}
  void setMode(int) {}
  bool newDataAvailable() {
    return false;
  }
  uint32_t readUVS() {
    return 0;
  }
};
constexpr int LTR390_MODE_UVS = 1;
struct SensirionI2cScd4x {
  unsigned long allocated = 0;
  void begin(FakeWire& bus, int address) {
    assert(bus.scd && bus.mask == 4 && address == 0x62);
    allocated = millis();
  }
  int getSerialNumber(uint64_t& serial) {
    assert(Wire.mask == 4 && Wire.scdStops > Wire.scdStarts);
    assert(millis() - allocated >= 1000);
    if (Wire.scdStarts == 0) assert(Wire.shtReads > Wire.shtReadsAtScdStop);
    serial = Wire.scdSerial;
    return 0;
  }
  int startPeriodicMeasurement() {
    assert(Wire.mask == 4);
    ++Wire.scdStarts;
    return 0;
  }
  int getDataReadyStatus(bool& ready) {
    assert(Wire.mask == 4);
    ++Wire.scdPolls;
    if (Wire.scdFailPoll) {
      ++Wire.scdPollFailures;
      return 1;
    }
    ready = Wire.scdDataReady;
    return 0;
  }
  int readMeasurement(uint16_t& co2, float& temperature, float& humidity) {
    co2 = 525;
    temperature = 24;
    humidity = 50;
    return 0;
  }
};
