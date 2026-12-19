#pragma once
#include <Arduino.h>
inline int64_t simulatedTimerOffsetUs = 0;
inline int64_t esp_timer_get_time() {
  return simulatedTimerOffsetUs + int64_t(millis()) * 1000;
}
