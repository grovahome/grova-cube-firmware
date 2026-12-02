#pragma once
#include "Arduino.h"

struct IPAddress {
  uint32_t value;
  explicit operator uint32_t() const { return value; }
  bool operator==(const IPAddress& other) const { return value == other.value; }
  String toString() const { return value ? "192.168.1.97" : "0.0.0.0"; }
};
