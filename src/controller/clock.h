#pragma once

#include <stdint.h>
#include <time.h>

namespace founderClock {
struct CalendarTime {
  uint32_t epoch = 0;
  unsigned minute = 1440;
  int dayKey = -1;
  int weekday = -1;
  unsigned date = 0;
};

inline CalendarTime calendarAt(uint32_t epoch) {
  if (!epoch) return {};
  const time_t stamp = epoch;
  tm local{};
#ifdef _WIN32
  if (localtime_s(&local, &stamp)) return {};
#else
  if (!localtime_r(&stamp, &local)) return {};
#endif
  const unsigned year = local.tm_year + 1900;
  CalendarTime result;
  result.epoch = epoch;
  result.minute = local.tm_hour * 60 + local.tm_min;
  result.dayKey = year * 1000 + local.tm_yday;
  result.weekday = (local.tm_wday + 6) % 7;
  result.date = year * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday;
  return result;
}

// Persisted zone IDs are array positions. Append new entries to preserve saved settings.
struct Timezone {
  const char* name;
  const char* posix;
};
constexpr Timezone Timezones[] = {
  {"Europe/Berlin", "CET-1CEST,M3.5.0/2,M10.5.0/3"},
  {"UTC", "UTC0"},
  {"Europe/London", "GMT0BST,M3.5.0/1,M10.5.0/2"},
  {"America/New_York", "EST5EDT,M3.2.0/2,M11.1.0/2"},
  {"Asia/Tokyo", "JST-9"},
};
constexpr unsigned TimezoneCount = sizeof(Timezones) / sizeof(Timezones[0]);
unsigned timezoneIndex();
const char* timezoneName();
bool setTimezone(unsigned index);
CalendarTime calendar();
uint32_t epoch();
bool manualTimeAvailable();
bool manualRtcWriteAvailable();
bool setManualEpoch(uint32_t epoch, bool writeRtc = false);
}  // namespace founderClock
