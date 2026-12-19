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
  struct Statistics { float minimum, maximum, mean; };
  Statistics statistics[BucketCount];
  uint8_t validCounts[BucketCount];

  BucketValues bucketAt(unsigned slot) const {
    const uint16_t valid = validCounts[slot];
    if (!valid) return {NAN, NAN, NAN, 0};
    const auto& values = statistics[slot];
    return {values.minimum, values.maximum, values.mean, valid};
  }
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
  // Captures are at least IntervalMs apart and each series contributes once per capture.
  static_assert(BucketIntervalMs > 0 && 1 + (BucketIntervalMs - 1) / IntervalMs <= UINT8_MAX,
                "Valid samples in one bucket must fit in a byte");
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
      accumulateBucket(result, total, stamps[slot], selected.bucketAt(slot));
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
      accumulateBucket(result, total, stamp, selected.bucketAt(slot));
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
          saved.validCounts[(tick + BucketCount - n) % BucketCount] = 0;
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
    for (unsigned i = 0; i < MaxSeries; ++i) {
      const auto& incoming = recent.series[i];
      if (!incoming.used) continue;
      const float value = incoming.values[recent.current];
      if (!isfinite(value)) continue;
      // Live and aggregate retention can recycle slots at different times.
      auto* saved = &series[savedSlot[i]];
      if (!matches(*saved, incoming)) {
        saved = findOrCreate(incoming);
        if (!saved) continue;
        savedSlot[i] = static_cast<uint8_t>(saved - series);
      }
      accumulate(*saved, value, slot);
    }
  }

 private:
  using SavedSeries = BucketSeries<BucketCount>;
  static_assert(MaxSeries - 1 <= UINT8_MAX, "Aggregate series slot must fit in a byte");
  uint8_t savedSlot[MaxSeries]{};

  static bool matches(const SavedSeries& saved, const Series& incoming) {
    return saved.used && saved.metric == incoming.metric && !strcmp(saved.source, incoming.source);
  }

  SavedSeries* findOrCreate(const Series& incoming) {
    SavedSeries* vacant = nullptr;
    for (auto& entry : series) {
      if (matches(entry, incoming)) return &entry;
      if (!entry.used && !vacant) vacant = &entry;
    }
    if (!vacant) {
      if (omitted != UINT32_MAX) ++omitted;
      return nullptr;
    }
    // Until the ring fills, retained slots are 0..count-1. Each later slot is
    // cleared for all active series when capture() advances the ring.
    for (unsigned i = 0; i < count; ++i) vacant->validCounts[i] = 0;
    memcpy(vacant->source, incoming.source, sizeof(vacant->source));
    vacant->metric = incoming.metric;
    vacant->used = true;
    return vacant;
  }

  void accumulate(SavedSeries& saved, float value, unsigned slot) {
    saved.lastTick = tick;
    auto& bucket = saved.statistics[slot];
    auto& valid = saved.validCounts[slot];
    if (!valid) {
      bucket = {value, value, value};
      valid = 1;
    } else {
      bucket.minimum = fminf(bucket.minimum, value);
      bucket.maximum = fmaxf(bucket.maximum, value);
      ++valid;
      bucket.mean = float(double(bucket.mean) + (double(value) - bucket.mean) / valid);
    }
  }
};

using DailyRecorder = BucketRecorder<DailyCapacity, DailyIntervalMs>;
using MonthlyRecorder = BucketRecorder<MonthlyCapacity, MonthlyIntervalMs>;
static_assert(sizeof(MonthlyRecorder) <= 597 * 1024, "Monthly history PSRAM budget");
using WeeklyRecorder = BucketRecorder<WeeklyCapacity, WeeklyIntervalMs>;
static_assert(sizeof(DailyRecorder) <= 241 * 1024, "Daily history PSRAM budget");
static_assert(sizeof(WeeklyRecorder) <= 281 * 1024, "Weekly history PSRAM budget");

}  // namespace founderHistory
