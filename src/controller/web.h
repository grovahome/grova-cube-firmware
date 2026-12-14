#pragma once
#include <stdint.h>

namespace founderWeb {
struct DashboardTiming {
  uint32_t active = 0, completed = 0, timeouts = 0, errors = 0, busy = 0;
  uint32_t maxElapsedMs = 0, maxStepUs = 0;
};
DashboardTiming dashboardTiming();
void begin();
void loop();
}  // namespace founderWeb
