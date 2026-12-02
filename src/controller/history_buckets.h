#pragma once

#include "controller/history_policy.h"

namespace founderHistory {

constexpr unsigned DailyCapacity = 288;
constexpr uint32_t DailyIntervalMs = 300000;
constexpr unsigned MonthlyCapacity = 720;
constexpr uint32_t MonthlyIntervalMs = 3600000;
constexpr unsigned WeeklyCapacity = 336;
constexpr uint32_t WeeklyIntervalMs = 1800000;

struct BucketValues {
  float minimum, maximum, mean;
  uint16_t valid;
};

struct BucketSummary {
  float minimum = NAN, maximum = NAN;
  double mean = NAN;
  uint32_t captures = 0, valid = 0;
  unsigned buckets = 0, bucketsRetained = 0;
};

template<unsigned BucketCount>
struct BucketSeries {
  char source[sizeof(Series::source)];
  uint32_t lastTick;
  uint8_t metric;
  bool used;
  BucketValues buckets[BucketCount];
};

struct BucketStamp {
  Stamp time;
  uint16_t captures;
  bool timeConsistent;
};

inline void accumulateBucket(BucketSummary& summary, double& total, const BucketStamp& stamp,
                             const BucketValues& values) {
  summary.captures += stamp.captures;
  if (!values.valid) return;
  summary.valid += values.valid;
  summary.minimum = fminf(summary.minimum, values.minimum);
  summary.maximum = fmaxf(summary.maximum, values.maximum);
  total += double(values.mean) * values.valid;
}

template<unsigned BucketCount, uint32_t BucketIntervalMs>
class BucketRecorder {
 public:
  BucketStamp stamps[BucketCount];
  BucketSeries<BucketCount> series[MaxSeries];
  uint64_t elapsedMs;
  uint32_t lastCapture, tick;
  unsigned count, omitted;

  void reset() {
    elapsedMs = lastCapture = tick = count = omitted = 0;
    for (auto& entry : series) entry.used = false;
  }

  unsigned position(unsigned chronological) const {
    return (tick + BucketCount + 1 - count + chronological) % BucketCount;
  }

  BucketSummary summarizeCompleted(const BucketSeries<BucketCount>& selected,
                                   unsigned requested) const {
    BucketSummary result;
    if (count < 2 || requested == 0) return result;
    const unsigned end = count - 1;
    result.buckets = requested < end ? requested : end;
    double total = 0;
    for (unsigned n = end - result.buckets; n < end; ++n) {
      const unsigned slot = position(n);
      accumulateBucket(result, total, stamps[slot], selected.buckets[slot]);
    }
    if (result.valid) result.mean = total / result.valid;
    return result;
  }

  BucketSummary summarizeCalendar(const BucketSeries<BucketCount>& selected, uint32_t startEpoch,
                                  uint32_t endEpoch, Stamp now) const {
    BucketSummary result;
    double total = 0;
    // The newest bucket is still open. The others need corroborated wall time.
    for (unsigned n = 0; n + 1 < count; ++n) {
      const unsigned slot = position(n);
      const auto& stamp = stamps[slot];
      const auto ageSeconds = uint32_t(now.uptime - stamp.time.uptime) / 1000;
      if (ageSeconds >= now.epoch) continue;
      const auto expectedEpoch = now.epoch - ageSeconds;
      const uint32_t epoch = stamp.time.epoch;
      const auto difference = expectedEpoch > epoch ? expectedEpoch - epoch : epoch - expectedEpoch;
      const bool corroborated = stamp.timeConsistent && difference <= 1;
      const auto bucketStart = corroborated ? epoch : expectedEpoch;
      if (bucketStart < startEpoch || bucketStart >= endEpoch ||
          endEpoch - bucketStart < BucketIntervalMs / 1000) continue;
      ++result.bucketsRetained;
      if (!corroborated) continue;
      ++result.buckets;
      accumulateBucket(result, total, stamp, selected.buckets[slot]);
    }
    if (result.valid) result.mean = total / result.valid;
    return result;
  }

  void capture(const Recorder& recent) {
    if (!recent.count) return;
    const auto& sample = recent.stamps[recent.current];
    if (count) elapsedMs += uint32_t(sample.uptime - lastCapture);
    lastCapture = sample.uptime;
    const uint32_t nextTick = elapsedMs / BucketIntervalMs;
    if (!count || nextTick != tick) {
      const uint32_t advance = count ? nextTick - tick : 1;
      const unsigned clear = advance < BucketCount ? advance : BucketCount;
      count = count + clear < BucketCount ? count + clear : BucketCount;
      tick = nextTick;
      for (unsigned n = 0; n < clear; ++n) {
        const unsigned slot = (tick + BucketCount - n) % BucketCount;
        const uint64_t age = elapsedMs % BucketIntervalMs + uint64_t(n) * BucketIntervalMs;
        auto& stamp = stamps[slot];
        stamp.time.uptime = sample.uptime - uint32_t(age);
        stamp.time.epoch = 0;
        stamp.captures = 0;
        stamp.timeConsistent = false;
      }
      for (auto& saved : series) {
        if (saved.used && tick - saved.lastTick >= BucketCount) {
          saved.used = false;
        }
        if (!saved.used) continue;
        for (unsigned n = 0; n < clear; ++n) {
          saved.buckets[(tick + BucketCount - n) % BucketCount].valid = 0;
        }
      }
    }

    const unsigned slot = tick % BucketCount;
    auto& stamp = stamps[slot];
    const uint32_t elapsedSeconds = (elapsedMs % BucketIntervalMs) / 1000;
    const uint32_t startEpoch = sample.epoch > elapsedSeconds ? sample.epoch - elapsedSeconds : 0;
    if (stamp.captures++ == 0) {
      stamp.timeConsistent = startEpoch != 0;
    } else if (stamp.timeConsistent) {
      // Capture uptime and epoch are rounded separately to whole seconds.
      const uint32_t difference = startEpoch > stamp.time.epoch
          ? startEpoch - stamp.time.epoch : stamp.time.epoch - startEpoch;
      stamp.timeConsistent = startEpoch != 0 && difference <= 1;
    }
    if (!stamp.time.epoch) {
      stamp.time.epoch = startEpoch;
    }
    for (const auto& incoming : recent.series) {
      if (!incoming.used || !isfinite(incoming.values[recent.current])) continue;
      put(incoming, incoming.values[recent.current], slot);
    }
  }

 private:
  void put(const Series& incoming, float value, unsigned slot) {
    BucketSeries<BucketCount>* found = nullptr;
    BucketSeries<BucketCount>* vacant = nullptr;
    for (auto& entry : series) {
      if (entry.used && incoming.metric == entry.metric && !strcmp(entry.source, incoming.source)) {
        found = &entry;
        break;
      }
      if (!entry.used && !vacant) vacant = &entry;
    }
    if (!found) {
      if (!vacant) {
        ++omitted;
        return;
      }
      found = vacant;
      for (auto& bucket : found->buckets) bucket.valid = 0;
      memcpy(found->source, incoming.source, sizeof(found->source));
      found->metric = incoming.metric;
      found->used = true;
    }
    found->lastTick = tick;
    auto& bucket = found->buckets[slot];
    if (!bucket.valid) {
      bucket = {value, value, value, 1};
    } else {
      bucket.minimum = fminf(bucket.minimum, value);
      bucket.maximum = fmaxf(bucket.maximum, value);
      ++bucket.valid;
      bucket.mean = float(double(bucket.mean) + (double(value) - bucket.mean) / bucket.valid);
    }
  }
};

using DailyRecorder = BucketRecorder<DailyCapacity, DailyIntervalMs>;
using MonthlyRecorder = BucketRecorder<MonthlyCapacity, MonthlyIntervalMs>;
static_assert(sizeof(MonthlyRecorder) <= 736 * 1024, "Monthly history PSRAM budget");
using WeeklyRecorder = BucketRecorder<WeeklyCapacity, WeeklyIntervalMs>;
static_assert(sizeof(DailyRecorder) <= 304 * 1024, "Daily history PSRAM budget");
static_assert(sizeof(WeeklyRecorder) <= 344 * 1024, "Weekly history PSRAM budget");

}  // namespace founderHistory
