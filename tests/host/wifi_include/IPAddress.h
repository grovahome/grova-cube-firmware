#pragma once
#include "Arduino.h"

struct IPAddress {
  uint32_t value;
  explicit operator uint32_t() const { return value; }
  bool operator==(const IPAddress& other) const { return value == other.value; }
  String toString() const { return value == 2 ? "192.168.4.1" : value == 3 ? "192.168.1.98" : value ? "192.168.1.97" : "0.0.0.0"; }
};
