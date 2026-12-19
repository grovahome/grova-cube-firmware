#pragma once

#include <stdint.h>

struct CommandUsage {
  uint64_t onMs;
  uint32_t starts;
};

// Call only at actual zero/positive output transitions on the monotonic boot clock.
struct CommandUsageCounter {
  uint64_t completedUs = 0, startedUs = 0;
  uint32_t starts = 0;

  void start(uint64_t now) {
    startedUs = now;
    if (starts != UINT32_MAX) ++starts;
  }

  // Also runs immediately after clearing GPIO in the IRAM cutoff callback.
  __attribute__((always_inline)) inline void stop(uint64_t now) {
    completedUs += now - startedUs;
  }

  uint64_t onUs(bool active, uint64_t now) const {
    return completedUs + (active ? now - startedUs : 0);
  }
};
