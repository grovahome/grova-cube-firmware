#pragma once
#include <cmath>

#include "../../host/include/Arduino.h"
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
#define INPUT_PULLUP 2
#define CHANGE 3
#define FALLING 2
int digitalRead(int);
void attachInterrupt(int, void (*)(), int);
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void noInterrupts() {}
inline void interrupts() {}
void digitalWrite(int, int);
void pinMode(int, int);
double ledcSetup(int, double, int);
void ledcAttachPin(int, int);
void ledcWrite(int, int);
void neopixelWrite(int, int, int, int);

struct TestESP {
  uint32_t psramBytes = 8388608;
  uint64_t getEfuseMac() {
    return 0x123456;
  }
  uint32_t getFlashChipSize() {
    return 16777216;
  }
  uint32_t getPsramSize() {
    return psramBytes;
  }
  uint32_t getFreePsram() {
    return psramBytes ? 6291456 : 0;
  }
  uint32_t getMinFreePsram() {
    return psramBytes ? 5242880 : 0;
  }
  uint32_t getMaxAllocPsram() {
    return psramBytes ? 4194304 : 0;
  }
  uint32_t getFreeHeap() {
    return 200000;
  }
};
#define GROVA_TEST_CONTROLLER_ESP 1
inline TestESP ESP;

#define HEX 16
using std::isfinite;
using std::isnan;
void delay(unsigned long);
template <class T, class L, class H>
T constrain(T value, L low, H high) {
  return value < low ? low : value > high ? high : value;
}
inline long map(long value, long inMin, long inMax, long outMin, long outMax) {
  return (value - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
}

#define IRAM_ATTR
#define DRAM_ATTR
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
#define portENTER_CRITICAL_ISR(x) ((void)(x))
#define portEXIT_CRITICAL_ISR(x) ((void)(x))
