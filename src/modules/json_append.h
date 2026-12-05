#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdio.h>

// Appends pre-encoded JSON fragments and latches the first failed write.
class JsonAppender {
 public:
  explicit JsonAppender(String& output) : output_(output) {}

  bool ok() const { return ok_; }

  template<class Value>
  void operator+=(Value value) {
    if (ok_) ok_ = output_.concat(value);
  }

  template<unsigned Decimals>
  void fixed(float value) {
    static_assert(Decimals <= 3, "Fixed decimal count exceeds the format buffer");
    if (!ok_) return;
    if (!isfinite(value)) {
      ok_ = false;
      return;
    }
    // A float fits in 39 integer digits plus sign, point, fraction and terminator.
    char digits[48];
#ifdef ARDUINO_ARCH_ESP32
    dtostrf(value, Decimals + 2, Decimals, digits);
#else
    const int length = snprintf(digits, sizeof(digits), "%.*f", int(Decimals), double(value));
    if (length <= 0 || size_t(length) >= sizeof(digits)) {
      ok_ = false;
      return;
    }
#endif
    *this += digits;
  }

 private:
  String& output_;
  bool ok_ = true;
};
