#pragma once
#include "Arduino.h"

struct IPAddress {
  uint32_t value;
  IPAddress(uint32_t raw = 0) : value(raw) {}
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
      : value((uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(c) << 8) | d) {}
  explicit operator uint32_t() const { return value; }
  bool operator==(const IPAddress& other) const { return value == other.value; }
  String toString() const {
    if (value > 3)
      return String((std::to_string(value >> 24) + "." + std::to_string((value >> 16) & 255) + "." +
                     std::to_string((value >> 8) & 255) + "." + std::to_string(value & 255)).c_str());
    return value == 2 ? "192.168.4.1" : value == 3 ? "192.168.1.98" : value ? "192.168.1.97" : "0.0.0.0";
  }
};
