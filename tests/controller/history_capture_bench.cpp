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
  if (argc > 2 || (argc == 2 && strcmp(argv[1], "--reverse") != 0)) return 2;
  std::array<long long, 7> timings{};
  for (auto &us : timings) {
    live.begin();
    daily.reset();
    weekly.reset();
    monthly.reset();
    char id[40];
    live.start(0, 0);
    for (unsigned i = 0; i < MaxSeries; ++i) {
      std::snprintf(id, sizeof(id), "sensor-%02u", i);
      live.put(id, 0, i);
    }
    if (argc > 1) {
      daily.capture(live);
      weekly.capture(live);
      monthly.capture(live);
      live.begin();
      live.start(0, 0);
      for (unsigned i = MaxSeries; i-- > 0;) {
        std::snprintf(id, sizeof(id), "sensor-%02u", i);
        live.put(id, 0, i);
      }
    }
    const auto started = std::chrono::steady_clock::now();
    for (unsigned step = 0; step < 2000; ++step) {
      live.stamps[live.current].uptime = (step + 1) * IntervalMs;
      daily.capture(live);
      weekly.capture(live);
      monthly.capture(live);
    }
    us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
    if (daily.omitted || weekly.omitted || monthly.omitted) return 1;
    for (unsigned i = 0; i < MaxSeries; ++i) {
      if (daily.series[i].buckets[daily.tick % DailyCapacity].mean != i ||
          weekly.series[i].buckets[weekly.tick % WeeklyCapacity].mean != i ||
          monthly.series[i].buckets[monthly.tick % MonthlyCapacity].mean != i) return 1;
    }
  }
  std::sort(timings.begin(), timings.end());
  std::printf("median_us=%lld min_us=%lld max_us=%lld\n", timings[3], timings.front(), timings.back());
}
