#include <cassert>
#include <cstdlib>
#include <iostream>

#include "controller/clock.h"
#include "controller/schedule_policy.h"
using namespace founderSchedule;
static void daylightPreview() {
#ifndef _WIN32
  assert(setenv("TZ", founderClock::Timezones[0].posix, 1) == 0);
  tzset();
  const auto berlinSpring = founderClock::nextOffsetTransition(1774745940, founderClock::calendarAt);
  const auto berlinFall = founderClock::nextOffsetTransition(1792888140, founderClock::calendarAt);
  assert(berlinSpring.delta == 1 && berlinSpring.shift == 60 && berlinSpring.dateKey == 2026087);
  assert(berlinFall.delta == 31 && berlinFall.shift == -60 && berlinFall.dateKey == 2026297);
#endif
  const unsigned date = 2026087;
  const uint32_t base = 1800000000;
  auto clock = [&](unsigned current, unsigned jump, int shift) {
    unsigned reads = 0;
    auto local = [&](uint32_t epoch) {
      ++reads;
      const unsigned delta = (epoch - base) / 60;
      const int wall = int(current + delta) + (delta >= jump ? shift : 0);
      founderClock::CalendarTime value;
      value.epoch = epoch;
      value.minute = wall % 1440;
      value.dayKey = date + wall / 1440;
      return value;
    };
    const auto transition = founderClock::nextOffsetTransition(base + 42, local);
    assert(reads <= 15);
    assert(transition.delta == jump && transition.shift == shift);
    return PreviewClock{current, date, transition.delta, transition.shift, transition.dateKey};
  };
  const auto spring = clock(119, 1, 60);
  const auto fall = clock(179, 1, -60);
  const auto stable = clock(119, 1441, 0);
  Plan plan;
  plan.enabled = true;
  plan.count = 1;
  plan.slots[0].start = 150;
  auto next = [&](PreviewClock c, unsigned wait = 0, uint32_t ledger = 0) {
    return nextCalendarChange(plan, c, true, wait, ledger, UINT32_MAX);
  };
  assert(next(stable).delta == 31);
  assert(next(spring).minute == 150 && next(spring).delta == 1411);  // Tomorrow.
  plan.catchUpMinutes = 29;
  assert(next(spring).delta == 1411);
  plan.catchUpMinutes = 30;
  assert(next(spring).minute == 180 && next(spring).delta == 1);
  assert(next(spring, 1).delta == 1411);
  assert(next(spring, 0, token(date, 150)).delta == 1411);
  assert(next(fall).minute == 150 && next(fall).delta == 31);
  assert(next(fall, 0, token(date, 150)).delta == 1441);
  plan.slots[0].end = 210;
  const auto level = nextCalendarChange(plan, spring, false, 0, 0, 0);
  assert(level.minute == 180 && level.delta == 1 && level.percent == 100);
  const auto folded = nextCalendarChange(plan, fall, false, 0, 0, 0);
  assert(folded.minute == 120 && folded.delta == 1 && !folded.percent);
  // A spring-forward window starting late the previous night can reach two dates ahead.
  const auto late = clock(1430, 130, 60);
  plan.slots[0].start = 10;
  auto distant = next(late, 21);
  assert(distant.minute == 10 && distant.delta == 1400);
  assert((int(late.minute + distant.delta) + late.shift) / 1440 == 2);
}

// Enumerate daily pulse times independently of the direct interval calculation.
static void intervalBoundaries() {
  for (unsigned date : {2024000U, 2025000U, 2025180U}) {
    for (unsigned anchor : {0U, 1U, 7U, 500U, 1439U}) {
      for (unsigned period : {1U, 2U, 3U, 7U, 31U, 1440U}) {
        Plan plan;
        plan.enabled = plan.interval.enabled = true;
        plan.interval.anchor = anchor;
        plan.interval.everyMinutes = period;
        plan.interval.durationMinutes = period;
        assert(valid(plan, true, 1000) && valid(plan, false, 0));
        unsigned last = anchor, index = 0;
        while (last + period < 1440) {
          last += period;
          ++index;
        }
        unsigned day = previousDate(date), age = 1440 - last;
        for (unsigned minute = 0; minute < 1440; ++minute, ++age) {
          if (minute == anchor || (day == date && age == period)) {
            index = minute == anchor ? 0 : index + 1;
            day = date;
            last = minute;
            age = 0;
          }
          const auto due = latest(plan, date, minute);
          assert(due.token == token(day, last) && due.ageMinutes == age && due.slot == index);
          assert(percent(plan, minute) == (age < period ? 100U : 0U));
        }
      }
    }
  }
}

int main() {
  daylightPreview();
  intervalBoundaries();
  Plan p;
  p.enabled = true;
  p.count = 2;
  p.slots[0] = {480, 600, 0, 100};
  p.slots[1] = {720, 840, 0, 50};
  assert(valid(p, false, 0));
  assert(percent(p, 479) == 0);
  assert(percent(p, 480) == 100);
  assert(percent(p, 599) == 100 && percent(p, 600) == 0 && percent(p, 720) == 50 &&
         percent(p, 840) == 0);
  assert(nextChange(p, 479, false).minute == 480);
  assert(nextChange(p, 480, false).minute == 600 && nextChange(p, 480, false).percent == 0);
  assert(nextChange(p, 599, false, 15).minute == 720);
  assert(nextChange(p, 1439, false).delta == 481);
  p.slots[1].start = 590;
  assert(!valid(p, false, 0));
  p.count = 1;
  p.slots[0] = {1320, 360, 0, 100};
  assert(valid(p, false, 0));
  assert(percent(p, 0) == 100 && percent(p, 359) == 100 && percent(p, 360) == 0 &&
         percent(p, 1320) == 100);
  p.slots[0] = {0, 1440, 0, 100};
  assert(valid(p, false, 0) && percent(p, 1439) == 100);
  assert(nextChange(p, 120, false).delta == 1441);
  p.slots[0].end = 0;
  assert(!valid(p, false, 0));
  p.slots[0] = {480, 0, 1000, 100};
  assert(valid(p, true, 1000));
  assert(!valid(p, true, 999));
  p.count = 2;
  p.slots[1] = p.slots[0];
  assert(!valid(p, true, 1000));
  p.count = 0;
  assert(!valid(p, true, 1000));
  p.enabled = false;
  assert(valid(p, true, 1000));
  assert(token(2026001, 480) < token(2026001, 481));
  assert(token(2026001, 1439) < token(2026002, 0));
  Plan catchup;
  catchup.enabled = true;
  catchup.count = 2;
  catchup.catchUpMinutes = 30;
  catchup.slots[0] = {480, 0, 500, 100};
  catchup.slots[1] = {490, 0, 500, 100};
  assert(valid(catchup, true, 500));
  assert(latest(catchup, 2026001, 500).slot == 1);
  assert(latest(catchup, 2026001, 500).ageMinutes == 10);
  assert(previousDate(2026000) == 2025364 && previousDate(2025000) == 2024365);
  assert(latest(catchup, 2026000, 0).token == token(2025364, 490));
  catchup.catchUpMinutes = 61;
  assert(!valid(catchup, true, 500));
  Plan interval;
  interval.enabled = true;
  interval.interval.enabled = true;
  interval.interval.everyMinutes = 120;
  interval.interval.durationMinutes = 10;
  interval.interval.percent = 40;
  assert(valid(interval, false, 0));
  assert(percent(interval, 0) == 40 && percent(interval, 9) == 40 && percent(interval, 10) == 0 &&
         percent(interval, 120) == 40);
  assert(latest(interval, 2026001, 130).slot == 1 &&
         latest(interval, 2026001, 130).ageMinutes == 10);
  interval.interval.anchor = 1435;
  assert(percent(interval, 0) == 40 && percent(interval, 5) == 0);
  assert(latest(interval, 2026001, 0).token == token(2026000, 1435));
  interval.interval.runtimeMs = 500;
  assert(valid(interval, true, 500));
  assert(nextChange(interval, 1439, false).minute == 5);
  assert(nextChange(interval, 1400, true).minute == 1435);
  assert(!valid(interval, true, 499));
  interval.interval.everyMinutes = 0;
  assert(!valid(interval, false, 0));
  assert(!latest(interval, 2026001, 130).token && !percent(interval, 130));
  interval.interval.everyMinutes = 120;
  interval.interval.durationMinutes = 121;
  assert(!valid(interval, false, 0));
  interval.interval.durationMinutes = 10;
  interval.count = 1;
  assert(!valid(interval, false, 0));
  std::cout << "Daily plan windows, midnight, overlap, boundaries and pulse limits passed\n";
}
