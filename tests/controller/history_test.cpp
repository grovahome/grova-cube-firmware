#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <iostream>

#include "controller/history_policy.h"
#include "controller/history_number.h"
#include "controller/history_buckets.h"
using namespace founderHistory;

template<unsigned BucketCount, uint32_t BucketIntervalMs>
static void checkBucketClockCorrection(Recorder& live, BucketRecorder<BucketCount, BucketIntervalMs>& tier) {
  constexpr uint32_t StartUptime = UINT32_MAX - IntervalMs / 2;
  constexpr uint32_t StartEpoch = 1800000000;
  constexpr uint32_t ClockStepSeconds = 120;
  live.begin();
  tier.reset();
  assert(live.start(StartUptime, StartEpoch));
  assert(live.put("clock-probe", 0, 2));
  tier.capture(live);
  assert(live.start(StartUptime + IntervalMs, StartEpoch + IntervalMs / 1000 - ClockStepSeconds));
  assert(live.put("clock-probe", 0, 4));
  tier.capture(live);
  assert(live.start(StartUptime + BucketIntervalMs, StartEpoch + BucketIntervalMs / 1000 - ClockStepSeconds));
  assert(live.put("clock-probe", 0, 8));
  tier.capture(live);

  assert(tier.count == 2);
  const auto& first = tier.stamps[tier.position(0)];
  const auto& second = tier.stamps[tier.position(1)];
  assert(first.time.uptime == StartUptime && uint32_t(second.time.uptime - first.time.uptime) == BucketIntervalMs);
  assert(!first.timeConsistent && first.captures == 2);
  assert(second.timeConsistent && second.captures == 1);
  assert(second.time.epoch == StartEpoch + BucketIntervalMs / 1000 - ClockStepSeconds);
  const auto elapsed = tier.summarizeCompleted(tier.series[0], 1);
  assert(elapsed.valid == 2 && elapsed.mean == 3);
  const auto calendar = tier.summarizeCalendar(tier.series[0],
      StartEpoch - ClockStepSeconds, second.time.epoch, live.stamps[live.current]);
  assert(calendar.bucketsRetained == 1 && calendar.buckets == 0 && calendar.valid == 0);
}

static void checkBucketCapacityCounters() {
  Recorder live;
  live.begin();
  BucketRecorder<3, DailyIntervalMs> tier{};
  tier.reset();
  assert(live.start(0, 0));
  for (unsigned n = 0; n < MaxSeries; ++n) assert(live.put("original", n, float(n)));
  tier.capture(live);
  assert(tier.omitted == 0);

  live.begin();
  assert(live.start(IntervalMs, 0) && live.put("replacement", 0, 10));
  tier.capture(live);
  assert(live.omitted == 0 && tier.omitted == 1);
  tier.omitted = UINT32_MAX - 1;
  for (unsigned n = 2; n <= 3; ++n) {
    assert(live.start(n * IntervalMs, 0) && live.put("replacement", 0, 10));
    tier.capture(live);
    assert(tier.omitted == UINT32_MAX);
  }
  tier.reset();
  assert(tier.omitted == 0);
}

static void checkBucketSeriesIdentity() {
  Recorder live;
  live.begin();
  BucketRecorder<3, DailyIntervalMs> tier{};
  const auto frame = [&](unsigned step, bool reversed) {
    assert(live.start(step * IntervalMs, 0));
    if (reversed) {
      assert(live.put("other", 0, 50));
      assert(live.put("probe", 1, 30));
      assert(live.put("probe", 0, 10));
    } else {
      assert(live.put("probe", 0, 2));
      assert(live.put("probe", 1, 4));
      assert(live.put("other", 0, 6));
    }
    tier.capture(live);
  };
  frame(0, false);
  live.begin();  // Reassign live slots while the aggregate tier retains its series.
  frame(1, true);
  frame(2, true);
  assert(tier.series[0].bucketAt(0).mean == float(22.0 / 3));
  assert(tier.series[1].bucketAt(0).mean == float(64.0 / 3));
  assert(tier.series[2].bucketAt(0).mean == float(106.0 / 3));
  for (unsigned i = 0; i < 3; ++i) assert(tier.series[i].bucketAt(0).valid == 3);
  assert(!tier.series[3].used && tier.omitted == 0);
}

static void checkFullHourlyBucketCounts() {
  Recorder live;
  BucketRecorder<4, MonthlyIntervalMs> tier{};
  live.begin();
  constexpr unsigned perHour = MonthlyIntervalMs / IntervalMs;
  static_assert(perHour == 120, "Monthly retention uses thirty-second captures");
  for (unsigned n = 0; n <= 3 * perHour; ++n) {
    const uint32_t now = UINT32_MAX - IntervalMs + n * IntervalMs;
    assert(live.start(now, 0));
    assert(live.put("probe", 0, 99));
    assert(live.put("probe", 0, float(n / perHour)));
    tier.capture(live);
    assert(!live.start(now + IntervalMs - 1, 0));
  }
  for (unsigned hour = 0; hour < 3; ++hour) {
    const auto values = tier.series[0].bucketAt(tier.position(hour));
    assert(values.valid == perHour && values.mean == hour);
  }
  const auto summary = tier.summarizeCompleted(tier.series[0], 3);
  assert(summary.valid == 360 && summary.captures == 360 && summary.mean == 1);
  assert(tier.series[0].bucketAt(tier.position(3)).valid == 1);
}

static void checkNewSeriesClearsRetainedBuckets() {
  Recorder live;
  BucketRecorder<5, IntervalMs> tier{};
  // Old PSRAM values can remain behind a reset or an expired series.
  for (auto& saved : tier.series) {
    for (auto& values : saved.statistics) values = {99, 99, 99};
    for (auto& valid : saved.validCounts) valid = 7;
  }
  tier.reset();
  live.begin();
  for (unsigned n = 0; n <= 6; ++n) {
    assert(live.start(n * IntervalMs, 0));
    if (n == 2 || n == 6) assert(live.put("new", 0, 8));
    tier.capture(live);
    if (n >= 2) {
      for (unsigned j = 0; j < tier.count; ++j) {
        const unsigned time = n + 1 - tier.count + j;
        const auto& bucket = tier.series[0].bucketAt(tier.position(j));
        assert(bucket.valid == unsigned(time == 2 || time == 6));
        if (bucket.valid) assert(bucket.mean == 8);
      }
    }
  }
}

static void checkSummaryReferenceVectors() {
  Recorder live;
  constexpr unsigned Samples = 5;
  constexpr uint32_t Window = Samples * IntervalMs;
  constexpr uint32_t First = UINT32_MAX - IntervalMs;
  // Removing one member of [-2,-1,0,1,2] still meets the 80% coverage rule.
  constexpr double medianWithout[Samples] = {0.5, 0.5, 0, -0.5, -0.5};
  for (float scale : {1.0f, std::ldexp(1.0f, 126)}) {
    for (unsigned missing = 0; missing < Samples; ++missing) {
      live.begin();
      for (unsigned i = 0; i < Samples; ++i) {
        assert(live.start(First + i * IntervalMs, 0));
        assert(live.put("probe", 0, i == missing ? INFINITY : (int(i) - 2) * scale));
      }
      const auto stats = live.summarize(live.series[0], Window);
      const double excluded = int(missing) - 2;
      const double mean = -excluded / 4;
      const double variance = (10 - excluded * excluded) / 4 - mean * mean;
      assert(stats.completeWindow && stats.expected == Samples && stats.valid == 4);
      assert(std::abs(stats.mean / scale - mean) < 1e-12);
      assert(stats.median / scale == medianWithout[missing]);
      assert(std::abs(stats.standardDeviation / scale - std::sqrt(variance)) < 1e-12);
      if (missing == 0 || missing == Samples - 1) {
        assert(std::isnan(stats.change) && std::isnan(stats.trendPerMinute));
      } else {
        assert(stats.change / scale == 4 && stats.changeSpanMs == 4 * IntervalMs);
        assert(std::abs(stats.trendPerMinute / scale - 60000.0 / IntervalMs) < 1e-12);
      }
    }
  }
  // A second consecutive gap replaces the oldest valid point in the window.
  assert(live.start(First + Samples * IntervalMs, 0));
  assert(live.put("probe", 0, NAN));
  const auto sparse = live.summarize(live.series[0], Window);
  assert(sparse.completeWindow && sparse.valid == 3 && std::isnan(sparse.mean));
  assert(std::isnan(sparse.median) && std::isnan(sparse.standardDeviation));
}

static void checkTrailingMedian() {
  Recorder history;
  history.begin();
  uint32_t tick = UINT32_MAX - 40000;
  for (const float value : {1.f, 99.f, 2.f, 4.f, 3.f}) {
    assert(history.start(tick, 0));
    history.put("source", 0, value);
    if (history.count < 5) assert(std::isnan(history.trailingMedian(history.series[0], 5)));
    tick += IntervalMs;
  }
  assert(history.trailingMedian(history.series[0], 3) == 3);
  assert(history.trailingMedian(history.series[0], 5) == 3);
  assert(history.start(tick + MaxCaptureGapMs - IntervalMs, 0));
  history.put("source", 0, 8);
  assert(history.trailingMedian(history.series[0], 3) == 4);
  assert(history.start(history.last + MaxCaptureGapMs + 1, 0));
  history.put("source", 0, 9);
  assert(std::isnan(history.trailingMedian(history.series[0], 3)));
  for (int i = 0; i < 3; ++i) {
    assert(history.start(history.last + IntervalMs, 0));
    if (i != 1) history.put("source", 0, 10);
  }
  assert(std::isnan(history.trailingMedian(history.series[0], 3)));
}

static void checkPublicSummaryWindows() {
  Recorder live;
  for (const unsigned minutes : {1U, 5U, 15U, 30U, 60U}) {
    const unsigned n = minutes * 60000 / IntervalMs;
    const unsigned missingLimit = n / 5;
    for (unsigned missing = 0; missing <= missingLimit + 1; ++missing) {
      live.begin();
      const unsigned gap = n / 2;
      const uint32_t first = UINT32_MAX - gap * IntervalMs;
      // A linear ramp with a capture exactly on the excluded lower bound.
      // Wall time jumps backwards at the same point as the uptime wrap.
      for (unsigned i = 0; i <= n; ++i) {
        const uint32_t epoch = 1800000000U + 30 * i - (i > gap ? 3600 : 0);
        assert(live.start(first + i * IntervalMs, epoch));
        if (i <= gap || i > gap + missing) assert(live.put("ramp", 0, float(i) - 1));
      }
      const auto& series = live.series[0];
      const auto stats = live.summarize(series, n * IntervalMs);
      assert(stats.completeWindow && stats.expected == n && stats.valid == n - missing);
      const auto dwell = live.dwell(series, n * IntervalMs, -0.5, n - 1.5);
      const unsigned intervals = n == Capacity ? n - 1 : n;
      const unsigned lost = missing ? missing + (gap + missing < n ? 1 : 0) : 0;
      assert(dwell.observedMs == (intervals - lost) * IntervalMs);
      if (missing > missingLimit) {
        for (double value : {stats.minimum, stats.maximum, stats.mean, stats.median,
                             stats.standardDeviation, stats.change, stats.ratePerMinute, stats.trendPerMinute}) {
          assert(std::isnan(value));
        }
        continue;
      }
      assert(stats.minimum == 0 && stats.maximum == n - 1);
      assert(stats.change == n - 1 && stats.ratePerMinute == 2);
      if (n == 2) assert(std::isnan(stats.trendPerMinute));
      else assert(std::abs(stats.trendPerMinute - 2) < 1e-10);
      if (!missing) {
        assert(stats.mean == (n - 1) / 2.0 && stats.median == stats.mean);
        assert(std::abs(stats.standardDeviation - std::sqrt((n * n - 1) / 12.0)) < 1e-10);
        const double insideIntervals = intervals - (n == Capacity ? 0.5 : 1.0);
        assert(std::abs(dwell.insideMs - insideIntervals * IntervalMs) < 1e-6);
      }
    }
  }
  std::cout << "Five public summary windows: clock steps, coverage, trend and dwell passed\n";
}

static void checkHistoryNumbers() {
  for (uint32_t n : {0u, 1u, 9u, 10u, 99u, 100u, 999999999u, 1000000000u, UINT32_MAX}) {
    char digits[11];
    auto* end = digits + sizeof(digits) - 1;
    assert(std::string(unsignedDigits(end, n)) == std::to_string(n));
  }
  char whole[15], reference[48];
  auto check = [&](float value) {
    const char* start = wholeSample(whole, value);
    assert(start);
    snprintf(reference, sizeof(reference), "%.3f", double(value));
    assert(std::string(start) == reference);
  };
  for (unsigned n = 0; n <= 65535; ++n) check(float(n));
  for (float value : {999999.0f, 10000000.0f, 16777216.0f}) check(value);
  for (float value : {-0.0f, -1.0f, 23.875f, 0.0001f, 16777218.0f,
                      std::numeric_limits<float>::max(), INFINITY, NAN})
    assert(!wholeSample(whole, value));
}

int main() {
  checkHistoryNumbers();
  checkPublicSummaryWindows();
  checkTrailingMedian();
  checkSummaryReferenceVectors();
  checkNewSeriesClearsRetainedBuckets();
  checkFullHourlyBucketCounts();
  checkBucketCapacityCounters();
  checkBucketSeriesIdentity();
  Recorder h;
  h.begin();
  assert(h.start(100, 0));
  h.put("sensor-a", 0, 24);
  assert(!h.start(30100 - 1, 0));
  assert(h.start(30100, 100));
  h.put("sensor-b", 0, 26);
  assert(h.count == 2 && h.series[0].source[7] == 'a' && std::isnan(h.series[0].values[h.current]));
  for (unsigned n = 2; n < Capacity + 3; ++n) {
    assert(h.start(100 + n * IntervalMs, 100 + n));
    h.put("sensor-b", 0, 20 + n);
  }
  assert(h.count == Capacity && !h.series[0].used);
  assert(h.stamps[h.position(0)].uptime == 100 + 3 * IntervalMs);
  h.begin();
  assert(h.start(0, 0));
  assert(h.put("replaced", 0, 41) && h.put("replaced", 0, 42));
  assert(h.put("missing", 0, 10) && h.put("missing", 0, INFINITY));
  assert(h.series[0].retainedSamples == 1 && h.series[0].values[h.current] == 42);
  assert(h.series[1].used && h.series[1].retainedSamples == 0);
  assert(h.start(IntervalMs, 0));
  assert(!h.series[1].used);
  assert(h.put("replaced", 0, 43) && h.put("replaced", 0, NAN));
  assert(h.series[0].used && h.series[0].retainedSamples == 1);
  for (unsigned n = 2; n < Capacity; ++n) assert(h.start(n * IntervalMs, 0));
  assert(h.series[0].used);
  assert(h.start(Capacity * IntervalMs, 0));
  assert(!h.series[0].used && h.series[0].retainedSamples == 0);
  assert(h.put("reused", 1, 7));
  assert(!strcmp(h.series[0].source, "reused") && h.series[0].retainedSamples == 1);
  for (unsigned n = 1; n <= Capacity; ++n) {
    assert(h.start((Capacity + n) * IntervalMs, 0));
    assert(h.put("reused", 1, float(n)));
  }
  assert(h.series[0].retainedSamples == Capacity);
  h.begin();
  assert(h.start(UINT32_MAX - 10000, 0));
  assert(!h.start(10000, 0));
  assert(h.start(20000, 0));
  h.begin();
  assert(h.start(0, 0));
  for (unsigned n = 0; n < MaxSeries; ++n) {
    assert(h.put("sensor", n, 1));
  }
  assert(!h.put("extra", 0, 1) && h.omitted == 1);
  assert(h.start(IntervalMs, 0));
  for (unsigned n = MaxSeries; n-- > 0;) {
    assert(h.put("sensor", n, float(n)));
  }
  for (unsigned n = 0; n < MaxSeries; ++n) {
    assert(h.series[n].values[h.current] == float(n) && h.series[n].retainedSamples == 2);
  }
  assert(!h.put("other", 0, 10) && h.omitted == 1);
  h.begin();
  assert(h.count == 0 && !h.sampled);
  const uint32_t base = UINT32_MAX - 3 * IntervalMs;
  for (unsigned n = 0; n <= 10; ++n) {
    assert(h.start(base + n * IntervalMs, n == 4 ? 1 : 9000 - n));
    h.put("window", 0, (n == 3 || n == 6) ? NAN : 20.0f + n);
  }
  const uint32_t fiveMinutes = 10 * IntervalMs;
  auto stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.completeWindow && stats.valid == 8 && stats.expected == 10);
  assert(stats.minimum == 21 && stats.maximum == 30 && stats.change == 9);
  assert(stats.changeSpanMs == 270000 && stats.ratePerMinute == 2);
  assert(fabs(stats.trendPerMinute - 2) < 0.00001);
  assert(fabs(stats.mean - 206.0 / 8) < 0.00001);
  assert(stats.median == 26 && fabs(stats.standardDeviation - sqrt(604.0 / 64)) < 0.00001);
  stats = h.summarize(h.series[0], 3 * fiveMinutes);
  assert(!stats.completeWindow && isnan(stats.mean) && isnan(stats.change));
  assert(isnan(stats.median) && isnan(stats.standardDeviation) && isnan(stats.ratePerMinute));
  assert(isnan(stats.trendPerMinute));
  assert(h.start(base + 11 * IntervalMs, 0));
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.valid == 7 && isnan(stats.mean) && isnan(stats.change));
  h.put("window", 0, 31);
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.valid == 8 && stats.minimum == 22 && stats.change == 9);
  h.series[0].values[h.position(1)] = NAN;
  h.series[0].values[h.position(2)] = NAN;
  h.series[0].values[h.position(3)] = 23;
  h.series[0].values[h.position(6)] = 26;
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.valid == 9 && stats.minimum == 23 && isnan(stats.change) && isnan(stats.ratePerMinute));
  assert(isnan(stats.trendPerMinute));
  h.begin();
  for (unsigned n = 0; n < 125; ++n) {
    assert(h.start(n * IntervalMs, 0));
    h.put("longer-window", 0, float(n));
  }
  for (unsigned minutes : {1U, 15U, 30U, 60U}) {
    stats = h.summarize(h.series[0], minutes * 60000U);
    assert(stats.completeWindow && stats.valid == 2 * minutes && stats.expected == stats.valid);
    assert(stats.maximum == 124 && stats.minimum == 125 - 2 * minutes);
    assert(stats.mean == 124.5 - minutes && stats.change == 2 * minutes - 1);
    assert(stats.ratePerMinute == 2);
  }
  h.begin();
  assert(h.start(0, 0)); h.put("jitter", 0, 50);
  assert(h.start(31000, 0)); h.put("jitter", 0, 48);
  stats = h.summarize(h.series[0], 60000);
  assert(stats.expected == 2 && stats.change == -2 && stats.changeSpanMs == 31000);
  assert(fabs(stats.ratePerMinute - (-120000.0 / 31000)) < 0.00001);
  assert(isnan(stats.trendPerMinute));  // Two valid points only give an endpoint rate.
  h.begin();
  for (unsigned n = 1; n <= 10; ++n) {
    const uint32_t time = n * 31000;
    assert(h.start(time, 0));
    h.put("falling", 0, 80.0f - time / 10000.0f);
  }
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.valid == 10 && fabs(stats.trendPerMinute + 6) < 0.00001);
  assert(isnan(h.temperatureEstimate(h.series[0], stats)));
  const auto estimate = [&]() {
    return h.temperatureEstimate(h.series[0], h.summarize(h.series[0], ShortEstimateMs));
  };
  h.begin();
  for (unsigned n = 0; n < 10; ++n) {
    assert(h.start(n * IntervalMs, 0));
    h.put("temperature", 0, 20.0f + n * 0.1f);
  }
  assert(fabs(estimate() - 21.9) < 0.0001);
  h.series[0].values[h.position(5)] = 21.8f;
  assert(isnan(estimate()));
  h.series[0].values[h.position(5)] = NAN;
  assert(isnan(estimate()));
  for (unsigned n = 0; n < 10; ++n) h.series[0].values[h.position(n)] = n < 5 ? 20 : 21;
  assert(isnan(estimate()));
  for (unsigned n = 0; n < 10; ++n) h.series[0].values[h.position(n)] = 22;
  assert(estimate() == 22);
  assert(h.start(11 * IntervalMs, 0)); h.put("temperature", 0, 22);
  assert(isnan(estimate()));
  h.begin();
  assert(h.start(UINT32_MAX - 10000, 123)); h.put("range", 0, 10);
  assert(h.start(19999, 0)); h.put("range", 0, 20);
  assert(h.start(49999, 9000)); h.put("range", 0, 10);
  auto dwell = h.dwell(h.series[0], 60000, 12, 18);
  assert(dwell.observedMs == 60000 && fabs(dwell.insideMs - 36000) < 0.001);
  assert(fabs(dwell.valueMs - 900000) < 0.001);
  dwell = h.dwell(h.series[0], 15000, 12, 18);
  assert(dwell.observedMs == 15000 && fabs(dwell.insideMs - 9000) < 0.001);
  assert(fabs(dwell.valueMs - 187500) < 0.001);
  assert(h.start(79999, 0));
  assert(h.start(109999, 0)); h.put("range", 0, 15);
  assert(h.start(169999, 0)); h.put("range", 0, 15);
  assert(h.start(200999, 0)); h.put("range", 0, 15);
  dwell = h.dwell(h.series[0], 300000, 15, 15);
  assert(dwell.observedMs == 91000 && dwell.insideMs == 31000);
  assert(fabs(dwell.valueMs - 1365000) < 0.001);

  h.begin();
  const uint32_t maxAdjacent = IntervalMs + IntervalMs / 2;
  assert(h.start(0, 0)); h.put("light", 0, 0);
  assert(h.start(maxAdjacent, 0)); h.put("light", 0, 120);
  assert(h.start(maxAdjacent * 2 + 1, 0)); h.put("light", 0, 240);
  const auto exposure = h.dwell(h.series[0], 90000, 0, 240);
  // The older segment loses its first millisecond to the window boundary;
  // the newer segment is one millisecond too long and is entirely unknown.
  const double clippedStartLux = 120.0 / maxAdjacent;
  const double expectedExposure = (clippedStartLux + 120.0) * (maxAdjacent - 1) / 2;
  assert(exposure.observedMs == maxAdjacent - 1);
  assert(fabs(exposure.valueMs - expectedExposure) < 0.001);
  h.begin();
  for (unsigned n = 0; n <= 10; ++n) {
    assert(h.start(n * IntervalMs, 0));
    h.put("spike", 0, n == 0 ? NAN : n == 8 ? 1000010.0f : 1000000.0f);
  }
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.valid == 10 && stats.median == 1000000.0 && fabs(stats.mean - 1000001.0) < 0.00001);
  assert(fabs(stats.standardDeviation - 3.0) < 0.00001);
  assert(stats.ratePerMinute == 0);
  assert(fabs(stats.trendPerMinute - 20.0 / 33.0) < 0.00001);
  auto spikes = h.spikes(h.series[0], fiveMinutes, 5);
  assert(spikes.checked == 6 && spikes.count == 1);
  assert(spikes.latestUptime == 8 * IntervalMs && spikes.latestValue == 1000010 && spikes.latestBaseline == 1000000);
  assert(h.spikes(h.series[0], fiveMinutes, 10).count == 0);
  assert(h.spikes(h.series[0], 60000, 5).checked == 0);
  h.series[0].values[h.position(7)] = NAN;
  assert(h.spikes(h.series[0], fiveMinutes, 5).count == 0);
  h.series[0].values[h.position(7)] = 1000000.0f;
  for (unsigned n = 6; n <= 10; ++n) h.series[0].values[h.position(n)] = 1000002.0f;
  stats = h.summarize(h.series[0], fiveMinutes);
  assert(stats.median == 1000001.0 && fabs(stats.standardDeviation - 1.0) < 0.00001);
  for (unsigned n = 1; n <= 10; ++n) h.series[0].values[h.position(n)] = 20 + n;
  assert(h.spikes(h.series[0], fiveMinutes, 0.1).count == 0);
  for (unsigned n = 1; n <= 10; ++n) h.series[0].values[h.position(n)] = n < 6 ? 20 : 30;
  assert(h.spikes(h.series[0], fiveMinutes, 1).count == 0);
  h.begin();
  const uint32_t nearWrap = UINT32_MAX - 2 * IntervalMs;
  for (unsigned n = 0; n < 5; ++n) {
    assert(h.start(nearWrap + n * IntervalMs, 0));
    h.put("spike-wrap", 0, n == 2 ? 10.0f : 20.0f);
  }
  spikes = h.spikes(h.series[0], fiveMinutes, 5);
  assert(spikes.checked == 1 && spikes.count == 1 && spikes.latestUptime == UINT32_MAX);
  h.stamps[h.position(0)].uptime -= IntervalMs;
  assert(h.spikes(h.series[0], fiveMinutes, 5).checked == 0);

  const auto checkLightTransitions = [&](std::initializer_list<float> levels, unsigned gapAt) {
    h.begin();
    uint32_t now = UINT32_MAX - IntervalMs;
    unsigned index = 0;
    for (const auto level : levels) {
      if (index++ == gapAt) now += IntervalMs;
      assert(h.start(now, 0));
      h.put("light", 0, level);
      now += IntervalMs;
    }
    return h.lightTransitions(h.series[0], fiveMinutes, 100);
  };
  const auto light = checkLightTransitions({80, 90, 110, 120, 80, 90}, 99);
  assert(light.checked == 3 && light.count == 2 && light.latestBefore == 120 && light.latestAfter == 80);
  assert(checkLightTransitions({80, 90, 110, 90}, 99).count == 0);
  assert(checkLightTransitions({98, 99, 101, 102}, 99).count == 0);
  assert(checkLightTransitions({80, 90, 110, 120}, 2).checked == 0);
  assert(checkLightTransitions({80, NAN, 110, 120}, 99).checked == 0);
  h.begin();
  static DailyRecorder daily{};
  const uint32_t dailyOrigin = UINT32_MAX - 60000;
  for (unsigned n = 0; n <= 11; ++n) {
    assert(h.start(dailyOrigin + n * IntervalMs, n ? 100000 + n * 30 : 0));
    h.put("probe", 0, n == 2 ? NAN : float(n));
    daily.capture(h);
  }
  assert(daily.count == 2 && daily.stamps[0].time.uptime == dailyOrigin);
  assert(daily.stamps[0].time.epoch == 100000 && daily.stamps[0].captures == 10);
  const auto& old = daily.series[0].bucketAt(0);
  assert(!daily.stamps[0].timeConsistent);  // First capture had no clock.
  assert(old.valid == 9 && old.minimum == 0 && old.maximum == 9);
  assert(fabs(old.mean - 43.0f / 9) < 0.00001);
  const auto& current = daily.series[0].bucketAt(1);
  assert(daily.stamps[1].timeConsistent);
  assert(current.valid == 2 && current.mean == 10.5f);
  assert(h.start(dailyOrigin + 3 * DailyIntervalMs, 999));
  h.put("other", 0, 100);
  daily.capture(h);
  assert(daily.count == 4 && daily.stamps[2].captures == 0 &&
         !daily.series[0].bucketAt(2).valid);
  assert(daily.series[1].used && daily.series[1].bucketAt(3).mean == 100);
  assert(h.start(dailyOrigin + (DailyCapacity + 4) * DailyIntervalMs, 0));
  h.put("replacement", 1, 77);
  daily.capture(h);
  assert(daily.count == DailyCapacity && daily.position(DailyCapacity - 1) == 4);
  assert(!strcmp(daily.series[0].source, "replacement") && !daily.series[1].used);
  assert(daily.stamps[daily.position(0)].captures == 0 && !daily.series[0].bucketAt(0).valid);
  assert(daily.series[0].bucketAt(4).valid == 1 && daily.series[0].bucketAt(4).mean == 77);
  h.begin();
  daily.reset();
  const uint32_t epoch = 100000;
  const uint32_t minute = 60000;
  for (unsigned n = 0; n < 17; ++n) {
    assert(h.start(dailyOrigin + n * minute, n == 7 ? 0 : epoch + n * 60 +
                   (n == 1 ? 1 : n >= 11 ? 120 : 0)));
    daily.capture(h);
  }
  assert(daily.count == 4);
  assert(daily.stamps[0].timeConsistent);  // One-second rounding tolerance.
  assert(!daily.stamps[1].timeConsistent && daily.stamps[1].time.epoch == epoch + 300);
  assert(!daily.stamps[2].timeConsistent && daily.stamps[2].time.epoch == epoch + 600);
  assert(daily.stamps[3].timeConsistent && daily.stamps[3].time.epoch == epoch + 1020);
  assert(h.start(dailyOrigin + 25 * minute, epoch + 1620));
  daily.capture(h);
  assert(!daily.stamps[4].timeConsistent && daily.stamps[4].captures == 0);
  h.begin();
  static WeeklyRecorder weekly{};
  for (unsigned n = 0; n < 66; ++n) {
    assert(h.start(n * IntervalMs, 0));
    h.put("week-probe", 0, n < 10 ? 20.0f : n < 20 ? NAN : 30.0f);
    weekly.capture(h);
  }
  assert(weekly.count == 2 && weekly.stamps[0].captures == 60);
  const auto& firstWeekBucket = weekly.series[0].bucketAt(0);
  assert(firstWeekBucket.valid == 50 && firstWeekBucket.minimum == 20 && firstWeekBucket.maximum == 30);
  assert(fabs(firstWeekBucket.mean - 28) < 0.0001);
  assert(weekly.series[0].bucketAt(1).valid == 6);
  const auto closedWeek = weekly.summarizeCompleted(weekly.series[0], 12);
  assert(closedWeek.buckets == 1 && closedWeek.captures == 60 && closedWeek.valid == 50);
  assert(closedWeek.minimum == 20 && closedWeek.maximum == 30);
  assert(fabs(closedWeek.mean - 28) < 0.0001);
  assert(h.start(3 * WeeklyIntervalMs, 0));
  h.put("week-probe", 0, 45);
  weekly.capture(h);
  const auto mixedWeek = weekly.summarizeCompleted(weekly.series[0], 3);
  assert(mixedWeek.buckets == 3 && mixedWeek.captures == 66 && mixedWeek.valid == 56);
  assert(mixedWeek.minimum == 20 && mixedWeek.maximum == 30);
  assert(fabs(mixedWeek.mean - 1580.0 / 56) < 0.0001);
  const auto missingWeek = weekly.summarizeCompleted(weekly.series[0], 1);
  assert(missingWeek.buckets == 1 && missingWeek.valid == 0 && isnan(missingWeek.mean));
  assert(h.start((WeeklyCapacity + 3) * WeeklyIntervalMs, 0));
  h.put("after-week", 0, 42);
  weekly.capture(h);
  assert(weekly.count == WeeklyCapacity && !strcmp(weekly.series[0].source, "after-week"));
  assert(weekly.series[0].bucketAt(weekly.position(0)).valid == 0);
  assert(weekly.series[0].bucketAt(weekly.position(WeeklyCapacity - 1)).mean == 42);
  for (const uint32_t civilHours : {23U, 24U, 25U}) {
    h.begin();
    weekly.reset();
    constexpr uint32_t DayStart = 1800000000;
    constexpr uint32_t BucketSeconds = WeeklyIntervalMs / 1000;
    constexpr uint32_t InitialUptime = UINT32_MAX - 60000;
    const uint32_t daySeconds = civilHours * 3600;
    const unsigned bucketCount = daySeconds / BucketSeconds;
    for (unsigned n = 0; n <= bucketCount + 1; ++n) {
      assert(h.start(InitialUptime + n * WeeklyIntervalMs, DayStart - 900 + n * BucketSeconds));
      h.put("calendar", 0, float(n));
      weekly.capture(h);
    }
    weekly.stamps[weekly.position(2)].timeConsistent = false;
    weekly.stamps[weekly.position(3)].time.epoch += 20;
    const auto yesterday = weekly.summarizeCalendar(weekly.series[0], DayStart, DayStart + daySeconds,
                                                   h.stamps[h.current]);
    assert(yesterday.buckets == bucketCount - 3 && yesterday.valid == bucketCount - 3);
    assert(yesterday.minimum == 1 && yesterday.maximum == bucketCount - 1);
  }
  h.begin();
  static MonthlyRecorder monthly{};
  assert(h.start(0, 0)); h.put("probe", 0, 18); monthly.capture(h);
  assert(h.start(IntervalMs, 0)); monthly.capture(h);
  assert(h.start(2 * IntervalMs, 0)); h.put("probe", 0, 24); monthly.capture(h);
  assert(monthly.stamps[0].captures == 3 && monthly.series[0].bucketAt(0).valid == 2);
  assert(monthly.series[0].bucketAt(0).mean == 21);
  assert(h.start(MonthlyCapacity * MonthlyIntervalMs, 0));
  h.put("probe", 0, 30); monthly.capture(h);
  assert(monthly.count == 720 && monthly.stamps[monthly.position(0)].captures == 0);
  assert(monthly.series[0].bucketAt(monthly.position(719)).mean == 30);
  monthly.reset();
  h.begin();
  assert(h.start(0, 0));
  for (unsigned metric = 0; metric < MaxSeries; ++metric) {
    h.put("full", metric, float(metric));
  }
  monthly.capture(h);
  assert(monthly.omitted == 0);
  for (unsigned metric = 0; metric < MaxSeries; ++metric) {
    assert(monthly.series[metric].used && monthly.series[metric].metric == metric);
    assert(monthly.series[metric].bucketAt(0).mean == float(metric));
  }

  h.begin();
  assert(h.start(MonthlyIntervalMs, 0));
  h.put("full", 0, 100);
  h.put("overflow", 0, 99);
  monthly.capture(h);
  assert(monthly.omitted == 1);
  assert(monthly.series[0].bucketAt(0).mean == 0);
  assert(monthly.series[0].bucketAt(1).mean == 100);
  assert(monthly.series[MaxSeries - 1].bucketAt(0).mean == float(MaxSeries - 1));

  assert(h.start(MonthlyCapacity * MonthlyIntervalMs, 0));
  h.put("overflow", 0, 99);
  monthly.capture(h);
  assert(monthly.omitted == 1);
  assert(!strcmp(monthly.series[0].source, "full"));
  assert(monthly.series[0].bucketAt(monthly.position(0)).mean == 100);
  assert(!strcmp(monthly.series[1].source, "overflow"));
  assert(monthly.series[1].bucketAt(monthly.position(MonthlyCapacity - 1)).mean == 99);
  for (const uint32_t civilHours : {167U, 168U, 169U}) {
    h.begin();
    monthly.reset();
    constexpr uint32_t WeekStart = 1800000000;
    constexpr uint32_t HourSeconds = MonthlyIntervalMs / 1000;
    for (unsigned n = 0; n <= civilHours + 1; ++n) {
      assert(h.start(n * MonthlyIntervalMs, WeekStart - 1800 + n * HourSeconds));
      h.put("week-report", 0, float(n));
      monthly.capture(h);
    }
    monthly.stamps[monthly.position(2)].timeConsistent = false;
    const auto week = monthly.summarizeCalendar(monthly.series[0], WeekStart, WeekStart + civilHours * HourSeconds,
                                                h.stamps[h.current]);
    assert(week.buckets == civilHours - 2 && week.valid == civilHours - 2);
    assert(week.bucketsRetained == civilHours - 1);
    assert(week.minimum == 1 && week.maximum == civilHours - 1);
  }
  checkBucketClockCorrection(h, daily);
  checkBucketClockCorrection(h, weekly);
  checkBucketClockCorrection(h, monthly);
  std::cout << "All aggregate tiers preserve uptime buckets across wall-clock correction and wrap\n";
  std::cout << "Monthly history: gaps, rollover, capacity and expired series reuse passed\n";
  std::cout << "Weekly history: raw sample weighting, missing measurements and bounded retention passed\n";
  std::cout << "Daily history: min/max/mean and counts, gaps, uptime wrap and series rollover passed\n";
  std::cout << "History time in range: interpolation, bounds, gaps and uptime wrap passed\n";
  std::cout << "RAM history summary: bounded windows, gaps, invalid trend endpoints and RTC/uptime wrap passed\n";
  std::cout << "RAM history: sample interval, source isolation, gaps, bounded overwrite, prune, "
               "series limit, clock wrap and reboot passed\n";
}
