#pragma once
#include <algorithm>
#include <math.h>
#include <stdint.h>
#include <string.h>
namespace founderHistory {
constexpr unsigned Capacity = 120, MaxSeries = 64;
static_assert(Capacity <= UINT8_MAX, "Retained samples must fit in a byte");
constexpr uint32_t IntervalMs = 30000;
constexpr uint32_t MaxCaptureGapMs = IntervalMs + IntervalMs / 2;
constexpr uint32_t ShortEstimateMs = 5 * 60000;
struct Stamp {
  uint32_t uptime = 0, epoch = 0;
};
struct Series {
  char source[40] = {};
  uint8_t metric = 0;
  bool used = false;
  uint8_t retainedSamples = 0;
  float values[Capacity];
};
enum class TrailingStatistic : uint8_t { Median, Minimum, Maximum, Mean, StandardDeviation };
struct Summary {
  unsigned valid = 0, expected = 0;
  bool completeWindow = false;
  double minimum = NAN, maximum = NAN, mean = NAN, median = NAN, standardDeviation = NAN, change = NAN;
  double ratePerMinute = NAN, trendPerMinute = NAN, fittedLatest = NAN;
  uint32_t changeSpanMs = 0;
};

struct RangeDwell {
  double insideMs = 0, valueMs = 0;
  uint32_t observedMs = 0;
};

struct SpikeSummary {
  unsigned checked = 0, count = 0;
  uint32_t latestUptime = 0;
  double latestValue = 0, latestBaseline = 0;
};

struct LightTransitions {
  unsigned checked = 0, count = 0;
  uint32_t latestUptime = 0;
  float latestBefore = 0, latestAfter = 0;
};

struct CaptureAges {
  uint16_t values[MaxSeries][Capacity];
};
class Recorder {
 public:
  Stamp stamps[Capacity];
  Series series[MaxSeries];
  unsigned count = 0, next = 0, current = 0, omitted = 0;
  bool sampled = false;
  uint32_t last = 0;
  // The age plane is optional and only read for retained finite values.
  void begin(CaptureAges* ages = nullptr) {
    captureAges = ages;
    count = next = current = omitted = 0;
    sampled = false;
    last = 0;
    for (auto& s : series) {
      s.used = false;
      s.retainedSamples = 0;
      for (auto& v : s.values) {
        v = NAN;
      }
    }
  }
  bool due(uint32_t now) const { return !sampled || uint32_t(now - last) >= IntervalMs; }
  bool start(uint32_t now, uint32_t epoch) {
    if (!due(now)) return false;
    sampled = true;
    last = now;
    current = next;
    stamps[current].uptime = now;
    stamps[current].epoch = epoch;
    next = (next + 1) % Capacity;
    if (count < Capacity) {
      ++count;
    }
    omitted = 0;
    nextSeriesSlot = 0;
    for (auto& s : series) {
      if (!s.used) continue;
      if (isfinite(s.values[current])) --s.retainedSamples;
      s.values[current] = NAN;
      s.used = s.retainedSamples != 0;
    }
    return true;
  }
  uint32_t age(const Series& selected, unsigned index) const {
    if (!captureAges || !isfinite(selected.values[index])) return UINT32_MAX;
    const uint16_t captured = captureAges->values[&selected - series][index];
    return captured == UINT16_MAX ? UINT32_MAX : captured;
  }
  bool put(const char* source, unsigned metric, float value, uint32_t ageMs = UINT32_MAX) {
    const auto matches = [&](const Series& slot) {
      return slot.used && slot.metric == metric && !strcmp(slot.source, source);
    };
    Series* target = &series[nextSeriesSlot];
    if (!matches(*target)) {
      target = nullptr;
      for (auto& slot : series) {
        if (matches(slot)) {
          target = &slot;
          break;
        }
      }
    }
    if (!target) {
      for (auto& s : series) {
        if (!s.used) {
          target = &s;
          strncpy(s.source, source, sizeof(s.source) - 1);
          s.source[sizeof(s.source) - 1] = 0;
          s.metric = metric;
          s.used = true;
          s.retainedSamples = 0;
          for (auto& v : s.values) {
            v = NAN;
          }
          break;
        }
      }
    }
    if (!target) {
      ++omitted;
      return false;
    }
    const unsigned slot = unsigned(target - series);
    nextSeriesSlot = (slot + 1) % MaxSeries;
    if (captureAges) captureAges->values[slot][current] = ageMs < UINT16_MAX ? uint16_t(ageMs) : UINT16_MAX;
    if (isfinite(target->values[current])) --target->retainedSamples;
    if (isfinite(value)) {
      target->values[current] = value;
      ++target->retainedSamples;
    } else {
      target->values[current] = NAN;
    }
    return true;
  }
  float trailingMedian(const Series& selected, unsigned width) const {
    return trailingMedian(selected, width, count);
  }
  float trailingMedian(const Series& selected, unsigned width, unsigned end) const {
    return trailingStatistic(selected, width, end, TrailingStatistic::Median);
  }
  double trailingStatistic(const Series& selected, unsigned width, unsigned end, TrailingStatistic statistic) const {
    if ((width != 3 && width != 5) || end > count || end < width) return NAN;
    float values[5];
    uint32_t previous = 0;
    for (unsigned n = 0; n < width; ++n) {
      const unsigned index = position(end - width + n);
      values[n] = selected.values[index];
      const uint32_t tick = stamps[index].uptime;
      const uint32_t gap = tick - previous;
      if (!isfinite(values[n]) || (n && (!gap || gap > MaxCaptureGapMs))) return NAN;
      previous = tick;
    }
    if (statistic == TrailingStatistic::Minimum) return *std::min_element(values, values + width);
    if (statistic == TrailingStatistic::Maximum) return *std::max_element(values, values + width);
    if (statistic == TrailingStatistic::Mean || statistic == TrailingStatistic::StandardDeviation) {
      double sum = 0;
      for (unsigned n = 0; n < width; ++n) sum += values[n];
      const double mean = sum / width;
      if (statistic == TrailingStatistic::Mean) return mean;
      double squared = 0;
      for (unsigned n = 0; n < width; ++n) {
        const double difference = values[n] - mean;
        squared += difference * difference;
      }
      return sqrt(squared / width);
    }
    std::sort(values, values + width);
    return values[width / 2];
  }

  // A historical replay may only see the prefix through its own capture.
  Summary summarize(const Series& selected, uint32_t window, unsigned end = Capacity) const {
    if (end > count) end = count;
    Summary result;
    result.expected = window / IntervalMs;
    if (!end || !selected.used || window < IntervalMs) {
      return result;
    }
    const auto latest = stamps[position(end - 1)].uptime;
    result.completeWindow = uint32_t(latest - stamps[position(0)].uptime) >= window - IntervalMs;
    float ordered[Capacity];
    double mean = 0, squaredDeviation = 0;
    double meanTime = 0, timeSquaredDeviation = 0, timeValueCovariance = 0;
    float oldestValid = NAN;
    uint32_t oldestValidAge = 0;
    for (unsigned n = 0; n < end; ++n) {
      const auto index = position(n);
      const uint32_t age = latest - stamps[index].uptime;
      const float value = selected.values[index];
      if (age >= window || !isfinite(value)) {
        continue;
      }
      if (!result.valid) {
        oldestValid = value;
        oldestValidAge = age;
      }
      ordered[result.valid++] = value;
      // Online variance avoids cancellation when values are close together.
      const double delta = double(value) - mean;
      mean += delta / result.valid;
      squaredDeviation += delta * (double(value) - mean);
      // Fit against actual capture times, relative to the newest capture.
      const double time = -double(age) / 60000.0;
      const double timeDelta = time - meanTime;
      meanTime += timeDelta / result.valid;
      timeSquaredDeviation += timeDelta * (time - meanTime);
      timeValueCovariance += timeDelta * (double(value) - mean);
    }
    if (result.completeWindow && result.valid * 5 >= result.expected * 4) {
      std::sort(ordered, ordered + result.valid);
      result.minimum = ordered[0];
      result.maximum = ordered[result.valid - 1];
      result.mean = mean;
      const unsigned middle = result.valid / 2;
      result.median = result.valid % 2 ? ordered[middle]
                                       : (double(ordered[middle - 1]) + ordered[middle]) / 2;
      result.standardDeviation = sqrt(fmax(0.0, squaredDeviation / result.valid));
      const float newest = selected.values[position(end - 1)];
      if (isfinite(newest) && oldestValidAge && oldestValidAge >= window - IntervalMs) {
        result.change = double(newest) - oldestValid;
        result.changeSpanMs = oldestValidAge;
        result.ratePerMinute = result.change * 60000.0 / oldestValidAge;
        if (result.valid >= 3 && timeSquaredDeviation > 0) {
          result.trendPerMinute = timeValueCovariance / timeSquaredDeviation;
          result.fittedLatest = mean - result.trendPerMinute * meanTime;
        }
      }
    }
    return result;
  }

  double temperatureEstimate(const Series& selected, const Summary& stats, unsigned end = Capacity) const {
    if (end > count) end = count;
    if (!end) return NAN;
    // Require a continuous five-minute fit with a bounded residual and extrapolation.
    constexpr double MaxResidualC = 0.25, MaxChangeC = 1.5;
    constexpr double HorizonMinutes = ShortEstimateMs / 60000.0;
    const double projectedChange = stats.trendPerMinute * HorizonMinutes;
    if (stats.valid < ShortEstimateMs / IntervalMs || !isfinite(stats.fittedLatest) ||
        !isfinite(projectedChange) || fabs(projectedChange) > MaxChangeC) return NAN;
    const auto latest = stamps[position(end - 1)].uptime;
    uint32_t previousAge = 0;
    for (unsigned n = end; n > 0; --n) {
      const auto index = position(n - 1);
      const uint32_t age = latest - stamps[index].uptime;
      if (age >= ShortEstimateMs) break;
      const double fitted = stats.fittedLatest - stats.trendPerMinute * (age / 60000.0);
      const float value = selected.values[index];
      if (age - previousAge > MaxCaptureGapMs || !isfinite(value) || fabs(value - fitted) > MaxResidualC) {
        return NAN;
      }
      previousAge = age;
    }
    return stats.fittedLatest + projectedChange;
  }

  SpikeSummary spikes(const Series& selected, uint32_t window, double minimumDelta) const {
    SpikeSummary result;
    if (count < 5 || !selected.used) return result;
    const auto latest = stamps[position(count - 1)].uptime;
    for (unsigned n = 0; n + 4 < count; ++n) {
      if (uint32_t(latest - stamps[position(n)].uptime) >= window) continue;
      uint32_t times[5];
      double values[5];
      bool contiguous = true;
      for (unsigned i = 0; i < 5; ++i) {
        const auto index = position(n + i);
        times[i] = stamps[index].uptime;
        values[i] = selected.values[index];
        const uint32_t gap = i ? times[i] - times[i - 1] : IntervalMs;
        if (!isfinite(values[i]) || !gap || gap > MaxCaptureGapMs) {
          contiguous = false;
          break;
        }
      }
      if (!contiguous) continue;
      ++result.checked;
      const double change = values[3] - values[1];
      const double fraction = double(uint32_t(times[2] - times[1])) / uint32_t(times[3] - times[1]);
      const double baseline = values[1] + change * fraction;
      const double nearbyChange = fmax(fabs(change), fmax(fabs(values[1] - values[0]), fabs(values[4] - values[3])));
      if (fabs(values[2] - baseline) > fmax(minimumDelta, 3 * nearbyChange)) {
        ++result.count;
        result.latestUptime = times[2];
        result.latestValue = values[2];
        result.latestBaseline = baseline;
      }
    }
    return result;
  }

  LightTransitions lightTransitions(const Series& selected, uint32_t window, double threshold) const {
    LightTransitions result;
    if (count < 4 || !selected.used || !(threshold > 0)) return result;
    const auto latest = stamps[position(count - 1)].uptime;
    const double lower = threshold * 0.95, upper = threshold * 1.05;
    for (unsigned n = 0; n + 3 < count; ++n) {
      if (uint32_t(latest - stamps[position(n)].uptime) >= window) continue;
      float values[4];
      uint32_t times[4];
      bool contiguous = true;
      for (unsigned i = 0; i < 4; ++i) {
        const auto index = position(n + i);
        values[i] = selected.values[index];
        times[i] = stamps[index].uptime;
        const uint32_t gap = i ? times[i] - times[i - 1] : IntervalMs;
        if (!isfinite(values[i]) || values[i] < 0 || !gap || gap > MaxCaptureGapMs) {
          contiguous = false;
          break;
        }
      }
      if (!contiguous) continue;
      ++result.checked;
      const bool rising = values[0] <= lower && values[1] <= lower &&
                          values[2] >= upper && values[3] >= upper;
      const bool falling = values[0] >= upper && values[1] >= upper &&
                           values[2] <= lower && values[3] <= lower;
      if (rising || falling) {
        ++result.count;
        result.latestUptime = times[2];
        result.latestBefore = values[1];
        result.latestAfter = values[2];
      }
    }
    return result;
  }

  RangeDwell dwell(const Series& selected, uint32_t window, double lower, double upper) const {
    RangeDwell result;
    if (count < 2 || !selected.used) {
      return result;
    }
    const auto latest = stamps[position(count - 1)].uptime;
    for (unsigned n = 1; n < count; ++n) {
      const auto first = position(n - 1), second = position(n);
      const uint32_t olderAge = latest - stamps[first].uptime;
      const uint32_t newerAge = latest - stamps[second].uptime;
      const uint32_t span = olderAge - newerAge;
      const double a = selected.values[first], b = selected.values[second];
      // A missed capture leaves a gap. Small scheduler jitter is tolerated.
      if (newerAge >= window || !span || span > MaxCaptureGapMs ||
          !isfinite(a) || !isfinite(b)) {
        continue;
      }
      const uint32_t clipped = olderAge > window ? window - newerAge : span;
      result.observedMs += clipped;
      const double slope = b - a;
      const double clippedStart = b - slope * clipped / span;
      result.valueMs += (clippedStart + b) * 0.5 * clipped;
      if (slope == 0) {
        if (a >= lower && a <= upper) {
          result.insideMs += clipped;
        }
        continue;
      }
      const double lowerCross = (lower - a) / slope, upperCross = (upper - a) / slope;
      const double start = fmax(double(span - clipped) / span, fmin(lowerCross, upperCross));
      const double end = fmin(1.0, fmax(lowerCross, upperCross));
      result.insideMs += fmax(0.0, end - start) * span;
    }
    return result;
  }

  unsigned position(unsigned chronological) const {
    return (next + Capacity - count + chronological) % Capacity;
  }

 private:
  CaptureAges* captureAges = nullptr;
  unsigned nextSeriesSlot = 0;
};
}  // namespace founderHistory
