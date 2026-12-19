#pragma once

#include <ArduinoJson.h>
#include "modules/command_usage.h"
class Preferences;

namespace founderUsage {
void begin(Preferences& storage, bool available);
void append(JsonObject report);
void appendRecord(JsonObject target);
enum class Result { Saved, Invalid, Storage };
Result change(Preferences& storage, JsonObjectConst request);

// Only explicit windows of commanded use count. A backwards or saturated
// counter cannot establish a delta. Keep the JSON integers exact in JS.
inline bool addWindow(CommandUsage stored, CommandUsage first, CommandUsage last, CommandUsage& out) {
  constexpr uint64_t MaxMs = (uint64_t(1) << 53) - 1;
  if (last.onMs < first.onMs || last.starts < first.starts || last.starts == UINT32_MAX ||
      stored.onMs > MaxMs || last.onMs - first.onMs > MaxMs - stored.onMs ||
      last.starts - first.starts >= UINT32_MAX - stored.starts) return false;
  out = {stored.onMs + (last.onMs - first.onMs), stored.starts + (last.starts - first.starts)};
  return true;
}

inline bool reached(uint64_t onMs, uint32_t rate, uint32_t threshold, bool flow) {
  // Compare integer milliseconds. Multiplying an unbounded duration by a
  // rate could overflow. The scaled 32-bit threshold always fits.
  const uint64_t numerator = uint64_t(threshold) * (flow ? 1000 : 3600000);
  return rate && threshold && onMs >= (numerator + rate - 1) / rate;
}
}  // namespace founderUsage
