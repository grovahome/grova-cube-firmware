#pragma once
#include <stdint.h>
#include "modules/command_usage.h"
namespace founderDigital {
constexpr unsigned MaxRuntimeMs = 10000;
struct CutoffTiming {
  uint32_t deadlineCount = 0;
  uint32_t lastLagUs = 0;
  uint32_t maxLagUs = 0;
};
struct CutoffSnapshot : CutoffTiming {
  CutoffTiming outputs[3];
};
bool begin();
bool ready();
void set(unsigned channel, bool on);
bool pulse(unsigned channel, unsigned durationMs);
struct OutputSnapshot {
  bool on;
  CommandUsage usage;
};
OutputSnapshot snapshot(unsigned channel);
bool on(unsigned channel);
unsigned remainingMs(unsigned channel);
CutoffSnapshot cutoffTiming();
}  // namespace founderDigital
