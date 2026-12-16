#pragma once

#include <stdint.h>
#include <string.h>

namespace founderOta {
// Keep this grammar and ordering in sync with tools/select_ota_release.py.
struct Release {
  bool beta;
  uint64_t number;
};

inline bool digits(const char*& p, unsigned width, uint64_t& value) {
  const char* begin = p;
  value = 0;
  while (*p >= '0' && *p <= '9') {
    if (unsigned(p - begin) >= width) return false;
    value = value * 10 + (*p++ - '0');
  }
  return p != begin;
}

inline bool release(const char* text, Release& result) {
  if (!text) return false;
  const char* p = text;
  uint64_t a, b, c;
  if (*p == 'v') {
    ++p;
    if (!digits(p, 5, a) || *p++ != '.' || !digits(p, 5, b) || *p++ != '.' ||
        !digits(p, 5, c) || *p) return false;
    result = {false, (a * 100000 + b) * 100000 + c};
    return true;
  }
  constexpr char prefix[] = "founder-dev.";
  if (strncmp(text, prefix, sizeof(prefix) - 1)) return false;
  p += sizeof(prefix) - 1;
  const char* date = p;
  if (!digits(p, 8, a) || p - date != 8 || *p++ != '.' || !digits(p, 10, b) || *p) return false;
  const unsigned year = a / 10000, month = a / 100 % 100, day = a % 100;
  constexpr unsigned days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  if (!year || !month || month > 12 || !day || day > days[month] + (leap && month == 2)) return false;
  result = {true, a * 10000000000ULL + b};
  return true;
}

// One physical USB choice applies only to the next transfer that starts
// in this window. Nothing is persisted or inherited by a later attempt.
class ChannelSelection {
 public:
  void clear() { selected[0] = 0; active = false; }

  bool select(const char* current, const char* target, uint32_t now) {
    clear();
    Release from, to;
    if (!release(current, from) || !release(target, to) || from.beta == to.beta ||
        strlen(target) >= sizeof(selected)) return false;
    strcpy(selected, target);
    selectedAt = now;
    return true;
  }

  bool pending() const { return *selected && !active; }

  void expire(uint32_t now, bool ready) {
    if (pending() && (!ready || uint32_t(now - selectedAt) >= 120000)) clear();
  }

  void start() {
    if (active) clear();
    active = pending();
  }

  bool accepts(const char* current, const char* candidate) const {
    Release from, to;
    if (!release(current, from) || !release(candidate, to)) return false;
    if (active) return from.beta != to.beta && !strcmp(selected, candidate);
    return from.beta == to.beta && (to.number > from.number || !strcmp(current, candidate));
  }

 private:
  char selected[32]{};
  uint32_t selectedAt = 0;
  bool active = false;
};
}  // namespace founderOta
