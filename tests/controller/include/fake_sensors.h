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
struct Adafruit_BME280 {
  bool begin(int, FakeWire*) {
    return false;
  }
  float readTemperature() {
    return NAN;
  }
  float readHumidity() {
    return NAN;
  }
  float readPressure() {
    return NAN;
  }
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
    assert(Wire.shtReads > Wire.shtReadsAtScdStop);
    serial = 123;
    return 0;
  }
  int startPeriodicMeasurement() {
    assert(Wire.mask == 4);
    ++Wire.scdStarts;
    return 0;
  }
  int getDataReadyStatus(bool& ready) {
    ready = true;
    return 0;
  }
  int readMeasurement(uint16_t& co2, float& temperature, float& humidity) {
    co2 = 525;
    temperature = 24;
    humidity = 50;
    return 0;
  }
};
