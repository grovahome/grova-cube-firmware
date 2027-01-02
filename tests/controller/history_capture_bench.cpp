#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include "controller/history_buckets.h"
using namespace founderHistory;
static Recorder live;
static DailyRecorder daily;
static WeeklyRecorder weekly;
static MonthlyRecorder monthly;
// Measure aggregate capture independently of sensor reads and HTTP serialization.
int main(int argc, char** argv) {
  const bool reverse = argc == 2 && !strcmp(argv[1], "--reverse");
  const bool includeLive = argc == 2 && !strcmp(argv[1], "--with-live");
  const bool firstCapture = argc == 2 && !strcmp(argv[1], "--first-capture");
  if (argc > 1 && !reverse && !includeLive && !firstCapture) return 2;
  const unsigned steps = firstCapture ? 1 : 2000;
  char ids[MaxSeries][sizeof(Series::source)];
  for (unsigned i = 0; i < MaxSeries; ++i) {
    std::snprintf(ids[i], sizeof(ids[i]), "sensor-%02u", i);
  }
  std::array<long long, 7> timings{};
  for (auto &us : timings) {
    live.begin();
    daily.reset();
    weekly.reset();
    monthly.reset();
    live.start(0, 0);
    for (unsigned i = 0; i < MaxSeries; ++i) {
      live.put(ids[i], 0, i);
    }
    if (reverse) {
      daily.capture(live);
      weekly.capture(live);
      monthly.capture(live);
      live.begin();
      live.start(0, 0);
      for (unsigned i = MaxSeries; i-- > 0;) {
        live.put(ids[i], 0, i);
      }
    }
    const auto started = std::chrono::steady_clock::now();
    for (unsigned step = 0; step < steps; ++step) {
      const auto uptime = (step + 1) * IntervalMs;
      if (includeLive) {
        if (!live.start(uptime, 0)) return 1;
        for (unsigned i = 0; i < MaxSeries; ++i) {
          if (!live.put(ids[i], 0, i)) return 1;
        }
      } else {
        live.stamps[live.current].uptime = uptime;
      }
      daily.capture(live);
      weekly.capture(live);
      monthly.capture(live);
    }
    us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
    if (daily.omitted || weekly.omitted || monthly.omitted) return 1;
    for (unsigned i = 0; i < MaxSeries; ++i) {
      if (daily.series[i].bucketAt(daily.tick % DailyCapacity).mean != i ||
          weekly.series[i].bucketAt(weekly.tick % WeeklyCapacity).mean != i ||
          monthly.series[i].bucketAt(monthly.tick % MonthlyCapacity).mean != i) return 1;
    }
  }
  std::sort(timings.begin(), timings.end());
  std::printf("median_us=%lld min_us=%lld max_us=%lld\n", timings[3], timings.front(), timings.back());
}
