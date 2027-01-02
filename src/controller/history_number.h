#pragma once

#include <math.h>
#include <stdint.h>

namespace founderHistory {
// Return the beginning of the digits written immediately before end.
// The ESP32 String::concat implementation also copies the trailing NUL.
inline char* unsignedDigits(char* end, uint32_t value) {
  *end = '\0';
  do {
    *--end = char('0' + value % 10);
    value /= 10;
  } while (value);
  return end;
}

// Percentages, binary outputs and whole sensor counts have no fractional
// part to round. Leave negative zero and all other values to the formatter.
inline const char* wholeSample(char (&buffer)[15], float value) {
  if (signbit(value) || !(value <= 16777216.0f)) return nullptr;
  const auto integer = static_cast<uint32_t>(value);
  if (float(integer) != value) return nullptr;
  char* point = buffer + 10;
  point[1] = point[2] = point[3] = '0';
  point[4] = '\0';
  char* start = unsignedDigits(point, integer);
  *point = '.';
  return start;
}
}  // namespace founderHistory
