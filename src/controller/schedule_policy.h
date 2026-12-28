#pragma once
#include <stdint.h>
namespace founderSchedule {
constexpr unsigned MaxSlots = 8;
struct Slot {
  uint16_t start = 0, end = 0, runtimeMs = 0;
  uint8_t percent = 100;
};
struct Interval {
  bool enabled = false;
  uint16_t anchor = 0, everyMinutes = 180, durationMinutes = 10, runtimeMs = 1000;
  uint8_t percent = 100;
};
inline bool same(const Interval& a, const Interval& b) {
  return a.enabled == b.enabled && a.anchor == b.anchor && a.everyMinutes == b.everyMinutes &&
         a.durationMinutes == b.durationMinutes && a.runtimeMs == b.runtimeMs &&
         a.percent == b.percent;
}
struct Plan {
  Interval interval;
  bool enabled = false;
  uint8_t count = 0, catchUpMinutes = 0;
  uint32_t sinceToken = UINT32_MAX;
  Slot slots[MaxSlots];
};
inline bool contains(const Slot& s, unsigned minute) {
  return s.start < s.end ? minute >= s.start && minute < s.end
                         : minute >= s.start || minute < s.end;
}
inline bool valid(const Plan& p, bool pulse, unsigned maxRuntime) {
  if (p.interval.enabled) {
    const auto& i = p.interval;
    return !p.count && i.anchor < 1440 && i.everyMinutes >= 1 && i.everyMinutes <= 1440 &&
           p.catchUpMinutes <= 60 &&
           (pulse ? i.runtimeMs >= 1 && i.runtimeMs <= maxRuntime
                  : !p.catchUpMinutes && i.durationMinutes >= 1 &&
                        i.durationMinutes <= i.everyMinutes && i.percent >= 1 && i.percent <= 100);
  }
  if (p.count > MaxSlots || (p.enabled && !p.count) || p.catchUpMinutes > 60 ||
      (!pulse && p.catchUpMinutes)) {
    return false;
  }
  for (unsigned i = 0; i < p.count; ++i) {
    const auto& s = p.slots[i];
    if (s.start >= 1440) {
      return false;
    }
    if (pulse) {
      if (!s.runtimeMs || s.runtimeMs > maxRuntime || s.end) {
        return false;
      }
    } else if (s.end > 1440 || s.start == s.end || !s.percent || s.percent > 100 || s.runtimeMs) {
      return false;
    }
    for (unsigned j = 0; j < i; ++j) {
      if (pulse && s.start == p.slots[j].start) {
        return false;
      }
      if (!pulse) {
        for (unsigned m = 0; m < 1440; ++m) {
          if (contains(s, m) && contains(p.slots[j], m)) {
            return false;
          }
        }
      }
    }
  }
  return true;
}
// Intervals reset daily. Before the anchor use yesterday's last daily
// slot even when the interval does not divide 24 hours evenly.
inline unsigned lastIntervalSlot(const Interval& interval, unsigned minute) {
  const unsigned limit = minute < interval.anchor ? 1439 : minute;
  return (limit - interval.anchor) / interval.everyMinutes;
}

inline unsigned percent(const Plan& p, unsigned minute) {
  if (!p.enabled || minute >= 1440) {
    return 0;
  }
  if (p.interval.enabled) {
    const auto& i = p.interval;
    if (!i.everyMinutes || i.anchor >= 1440) return 0;
    const unsigned last = i.anchor + lastIntervalSlot(i, minute) * i.everyMinutes;
    const unsigned age = (minute + 1440 - last) % 1440;
    return age < i.durationMinutes ? i.percent : 0;
  }
  for (unsigned i = 0; i < p.count; ++i) {
    if (contains(p.slots[i], minute)) {
      return p.slots[i].percent;
    }
  }
  return 0;
}
struct Change {
  unsigned minute = 0, delta = 1441, percent = 0;
};
inline Change nextChange(const Plan& plan, unsigned current, bool pulse, unsigned minimumDelta = 0) {
  Change result;
  if (!plan.enabled || current >= 1440) {
    return result;
  }
  auto candidate = [&](unsigned minute) {
    minute %= 1440;
    unsigned delta = (minute + 1440 - current) % 1440;
    if (delta == 0) delta = 1440;
    if (delta <= minimumDelta || delta >= result.delta) {
      return;
    }
    const unsigned value = pulse ? 100 : percent(plan, minute);
    if (pulse || value != percent(plan, (minute + 1439) % 1440)) {
      result.minute = minute;
      result.delta = delta;
      result.percent = value;
    }
  };
  const auto& interval = plan.interval;
  if (interval.enabled) {
    if (interval.everyMinutes == 0) return result;
    for (unsigned at = interval.anchor; at < 1440; at += interval.everyMinutes) {
      candidate(at);
      if (!pulse) candidate(at + interval.durationMinutes);
    }
  } else {
    for (unsigned i = 0; i < plan.count; ++i) {
      candidate(plan.slots[i].start);
      if (!pulse) candidate(plan.slots[i].end);
    }
  }
  return result;
}
inline uint32_t token(unsigned dateKey, unsigned minute) {
  return dateKey * 1440U + minute;
}
inline unsigned previousDate(unsigned date) {
  if (date % 1000) {
    return date - 1;
  }
  const unsigned year = date / 1000 - 1;
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return year * 1000 + (leap ? 365 : 364);
}
// Elapsed wall-clock minutes within the next 24-hour schedule preview that
// are already covered by a durable pulse token. Date keys skip unused days
// at year boundaries, so compare calendar days before subtracting minutes.
inline unsigned consumedWaitMinutes(uint32_t consumed, unsigned date, unsigned minute) {
  const unsigned consumedDate = consumed / 1440;
  const unsigned consumedMinute = consumed % 1440;
  if (consumedDate < date) return 0;
  if (consumedDate == date) return consumedMinute > minute ? consumedMinute - minute : 0;
  if (previousDate(consumedDate) == date) return 1440 - minute + consumedMinute;
  return 2880;
}

struct Occurrence {
  uint32_t token = 0;
  unsigned slot = 0, ageMinutes = 0;
};
inline Occurrence latest(const Plan& plan, unsigned date, unsigned minute) {
  Occurrence result;
  if (minute >= 1440) return {};
  const auto& interval = plan.interval;
  if (interval.enabled) {
    if (!interval.everyMinutes || interval.anchor >= 1440) return {};
    const unsigned slot = lastIntervalSlot(interval, minute);
    const unsigned at = interval.anchor + slot * interval.everyMinutes;
    const bool yesterday = minute < interval.anchor;
    result.token = token(yesterday ? previousDate(date) : date, at);
    result.slot = slot;
    result.ageMinutes = (minute + 1440 - at) % 1440;
    return result;
  }
  for (unsigned n = 0; n < plan.count; ++n) {
    const unsigned at = plan.slots[n].start;
    const bool yesterday = at > minute;
    const unsigned stamp = token(yesterday ? previousDate(date) : date, at);
    if (stamp > result.token) {
      result.token = stamp;
      result.slot = n;
      result.ageMinutes = yesterday ? minute + 1440 - at : minute - at;
    }
  }
  return result;
}

struct PreviewClock {
  unsigned minute, date, transitionDelta;
  int shift;
  unsigned transitionDate;
};
inline Change nextCalendarChange(const Plan& plan, PreviewClock clock, bool pulse,
                                 unsigned lockWait, uint32_t consumed, uint32_t released) {
  auto waitAt = [&](unsigned date, unsigned minute, unsigned wait) {
    if (!pulse) return wait;
    const unsigned ledger = consumedWaitMinutes(consumed, date, minute);
    const unsigned release = released == UINT32_MAX ? 0 : consumedWaitMinutes(released, date, minute);
    if (ledger > wait) wait = ledger;
    if (release && release - 1 > wait) wait = release - 1;
    return wait;
  };
  auto change = nextChange(plan, clock.minute, pulse, waitAt(clock.date, clock.minute, lockWait));
  if (!plan.enabled || clock.transitionDelta > 1440 || change.delta < clock.transitionDelta) return change;
  const unsigned jump = clock.transitionDelta;
  const unsigned before = (clock.minute + jump - 1) % 1440;
  const unsigned after = (int(clock.minute + jump) + clock.shift + 1440) % 1440;
  if (jump > lockWait) {
    bool due = false;
    if (pulse) {
      const auto last = latest(plan, clock.transitionDate, after);
      due = last.token > consumed && (released == UINT32_MAX || last.token >= released) &&
            (last.ageMinutes == 0 || (clock.shift > 0 && last.ageMinutes <= unsigned(clock.shift) &&
                                      last.ageMinutes <= plan.catchUpMinutes));
    } else {
      due = percent(plan, before) != percent(plan, after);
    }
    if (due) {
      change.minute = after;
      change.delta = jump;
      change.percent = pulse ? 100 : percent(plan, after);
      return change;
    }
  }
  const unsigned remaining = lockWait > jump ? lockWait - jump : 0;
  change = nextChange(plan, after, pulse, waitAt(clock.transitionDate, after, remaining));
  if (change.delta > 1440 - jump) return {};
  change.delta += jump;
  return change;
}

}  // namespace founderSchedule
