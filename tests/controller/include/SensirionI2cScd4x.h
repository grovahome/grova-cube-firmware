#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <cassert>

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
