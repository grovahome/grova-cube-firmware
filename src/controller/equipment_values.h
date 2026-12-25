#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "controller/schedule_policy.h"

namespace founderEquipment {
// Common constraints for incoming assignments and persisted run records.

inline bool validPlanToken(uint32_t token) {
  // A missing or impossible date can sort before an already consumed occurrence.
  // The local calendar is derived from a 32-bit Unix timestamp.
  const unsigned date = token / 1440;
  const unsigned year = date / 1000;
  return year >= 1970 && year <= 2106 && date <= founderSchedule::previousDate((year + 1) * 1000);
}

inline bool cleanText(const char* s, size_t limit) {
  if (!s || !*s || strlen(s) > limit) {
    return false;
  }
  bool nonblank = false;
  for (const char* p = s; *p; ++p) {
    if (*p != ' ') {
      nonblank = true;
    }
    if (uint8_t(*p) < 32) {
      return false;
    }
  }
  return nonblank;
}
}  // namespace founderEquipment
