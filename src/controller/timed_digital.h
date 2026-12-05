#pragma once
#include <stdint.h>
namespace founderDigital {
constexpr unsigned MaxRuntimeMs = 10000;
struct CutoffTiming {
  uint32_t deadlineCount = 0;
  uint32_t lastLagUs = 0;
  uint32_t maxLagUs = 0;
};
bool begin();
bool ready();
void set(unsigned channel, bool on);
bool pulse(unsigned channel, unsigned durationMs);
bool on(unsigned channel);
unsigned remainingMs(unsigned channel);
CutoffTiming cutoffTiming();
}  // namespace founderDigital
