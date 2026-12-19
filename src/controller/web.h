#pragma once
#include <stdint.h>

namespace founderWeb {
struct DashboardTiming {
  uint32_t active = 0, completed = 0, timeouts = 0, errors = 0, busy = 0;
  uint32_t maxElapsedMs = 0, maxStepUs = 0;
};
DashboardTiming dashboardTiming();
struct InputTiming {
  uint32_t slots = 0, externalSlots = 0, active = 0, maxActive = 0;
  uint32_t complete = 0, rejected = 0, idle = 0, timeouts = 0, disconnected = 0, errors = 0;
  uint32_t maxElapsedMs = 0, maxStepUs = 0;
};
InputTiming inputTiming();
void begin();
void loop();
}  // namespace founderWeb
