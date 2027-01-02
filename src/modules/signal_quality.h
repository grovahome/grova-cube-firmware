#pragma once

#include <math.h>
#include <stdint.h>

namespace grovaSignal {
enum class Quality { Missing, Stale, Invalid, Valid };

// UINT32_MAX is reserved for an unknown sample age.
inline Quality classify(float value, bool sampleValid, uint32_t ageMs, uint32_t maxAgeMs) {
  if (ageMs == UINT32_MAX) return Quality::Missing;
  if (ageMs >= maxAgeMs) return Quality::Stale;
  return sampleValid && isfinite(value) ? Quality::Valid : Quality::Invalid;
}

inline const char* label(Quality quality) {
  switch (quality) {
    case Quality::Missing: return "MISSING";
    case Quality::Stale: return "STALE";
    case Quality::Invalid: return "INVALID";
    case Quality::Valid: return "OK";
  }
  return "INVALID";
}
}  // namespace grovaSignal
