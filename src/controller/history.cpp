#include "controller/history.h"

#include <ArduinoJson.h>
#include <esp_timer.h>
#include <new>
#include <memory>
#include <esp_heap_caps.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

#include "controller/automation.h"
#include "controller/device_profiles.h"
#include "controller/devices.h"
#include "controller/history_policy.h"
#include "controller/history_number.h"
#include "controller/history_recipe.h"
#include "controller/history_buckets.h"
#include "controller/json_response.h"
#include "controller/output_test.h"
#include "controller/pid_preview.h"
#include "controller/outputs.h"
#include "controller/strict_json.h"
#include "controller/storage_readback.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "modules/fan.h"
#include "modules/signal_registry.h"
#include "modules/time_sync.h"
namespace founderHistory {
static Recorder history;
static CaptureAges* captureAges = nullptr;
struct WindowCacheEntry {
  const Series* series = nullptr;
  unsigned end = 0, minutes = 0;
  WindowMetric metric = WindowMetric::Slope;
  MeasuredWindow result;
};
static WindowCacheEntry windowCache[16];
static unsigned cachedWindows = 0, nextWindow = 0;
static uint32_t omittedSamplesTotal = 0;
static uint32_t captureCount = 0, lastCaptureUs = 0, maxCaptureUs = 0;
static DailyRecorder* daily = nullptr;
static WeeklyRecorder* weekly = nullptr;
static MonthlyRecorder* monthly = nullptr;
// Keep the seven existing output and fan metrics in their established slots.
static constexpr unsigned FirstOutputMetric = founderAutomation::OriginalPhysicalCount;
static constexpr unsigned FirstVirtualMetric = FirstOutputMetric + 7;
static constexpr bool isOutputMetric(unsigned metric) {
  return metric >= FirstOutputMetric && metric < FirstVirtualMetric;
}
static constexpr size_t LiveResponseMaxBytes = 384 * 1024;
static constexpr size_t BucketResponseMaxBytes = 192 * 1024;
// Keep large JSON construction separate from the socket send budget.
static constexpr uint32_t RenderBudgetUs = 250000;

// Keep the normal reservation small and grow in bounded steps for wide values.
class HistoryResponse {
 public:
  HistoryResponse(String& output, size_t initial, size_t maximum)
      : output_(output), maximum_(maximum) {
    output_ = "";
    ensure(initial);
  }
  bool ok() const { return ok_; }
  bool timedOut() const { return timedOut_; }
  bool checkpoint() {
    founderOutputTest::loop();
    if (ok_ && uint32_t(esp_timer_get_time()) - started_ >= RenderBudgetUs) {
      timedOut_ = true;
      ok_ = false;
    }
    return ok_;
  }

  void operator+=(const char* value) { append(value, strlen(value)); }
  void operator+=(char value) {
    const char text[] = {value, '\0'};
    append(text, 1);
  }
  void operator+=(uint32_t value) {
    char digits[11];
    auto* end = digits + sizeof(digits) - 1;
    const auto* start = unsignedDigits(end, value);
    append(start, end - start);
  }

  void sample(float value) {
    if (!isfinite(value)) {
      *this += "null";
      return;
    }
    char whole[15];
    if (const char* start = wholeSample(whole, value)) {
      append(start, whole + sizeof(whole) - 1 - start);
      return;
    }
    // Sign, up to 39 integer digits, three fractional digits and terminator.
    char digits[48];
    const int length = snprintf(digits, sizeof(digits), "%.3f", double(value));
    appendFormatted(digits, sizeof(digits), length);
  }

  void object(const JsonDocument& document, bool leaveOpen) {
    if (!checkpoint()) return;
    const size_t length = measureJson(document);
    const size_t start = output_.length();
    if (document.overflowed() || !ensure(start + length + 1) ||
        !founderJson::appendObject(output_, document) || output_.length() != start + length) {
      ok_ = false;
      return;
    }
    if (leaveOpen) output_.remove(output_.length() - 1);
    checkpoint();
  }
 private:
  const uint32_t started_ = uint32_t(esp_timer_get_time());
  uint8_t fragments_ = 0;
  bool timedOut_ = false;
  String& output_;
  const size_t maximum_;
  size_t reserved_ = 0;
  bool ok_ = true;

  bool ensure(size_t length) {
    if (!ok_ || length > maximum_) return ok_ = false;
    if (length <= reserved_) return true;
    reserved_ = std::min(maximum_, std::max(length, reserved_ + reserved_ / 4));
    return ok_ = output_.reserve(reserved_);
  }
  void append(const char* data, size_t length) {
    if (ensure(output_.length() + length)) {
      ok_ = output_.concat(data, length);
      if (++fragments_ == 16) {
        fragments_ = 0;
        checkpoint();
      }
    }
  }
  void appendFormatted(const char* data, size_t capacity, int length) {
    if (length <= 0 || size_t(length) >= capacity) {
      ok_ = false;
      return;
    }
    append(data, size_t(length));
  }
};

static int historyResult(HistoryResponse& response, String& output) {
  if (response.checkpoint()) return 200;
  output = response.timedOut() ? R"({"error":"HISTORY_BUSY"})" : HistoryMemoryError;
  return 503;
}
using founderVirtualSensors::Quantity;
static_assert(FirstVirtualMetric + unsigned(Quantity::Count) <= founderAutomation::PhysicalTag,
              "History metrics must not overlap tagged physical IDs");
template<class T>
static T* allocateHistoryStorage() {
  void* storage = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return storage ? new (storage) T : nullptr;

}
// Only the upper bound is persistent. Never write samples or buckets to NVS.
static constexpr char RetentionKey[] = "history-limit";
static constexpr const char* Limits[] = {"live", "daily", "weekly", "monthly"};
static constexpr uint8_t MaxLimit = 3;
static uint8_t retention = MaxLimit;
static bool retentionOk = true;

void loadRetention(Preferences& storage, bool ready) {
  using founderStorage::KeyState;
  const auto state = ready ? founderStorage::probeKey(storage, RetentionKey) : KeyState::Inconsistent;
  retentionOk = state == KeyState::Missing;
  retention = retentionOk ? MaxLimit : 0;
  if (state != KeyState::Present) return;
  uint8_t record[4]{};
  if (storage.getBytesLength(RetentionKey) == sizeof(record) &&
      storage.getBytes(RetentionKey, record, sizeof(record)) == sizeof(record) &&
      record[0] == 1 && record[1] == 0xfe && record[2] <= MaxLimit && record[3] == uint8_t(~record[2])) {
    retention = record[2];
    retentionOk = true;
  }
}

static bool exactLimit(JsonVariantConst value, const char* name) {
  const auto text = value.as<JsonString>();
  return text && text.size() == strlen(name) && !memcmp(text.c_str(), name, text.size());
}
bool retentionMatches(JsonVariantConst value) {
  return exactLimit(value, retentionOk ? Limits[retention] : "unverified");
}
static unsigned limitIndex(JsonVariantConst value) {
  for (unsigned i = 0; i <= MaxLimit; ++i) {
    if (exactLimit(value, Limits[i])) return i;
  }
  return MaxLimit + 1;
}
bool validRetention(JsonVariantConst value) {
  return limitIndex(value) <= MaxLimit;
}
void appendRetention(JsonObject report) {
  report["settings_ok"] = retentionOk;
  report["limit"] = retentionOk ? Limits[retention] : "unverified";
  report["daily"] = daily != nullptr;
  report["weekly"] = weekly != nullptr;
  report["monthly"] = monthly != nullptr;
}

template<class Tier>
static void configureTier(Tier*& tier, uint8_t minimum, bool reset) {
  if (retention < minimum) {
    if (tier) {
      tier->~Tier();
      heap_caps_free(tier);
      tier = nullptr;
    }
    return;
  }
  if (!tier) {
    tier = allocateHistoryStorage<Tier>();
    reset = true;
  }
  if (reset && tier) tier->reset();
}

static void configureTiers(bool reset) {
  configureTier(daily, 1, reset);
  configureTier(weekly, 2, reset);
  configureTier(monthly, 3, reset);
}

bool saveRetention(Preferences& storage, JsonVariantConst value) {
  const auto next = limitIndex(value);
  if (next > MaxLimit) return false;
  if (retentionOk && retention == next) return true;
  const uint8_t record[] = {1, 0xfe, uint8_t(next), uint8_t(~next)};
  const bool saved = founderStorage::saveFixed(storage, RetentionKey, record, retentionOk);
  if (!saved && retentionOk) return false;
  // An unconfirmed commit can have landed. Until recovery use only the
  // short ring needed for rule inputs, independent of aggregate storage.
  retention = saved ? next : 0;
  configureTiers(false);
  return saved;
}

void begin() {
  omittedSamplesTotal = 0;
  captureCount = lastCaptureUs = maxCaptureUs = 0;
  configureTiers(true);
  if (!captureAges) captureAges = allocateHistoryStorage<CaptureAges>();
  history.begin(captureAges);
  cachedWindows = nextWindow = 0;
}
static void collect(const char* source, SignalId signal, const founderDevices::SignalSample& sample) {
  history.put(source, founderAutomation::physicalQuantityId(signal),
              sample.quality == grovaSignal::Quality::Valid ? sample.value : NAN,
              sample.sampleTimeKnown ? sample.ageMs : UINT32_MAX);
}
void loop() {
  const auto now = uint32_t(millis());
  if (!history.due(now)) return;
  const auto started = esp_timer_get_time();
  cachedWindows = nextWindow = 0;
  history.start(now, isTimeSynced() ? getEpochSeconds() : 0);
  for (unsigned n = 0; n < 5; ++n) {
    history.put(founderEquipment::channels()[n].id, FirstOutputMetric + n,
                founderOutputs::ready() ? founderOutputs::applied(n) : NAN);
  }
  history.put("FAN1", FirstOutputMetric + 5, getFanPercent());
  history.put("FAN2", FirstOutputMetric + 6, getFan2Percent());
  founderDevices::forEachSignal(now, collect);
  founderDevices::forEachAirVpd(now, [](const char* source, float value, uint32_t ageMs) {
    history.put(source, FirstVirtualMetric + unsigned(Quantity::AirVpd), value, ageMs);
  });
  founderVirtualSensors::forEachSignal(now, [](const char* source, Quantity quantity,
                                          const founderDevices::SignalSample& sample) {
    if (sample.quality == grovaSignal::Quality::Valid) {
      history.put(source, FirstVirtualMetric + unsigned(quantity), sample.value, sample.ageMs);
    }
  });
  omittedSamplesTotal += std::min<uint32_t>(history.omitted, UINT32_MAX - omittedSamplesTotal);
  if (daily) daily->capture(history);
  if (weekly) weekly->capture(history);
  if (monthly) monthly->capture(history);
  lastCaptureUs = uint32_t(esp_timer_get_time() - started);
  maxCaptureUs = std::max(maxCaptureUs, lastCaptureUs);
  if (captureCount != UINT32_MAX) ++captureCount;
}
void appendStorageFootprint(JsonObject storage) {
  storage["live_ring_bytes"] = sizeof(history);
  storage["psram_budget_bytes"] = sizeof(*daily) + sizeof(*weekly) + sizeof(*monthly) + sizeof(*captureAges);
  storage["sample_ages_bytes"] = captureAges ? sizeof(*captureAges) : 0;
  storage["daily_bytes"] = daily ? sizeof(*daily) : 0;
  storage["weekly_bytes"] = weekly ? sizeof(*weekly) : 0;
  storage["monthly_bytes"] = monthly ? sizeof(*monthly) : 0;
}

void appendCaptureTiming(JsonDocument& status) {
  if (!captureCount) return;
  auto timing = status["history_capture_timing"].to<JsonObject>();
  timing["capture_count"] = captureCount;
  timing["sample_ages_retained"] = captureAges != nullptr;
  timing["last_omitted_samples"] = history.omitted;
  timing["omitted_samples_total"] = omittedSamplesTotal;
  if (daily) timing["daily_omitted_samples_total"] = daily->omitted;
  if (weekly) timing["weekly_omitted_samples_total"] = weekly->omitted;
  if (monthly) timing["monthly_omitted_samples_total"] = monthly->omitted;
  timing["last_capture_us"] = lastCaptureUs;
  timing["max_capture_us"] = maxCaptureUs;
}
static const char* metricName(unsigned metric) {
  if (founderAutomation::isPhysicalQuantity(metric)) return founderAutomation::quantityName(metric);
  if (isOutputMetric(metric)) return "actuation.percent";
  return founderVirtualSensors::quantityInfo(static_cast<Quantity>(metric - FirstVirtualMetric)).id;
}

static const Series* sensorSeries(const char* source, const char* signal) {
  for (const auto& series : history.series) {
    if (series.used && !isOutputMetric(series.metric) &&
        !strcmp(series.source, source) && !strcmp(metricName(series.metric), signal)) return &series;
  }
  return nullptr;
}

static unsigned captureCountAt(uint32_t targetUptime) {
  // Find the newest capture at or before the requested point in this boot's ring.
  unsigned low = 0, high = history.count;
  while (low < high) {
    const unsigned middle = low + (high - low) / 2;
    const auto stamp = history.stamps[history.position(middle)].uptime;
    if (int32_t(targetUptime - stamp) >= 0) low = middle + 1;
    else high = middle;
  }
  return low;
}

HistoricalReading pastReading(const char* source, const char* signal, uint32_t targetUptime) {
  HistoricalReading result;
  const unsigned count = captureCountAt(targetUptime);
  if (!count) return result;
  const unsigned index = history.position(count - 1);
  result.hasCapture = true;
  result.captureUptime = history.stamps[index].uptime;
  const uint32_t lag = targetUptime - result.captureUptime;
  const Series* series = sensorSeries(source, signal);
  if (!series) result.reason = "source_missing";
  else if (!isfinite(series->values[index])) result.reason = "sample_missing";
  else {
    result.sampleAge = history.age(*series, index);
    if (result.sampleAge == UINT32_MAX) result.reason = "time_unknown";
    else if (lag > IntervalMs || result.sampleAge > IntervalMs - lag) result.reason = "too_old";
    else {
      result.available = true;
      result.reason = "available";
      result.value = series->values[index];
    }
  }
  return result;
}

HistoricalReading measuredMedian(const char* source, const char* signal, uint32_t at, unsigned width) {
  HistoricalReading result;
  result.reason = "window_incomplete";
  const unsigned end = captureCountAt(at);
  if ((width != 3 && width != 5) || end < width) return result;
  const auto* series = sensorSeries(source, signal);
  if (!series) { result.reason = "source_missing"; return result; }
  uint32_t previous = 0;
  for (unsigned n = end - width; n < end; ++n) {
    const unsigned index = history.position(n);
    if (!isfinite(series->values[index])) { result.reason = "sample_missing"; return result; }
    const uint32_t age = history.age(*series, index);
    if (age == UINT32_MAX) { result.reason = "time_unknown"; return result; }
    const uint32_t capture = history.stamps[index].uptime;
    const uint32_t measured = capture - age;
    if (age >= founderAutomation::InputMaxAgeMs ||
        (n != end - width && (measured == previous || uint32_t(measured - previous) > MaxCaptureGapMs))) {
      result.reason = "sample_gap";
      return result;
    }
    previous = measured;
    result.captureUptime = capture;
    result.sampleAge = age;
  }
  result.hasCapture = true;
  if (at - previous > MaxCaptureGapMs) { result.reason = "too_old"; return result; }
  result.value = history.trailingMedian(*series, width, end);
  result.available = isfinite(result.value);
  result.reason = result.available ? "available" : "sample_gap";
  return result;
}

static MeasuredWindow fitWindow(const Series& series, unsigned end, unsigned minutes, WindowMetric metric) {
  MeasuredWindow result;
  const uint32_t duration = minutes * 60000U;
  double sumX = 0, sumY = 0, sumXX = 0, sumXY = 0, lastValue = 0;
  double area = 0, newerValue = 0;
  for (unsigned n = end; n > 0; --n) {
    const unsigned index = history.position(n - 1);
    const float value = series.values[index];
    const uint32_t age = history.age(series, index);
    if (!isfinite(value) || age == UINT32_MAX) {
      result.reason = isfinite(value) ? "time_unknown" : "sample_missing";
      return result;
    }
    if (metric == WindowMetric::Mean && age >= founderAutomation::InputMaxAgeMs) {
      result.reason = "too_old";
      return result;
    }
    const uint32_t stamp = history.stamps[index].uptime - age;
    if (!result.samples) {
      result.lastSample = stamp;
      lastValue = value;
    } else {
      const auto gap = uint32_t(result.firstSample - stamp);
      const auto captureGap = history.stamps[history.position(n)].uptime - history.stamps[index].uptime;
      if (!gap || gap > MaxCaptureGapMs || captureGap > MaxCaptureGapMs) {
        result.reason = "sample_gap";
        return result;
      }
      if (metric == WindowMetric::Mean) {
        // Clip the oldest segment at the requested window boundary.
        const uint32_t remaining = duration - (result.lastSample - result.firstSample);
        const uint32_t included = gap < remaining ? gap : remaining;
        const double oldestValue = newerValue + (double(value) - newerValue) * included / gap;
        area += (newerValue + oldestValue) * 0.5 * included;
      }
    }
    newerValue = value;
    result.firstSample = stamp;
    ++result.samples;
    const uint32_t span = result.lastSample - stamp;
    if (metric == WindowMetric::Slope) {
      const double x = -double(span) / 60000.0, y = double(value) - lastValue;
      sumX += x;
      sumY += y;
      sumXX += x * x;
      sumXY += x * y;
    }
    if (span >= duration) {
      if (result.samples >= 3) {
        const double count = result.samples;
        result.value = metric == WindowMetric::Mean ? area / duration
            : (sumXY - sumX * sumY / count) / (sumXX - sumX * sumX / count);
        result.reason = "available";
      }
      return result;
    }
  }
  return result;
}

MeasuredWindow measuredWindow(const char* source, const char* signal, uint32_t at, unsigned minutes, WindowMetric metric) {
  MeasuredWindow missing;
  if (minutes != 1 && minutes != 5 && minutes != 15) return missing;
  const unsigned end = captureCountAt(at);
  if (!end) return missing;
  const auto* series = sensorSeries(source, signal);
  if (!series) { missing.reason = "source_missing"; return missing; }
  const auto index = history.position(end - 1);
  const uint32_t lag = at - history.stamps[index].uptime;
  if (lag > MaxCaptureGapMs) { missing.reason = "too_old"; return missing; }
  const auto age = history.age(*series, index);
  if (age != UINT32_MAX && age > MaxCaptureGapMs - lag) { missing.reason = "too_old"; return missing; }
  for (unsigned i = 0; i < cachedWindows; ++i) {
    const auto& entry = windowCache[i];
    if (entry.series == series && entry.end == end && entry.minutes == minutes && entry.metric == metric) return entry.result;
  }
  auto& entry = windowCache[nextWindow];
  entry.series = series;
  entry.end = end;
  entry.minutes = minutes;
  entry.metric = metric;
  entry.result = fitWindow(*series, end, minutes, metric);
  constexpr unsigned size = sizeof(windowCache) / sizeof(windowCache[0]);
  nextWindow = (nextWindow + 1) % size;
  if (cachedWindows < size) ++cachedWindows;
  return entry.result;
}

// Score the previous five-minute fit at the current capture before
// considering a new one. Neither fit can read beyond its own origin.
// Return the first failed check. Only a null reason authorizes a comparison.
static const char* qualifyTemperature(const Series& series, unsigned end, double& projected) {
  constexpr unsigned steps = ShortEstimateMs / IntervalMs;
  if (end < 2 * steps) return "warmup";
  uint32_t previous = 0, origin = 0;
  for (unsigned n = end - 2 * steps; n < end; ++n) {
    const auto index = history.position(n);
    const auto age = history.age(series, index);
    const auto measured = history.stamps[index].uptime - age;
    if (age >= founderAutomation::InputMaxAgeMs ||
        !(series.values[index] >= -40 && series.values[index] <= 85)) return "input_quality";
    if (n > end - 2 * steps && (measured - previous < IntervalMs - 5000 ||
                                measured - previous > IntervalMs + 5000)) return "spacing";
    if (n == end - 1 - steps) origin = measured;
    previous = measured;
  }
  // Both the physical observation spacing and the forecast target matter.
  // The fit projects from the previous capture even when its reading was old.
  const auto withinHorizon = [](uint32_t elapsed) {
    return elapsed >= ShortEstimateMs - 5000 && elapsed <= ShortEstimateMs + 5000;
  };
  const uint32_t capture = history.stamps[history.position(end - 1 - steps)].uptime;
  if (!withinHorizon(previous - origin) || !withinHorizon(previous - capture)) return "horizon";
  const auto fit = [&](unsigned until) {
    return history.temperatureEstimate(series, history.summarize(series, ShortEstimateMs, until), until);
  };
  const double actual = series.values[history.position(end - 1)];
  const double persisted = series.values[history.position(end - 1 - steps)];
  const double error = fabs(fit(end - steps) - actual);
  if (!isfinite(error)) return "prior_fit";
  if (!(error <= 0.25 && error <= fabs(persisted - actual))) return "prior_error";
  projected = fit(end);
  if (!isfinite(projected)) return "current_fit";
  return projected >= -40 && projected <= 85 ? nullptr : "range";
}

void appendAutomationReplay(JsonObject output, const founderAutomation::Config& config,
                            bool analog, unsigned minutes, const founderAutomation::Condition& condition,
                            unsigned rulePriority, bool temperaturePreview) {
  const auto* policy = rulePriority && rulePriority <= config.count ? config.rules[rulePriority - 1].sourcePolicy.get() : nullptr;
  if (policy) {
    auto selection = output["source_policy"].to<JsonObject>();
    selection["priority"] = rulePriority;
    selection["signal"] = founderAutomation::quantityName(config.rules[rulePriority - 1].signal);
    selection["quorum"] = policy->quorum;
    selection["max_spread"] = policy->maxSpread;
    auto sources = selection["sources"].to<JsonArray>();
    for (unsigned i = 0; i < policy->count; ++i) sources.add(static_cast<const char*>(policy->sources[i]));
  }
  output["minutes"] = minutes;
  output["interval_s"] = IntervalMs / 1000;
  auto frames = output["frames"].to<JsonArray>();
  JsonObject comparison;
  JsonArray compared;
  bool qualified = false, rolledBack = false;
  const char* reason = "no_history";
  if (temperaturePreview) {
    comparison = output["temperature_preview"].to<JsonObject>();
    comparison["ahead_s"] = ShortEstimateMs / 1000;
    comparison["rollback_index"] = nullptr;
    compared = comparison["percent"].to<JsonArray>();
  }
  if (!history.count) {
    if (temperaturePreview) comparison["reason"] = reason;
    return;
  }

  struct InputSeries {
    uint8_t slot;
    uint8_t signal;
  };
  static_assert(MaxSeries <= UINT8_MAX, "Replay series index must fit in a byte");
  InputSeries inputs[founderAutomation::MaxRules * founderAutomation::MaxPolicySources];
  unsigned count = 0;
  for (unsigned i = 0; i < config.count; ++i) {
    const auto& rule = config.rules[i];
    const auto add = [&](const char* source) {
      const auto* series = sensorSeries(source, founderAutomation::quantityName(rule.signal));
      if (!series) return;
      const auto slot = uint8_t(series - history.series);
      for (unsigned j = 0; j < count; ++j)
        if (inputs[j].slot == slot && inputs[j].signal == rule.signal) return;
      inputs[count++] = {slot, rule.signal};
    };
    if (rule.sourcePolicy) {
      for (unsigned n = 0; n < rule.sourcePolicy->count; ++n) add(rule.sourcePolicy->sources[n]);
    } else add(rule.source);
  }
  founderAutomation::State simulation{};
  const uint32_t latest = history.stamps[history.position(history.count - 1)].uptime;
  uint32_t previous = 0;
  for (unsigned n = 0; n < history.count; ++n) {
    const unsigned index = history.position(n);
    const auto stamp = history.stamps[index];
    if (uint32_t(latest - stamp.uptime) > minutes * 60000U) continue;
    if (frames.size() && uint32_t(stamp.uptime - previous) > 2 * IntervalMs) simulation = {};
    previous = stamp.uptime;
    const auto read = [&](unsigned signal, const char* source) -> founderAutomation::Reading {
      for (unsigned i = 0; i < count; ++i) {
        const auto& input = inputs[i];
        const auto& series = history.series[input.slot];
        if (input.signal != signal || strcmp(series.source, source)) continue;
        if (isfinite(series.values[index])) {
          const auto age = history.age(series, index);
          return {series.values[index], true, age == UINT32_MAX ? 0 : age, age != UINT32_MAX};
        }
        break;
      }
      return {};
    };
    auto result = founderAutomation::evaluate(config, simulation, stamp.uptime, analog, read);
    const auto localTime = (config.condition.count || condition.count)
        ? founderAutomation::conditionTimeAt(stamp.epoch) : founderAutomation::ConditionTime{};
    founderAutomation::applyConfiguredCondition(config, result, localTime);
    auto frame = frames.add<JsonObject>();
    frame["uptime_ms"] = stamp.uptime;
    if (stamp.epoch) frame["epoch_s"] = stamp.epoch;
    else frame["epoch_s"] = nullptr;
    frame["demand_percent"] = result.percent;
    frame["winning_rule"] = result.winner;
    frame["missing_mask"] = result.missingMask;
    if (temperaturePreview) {
      double predicted = NAN;
      if (!rolledBack) reason = count == 1
          ? qualifyTemperature(history.series[inputs[0].slot], n + 1, predicted) : "no_source";
      if (reason) {
        if (qualified && !rolledBack) {
          rolledBack = true;
          comparison["rollback_index"] = compared.size();
        }
        compared.add(nullptr);
      } else {
        qualified = true;
        unsigned demand = result.percent;
        // The single linear rule can still report ordinary demand while
        // its limit delay is running. Never increase it during that delay.
        const auto canIncrease = [](const founderAutomation::Decision& decision) {
          const int pending = decision.rules[0].pending;
          return !decision.warnings && !decision.missingMask && pending != -2 && pending != 2;
        };
        if (demand && demand < 100 && canIncrease(result)) {
          // Evaluate on an independent state. Do not override limits,
          // start demand from zero or feed projections into later steps.
          auto projected = simulation;
          const auto candidate = founderAutomation::evaluate(config, projected, stamp.uptime, true,
              [predicted](unsigned, const char*) { return founderAutomation::Reading(predicted, true, 0); });
          if (canIncrease(candidate) && candidate.percent > demand)
            demand = std::min(demand + 5, unsigned(candidate.percent));
        }
        compared.add(demand);
      }
    }
    if (policy) {
      const auto& reading = result.rules[rulePriority - 1];
      auto selection = frame["source_selection"].to<JsonArray>();
      if (reading.selected >= 0) selection.add(reading.selected);
      else selection.add(nullptr);
      selection.add(reading.selectionReason);
      selection.add(reading.primaryQuality);
    }
    if (result.conditionEvaluated) frame["configured_condition_result"] = founderAutomation::conditionLabel(result.conditionResult);
    if (condition.count) {
      const auto truth = founderAutomation::evaluateCondition(condition, config, result, localTime);
      frame["condition_result"] = founderAutomation::conditionLabel(truth);
      if (truth == founderAutomation::ConditionResult::Unknown) frame["gated_demand_percent"] = nullptr;
      else frame["gated_demand_percent"] = truth == founderAutomation::ConditionResult::True ? result.percent : 0;
    }
  }
  if (temperaturePreview && reason) comparison["reason"] = reason;
}

static const char* metricUnit(unsigned metric) {
  if (founderAutomation::isPhysicalQuantity(metric)) return founderAutomation::quantityUnit(metric);
  if (isOutputMetric(metric)) return "%";
  return founderVirtualSensors::quantityInfo(static_cast<Quantity>(metric - FirstVirtualMetric)).unit;
}

template<unsigned Count, uint32_t Interval>
static double appendCalendarPeriod(JsonObject report, const BucketRecorder<Count, Interval>& tier,
                                   const BucketSeries<Count>& selected, uint32_t start, uint32_t end, Stamp now) {
  const auto stats = tier.summarizeCalendar(selected, start, end, now);
  const auto expected = (end - start) / (IntervalMs / 1000);
  report["start_epoch_s"] = start;
  report["end_epoch_s"] = end;
  report["samples_expected"] = expected;
  report["samples_valid"] = stats.valid;
  report["buckets_expected"] = (end - start) / (Interval / 1000);
  report["buckets_retained"] = stats.bucketsRetained;
  report["buckets_used"] = stats.buckets;
  if (Interval == WeeklyIntervalMs && selected.metric == SIGNAL_LIGHT_LUX) {
    const auto sampledSeconds = stats.valid * (IntervalMs / 1000);
    report["light_sampled_s"] = sampledSeconds;
    if (expected && stats.valid <= expected && stats.valid * 4 >= expected * 3 &&
        stats.minimum >= 0 && isfinite(stats.mean)) {
      report["light_sampled_lux_hours"] = stats.mean * sampledSeconds / 3600.0;
    } else {
      report["light_sampled_lux_hours"] = nullptr;
    }
  }
  if (stats.valid && stats.valid * 2 >= expected) {
    report["minimum"] = stats.minimum;
    report["maximum"] = stats.maximum;
    report["mean"] = stats.mean;
    return stats.mean;
  }
  report["minimum"] = nullptr;
  report["maximum"] = nullptr;
  report["mean"] = nullptr;
  return NAN;
}

static bool localMidnight(Stamp& now, tm& midnight) {
  now.uptime = millis();
  now.epoch = getEpochSeconds();
  if (!isTimeSynced() || !now.epoch) return false;
  const time_t epoch = now.epoch;
#ifdef _WIN32
  if (localtime_s(&midnight, &epoch)) return false;
#else
  if (!localtime_r(&epoch, &midnight)) return false;
#endif
  midnight.tm_hour = midnight.tm_min = midnight.tm_sec = 0;
  return true;
}

static time_t shiftMidnight(tm& midnight, int days) {
  midnight.tm_mday += days;
  midnight.tm_isdst = -1;
  return mktime(&midnight);
}

template<unsigned Count, uint32_t Interval>
static void appendYesterday(JsonObject report, const BucketRecorder<Count, Interval>& tier,
                            const BucketSeries<Count>& selected) {
  Stamp now;
  tm midnight{};
  if (!localMidnight(now, midnight)) return;
  const time_t end = shiftMidnight(midnight, 0);
  const time_t start = shiftMidnight(midnight, -1);
  if (start <= 0 || start >= end || end > time_t(now.epoch)) return;

  const double yesterdayMean = appendCalendarPeriod(report, tier, selected, start, end, now);
  const time_t before = shiftMidnight(midnight, -1);
  report["mean_delta"] = nullptr;
  if (before <= 0 || before >= start) {
    report["previous_day"] = nullptr;
    return;
  }
  const double previousMean = appendCalendarPeriod(
      report["previous_day"].to<JsonObject>(), tier, selected, before, start, now);
  if (isfinite(yesterdayMean) && isfinite(previousMean)) {
    report["mean_delta"] = yesterdayMean - previousMean;
  }
}

template<unsigned Count, uint32_t Interval>
static void appendLastWeek(JsonObject report, const BucketRecorder<Count, Interval>& tier,
                           const BucketSeries<Count>& selected) {
  Stamp now;
  tm midnight{};
  if (!localMidnight(now, midnight)) return;
  const int daysSinceMonday = (midnight.tm_wday + 6) % 7;
  const time_t end = shiftMidnight(midnight, -daysSinceMonday);
  const time_t start = shiftMidnight(midnight, -7);
  if (start <= 0 || start >= end || end > time_t(now.epoch)) return;
  appendCalendarPeriod(report, tier, selected, start, end, now);
}

template<unsigned Count, uint32_t Interval>
static void appendLastMonth(JsonObject report, const BucketRecorder<Count, Interval>& tier,
                            const BucketSeries<Count>& selected) {
  Stamp now;
  tm midnight{};
  if (!localMidnight(now, midnight)) return;
  midnight.tm_mday = 1;
  const time_t end = shiftMidnight(midnight, 0);
  --midnight.tm_mon;
  const time_t start = shiftMidnight(midnight, 0);
  if (start <= 0 || start >= end || end > time_t(now.epoch)) return;
  appendCalendarPeriod(report, tier, selected, start, end, now);
}

// Compare only completed intervals one or more whole UTC days before the current interval.
template<unsigned Count, uint32_t Interval>
static void appendTemperatureReference(JsonObject report, const BucketRecorder<Count, Interval>& tier,
                                       const BucketSeries<Count>& selected, Stamp now) {
  constexpr unsigned bucketsPerDay = 86400000U / Interval;
  constexpr unsigned availableDays = (Count - 1) / bucketsPerDay;
  constexpr unsigned minimumSamples = (Interval / IntervalMs) * 4 / 5;
  constexpr unsigned minimumDays = 3;
  report["days_expected"] = availableDays;
  report["days_required"] = minimumDays;
  report["samples_required_per_day"] = minimumSamples;
  report["qualified_days"] = 0;
  report["coverage_score"] = 0;
  report["reference_c"] = nullptr;
  report["reason"] = "clock_unavailable";
  if (!now.epoch || !tier.count) return;
  const auto& current = tier.stamps[tier.position(tier.count - 1)];
  const uint32_t age = now.uptime - current.time.uptime;
  if (age >= Interval || now.epoch <= age / 1000U || !current.timeConsistent) return;
  const uint32_t anchor = current.time.epoch;
  const auto aligned = [](uint32_t a, uint32_t b) { return (a > b ? a - b : b - a) <= 1; };
  if (!aligned(anchor, now.epoch - age / 1000U)) return;
  report["interval_start_epoch_s"] = anchor;
  unsigned days = 0;
  double total = 0;
  for (unsigned day = 1; day <= availableDays; ++day) {
    const unsigned distance = day * bucketsPerDay;
    if (distance >= tier.count || anchor <= day * 86400U) break;
    const unsigned pos = tier.position(tier.count - 1 - distance);
    const auto& stamp = tier.stamps[pos];
    const auto& values = selected.bucketAt(pos);
    if (!stamp.timeConsistent || !aligned(stamp.time.epoch, anchor - day * 86400U) ||
        values.valid < minimumSamples || values.valid > stamp.captures || !isfinite(values.mean)) continue;
    total += values.mean;
    ++days;
  }
  report["qualified_days"] = days;
  report["coverage_score"] = double(days) / availableDays;
  report["reason"] = days >= minimumDays ? "available" : "insufficient_days";
  if (days >= minimumDays) report["reference_c"] = total / days;
}

template<unsigned Count, uint32_t Interval>
static int bucketHistoryJson(const BucketRecorder<Count, Interval>* tier,
                             const String& source, const String& signal, String& output,
                             const char* unavailableError) {
  const bool catalog = !source.length() && !signal.length();
  if (!catalog && (!source.length() || source.length() >= sizeof(Series::source) ||
                   !signal.length() || signal.length() > 64)) {
    output = R"({"error":"INVALID_HISTORY_SELECTION"})";
    return 400;
  }
  JsonDocument meta;
  meta["available"] = tier != nullptr;
  meta["volatile"] = true;
  meta["interval_s"] = Interval / 1000;
  meta["capacity"] = Count;
  meta["max_series"] = MaxSeries;
  meta["omitted_samples"] = tier ? tier->omitted : 0;
  const BucketSeries<Count>* selected = nullptr;
  if (catalog) {
    size_t estimate = measureJson(meta) + 16;
    if (tier) {
      for (const auto& entry : tier->series) {
        if (entry.used) estimate += 52 + strlen(entry.source) + strlen(metricName(entry.metric)) + strlen(metricUnit(entry.metric));
      }
    }
    HistoryResponse out(output, estimate, BucketResponseMaxBytes);
    out.object(meta, true);
    out += ",\"series\":[";
    JsonDocument row;
    bool comma = false;
    if (tier) {
      for (const auto& entry : tier->series) {
        if (!entry.used || !out.ok()) continue;
        if (comma) out += ',';
        comma = true;
        row["source"] = static_cast<const char*>(entry.source);
        row["signal"] = metricName(entry.metric);
        row["unit"] = metricUnit(entry.metric);
        row["kind"] = isOutputMetric(entry.metric) ? "output" : "sensor";
        out.object(row, false);
      }
    }
    out += "]}";
    return historyResult(out, output);
  }
  if (tier) {
    for (const auto& entry : tier->series) {
      if (entry.used && source == entry.source && signal == metricName(entry.metric)) {
        selected = &entry;
        break;
      }
    }
    if (!selected) {
      output = R"({"error":"HISTORY_SERIES_NOT_FOUND"})";
      return 404;
    }
    meta["source"] = selected->source;
    meta["signal"] = metricName(selected->metric);
    meta["unit"] = metricUnit(selected->metric);
    constexpr unsigned SummaryHours = Interval == DailyIntervalMs ? 6 : Interval == WeeklyIntervalMs ? 24 : 168;
    constexpr unsigned SummaryBuckets = SummaryHours * 3600000U / Interval;
    const auto stats = tier->summarizeCompleted(*selected, SummaryBuckets);
    auto summary = meta["summary"].to<JsonObject>();
    summary["window_hours"] = SummaryHours;
    summary["buckets_available"] = stats.buckets;
    summary["buckets_expected"] = SummaryBuckets;
    summary["captures"] = stats.captures;
    summary["valid"] = stats.valid;
    summary["complete_window"] = stats.buckets == SummaryBuckets;
    constexpr unsigned ExpectedSamples = SummaryHours * 3600000U / IntervalMs;
    constexpr unsigned MinimumValidSamples = ExpectedSamples / 2;
    summary["samples_expected"] = ExpectedSamples;
    summary["samples_required"] = MinimumValidSamples;
    if (stats.buckets == SummaryBuckets && stats.valid >= MinimumValidSamples) {
      summary["minimum"] = stats.minimum;
      summary["maximum"] = stats.maximum;
      summary["mean"] = stats.mean;
    } else {
      summary["minimum"] = nullptr;
      summary["maximum"] = nullptr;
      summary["mean"] = nullptr;
    }
    if (Interval == WeeklyIntervalMs) {
      if (selected->metric == SIGNAL_CLIMATE_TEMPERATURE_C) {
        Stamp now;
        now.uptime = millis();
        now.epoch = isTimeSynced() ? getEpochSeconds() : 0;
        appendTemperatureReference(meta["temperature_reference"].to<JsonObject>(), *tier, *selected, now);
      }
      auto yesterday = meta["calendar_yesterday"].to<JsonObject>();
      appendYesterday(yesterday, *tier, *selected);
      if (!yesterday.size()) meta["calendar_yesterday"] = nullptr;
    } else if (Interval == MonthlyIntervalMs) {
      auto week = meta["calendar_last_week"].to<JsonObject>();
      appendLastWeek(week, *tier, *selected);
      if (!week.size()) meta["calendar_last_week"] = nullptr;
      auto month = meta["calendar_last_month"].to<JsonObject>();
      appendLastMonth(month, *tier, *selected);
      if (!month.size()) meta["calendar_last_month"] = nullptr;
    }
  } else {
    output = unavailableError;
    return 503;
  }
  const size_t headerSize = measureJson(meta);
  size_t estimate = headerSize + 1;
  if (selected) {
    // The occupied physical slots are contiguous until the ring fills.
    const auto gaps = std::count(selected->validCounts, selected->validCounts + tier->count, uint8_t(0));
    // Three null statistics fit in 139 bytes including the comma, even with full-width timestamps.
    estimate += 16 + gaps * 139 + (tier->count - gaps) * 176;
  }
  HistoryResponse out(output, estimate, BucketResponseMaxBytes);
  out.object(meta, selected != nullptr);
  if (selected) {
    out += ",\"buckets\":[";
    for (unsigned n = 0; n < tier->count && out.ok(); ++n) {
      if (n) out += ',';
      const unsigned position = tier->position(n);
      const auto& stamp = tier->stamps[position];
      const auto& values = selected->bucketAt(position);
      out += "{\"uptime_ms\":";
      out += stamp.time.uptime;
      out += ",\"epoch_s\":";
      if (stamp.time.epoch) {
        out += stamp.time.epoch;
      } else {
        out += "null";
      }
      out += ",\"time_consistent\":";
      out += stamp.timeConsistent ? "true" : "false";
      out += ",\"captures\":";
      out += uint32_t(stamp.captures);
      out += ",\"valid\":";
      out += uint32_t(values.valid);
      out += ",\"minimum\":";
      out.sample(values.valid ? values.minimum : NAN);
      out += ",\"maximum\":";
      out.sample(values.valid ? values.maximum : NAN);
      out += ",\"mean\":";
      out.sample(values.valid ? values.mean : NAN);
      out += '}';
    }
    out += "]}";
  }
  return historyResult(out, output);
}

int dailyJson(const String& source, const String& signal, String& output) {
  return bucketHistoryJson(daily, source, signal, output, R"({"error":"DAILY_HISTORY_UNAVAILABLE"})");
}

int weeklyJson(const String& source, const String& signal, String& output) {
  return bucketHistoryJson(weekly, source, signal, output, R"({"error":"WEEKLY_HISTORY_UNAVAILABLE"})");
}

int monthlyJson(const String& source, const String& signal, String& output) {
  return bucketHistoryJson(monthly, source, signal, output, R"({"error":"MONTHLY_HISTORY_UNAVAILABLE"})");
}

static bool parseBound(const String& text, double& bound) {
  if (!text.length() || text.length() > 24) return false;
  const char* start = text.c_str();
  for (unsigned n = 0; n < text.length(); ++n) {
    const char c = start[n];
    if (!(c >= '0' && c <= '9') && c != '+' && c != '-' && c != '.' && c != 'e' && c != 'E') {
      return false;
    }
  }
  char* end = nullptr;
  bound = strtod(start, &end);
  return end != start && !*end && isfinite(bound);
}

int summaryJson(const String& source, const String& signal, const String& minutes, const String& lower,
                const String& upper, String& output, const String& lightThreshold,
                const String& spikeDelta, const String& filterSamples, const char* cubeId, const char* bootSession) {
  const bool withTarget = lower.length() || upper.length();
  double low = 0, high = 0;
  double threshold = 0;
  double minimumDelta = 0;
  const bool withSpikes = spikeDelta.length() != 0;
  const bool validSpikeDelta = !withSpikes || (parseBound(spikeDelta, minimumDelta) && minimumDelta > 0);
  const bool withLightThreshold = lightThreshold.length() != 0;
  const bool validLightThreshold = !withLightThreshold ||
      (signal == "light.lux" && parseBound(lightThreshold, threshold) && threshold >= 0);
  const bool validTarget = !withTarget || (parseBound(lower, low) && parseBound(upper, high) && low <= high);
  const unsigned window = minutes == "1" ? 1 : minutes == "5" ? 5 : minutes == "15" ? 15
                        : minutes == "30" ? 30 : minutes == "60" ? 60 : 0;
  const unsigned filterWidth = filterSamples == "3" ? 3 : filterSamples == "5" ? 5 : 0;
  if ((filterSamples.length() && !filterWidth) || !window || !validTarget || !validLightThreshold || !validSpikeDelta ||
      !source.length() || source.length() >= sizeof(Series::source) ||
      !signal.length() || signal.length() > 64) {
    output = "{\"error\":\"INVALID_HISTORY_SELECTION\"}";
    return 400;
  }
  const Series* selected = nullptr;
  for (const auto& candidate : history.series) {
    if (candidate.used && source == candidate.source && signal == metricName(candidate.metric)) {
      selected = &candidate;
      break;
    }
  }
  if (!selected) {
    output = "{\"error\":\"HISTORY_SERIES_NOT_FOUND\"}";
    return 404;
  }
  if (withSpikes && isOutputMetric(selected->metric)) {
    output = "{\"error\":\"INVALID_HISTORY_SELECTION\"}";
    return 400;
  }
  const uint32_t windowMs = window * 60000U;
  const auto stats = history.summarize(*selected, windowMs);
  JsonDocument report;
  if (cubeId && bootSession) {
    report["capture"]["cube_id"] = cubeId;
    report["capture"]["boot_session_id"] = bootSession;
  }
  report["source"] = selected->source;
  report["signal"] = metricName(selected->metric);
  report["unit"] = metricUnit(selected->metric);
  report["window_min"] = window;
  report["samples_valid"] = stats.valid;
  report["samples_expected"] = stats.expected;
  report["complete_window"] = stats.completeWindow;
  report["latest_uptime_ms"] = history.last;
  const bool current = uint32_t(millis() - history.last) < 2 * IntervalMs;
  report["current"] = current;
  const auto add = [&](const char* field, double value) {
    if (current && isfinite(value)) {
      report[field] = value;
    } else {
      report[field] = nullptr;
    }
  };
  if (filterWidth) {
    const float raw = selected->values[history.current];
    const float filtered = history.trailingMedian(*selected, filterWidth);
    auto filter = report["trailing_filter"].to<JsonObject>();
    filter["samples"] = filterWidth;
    if (current && isfinite(raw)) filter["raw"] = raw; else filter["raw"] = nullptr;
    if (current && isfinite(filtered)) filter["median"] = filtered; else filter["median"] = nullptr;
  }
  add("minimum", stats.minimum);
  add("maximum", stats.maximum);
  add("mean", stats.mean);
  add("median", stats.median);
  add("standard_deviation", stats.standardDeviation);
  add("change", stats.change);
  add("rate_per_minute", stats.ratePerMinute);
  add("trend_per_minute", stats.trendPerMinute);
  add("change_span_s", stats.changeSpanMs ? stats.changeSpanMs / 1000.0 : NAN);
  if (selected->metric == SIGNAL_CLIMATE_TEMPERATURE_C && windowMs == ShortEstimateMs) {
    auto estimate = report["temperature_estimate"].to<JsonObject>();
    estimate["ahead_s"] = ShortEstimateMs / 1000;
    const double value = current ? history.temperatureEstimate(*selected, stats) : NAN;
    if (isfinite(value)) estimate["value"] = value;
    else estimate["value"] = nullptr;
  }
  if (withSpikes) {
    const auto spikes = current ? history.spikes(*selected, windowMs, minimumDelta) : SpikeSummary{};
    auto detail = report["spikes"].to<JsonObject>();
    detail["minimum_delta"] = minimumDelta;
    detail["checked"] = spikes.checked;
    detail["count"] = spikes.count;
    if (spikes.count) {
      auto latest = detail["latest"].to<JsonObject>();
      latest["uptime_ms"] = spikes.latestUptime;
      latest["value"] = spikes.latestValue;
      latest["baseline"] = spikes.latestBaseline;
    } else {
      detail["latest"] = nullptr;
    }
  }
  const bool light = selected->metric == SIGNAL_LIGHT_LUX;
  const double dwellLow = withTarget ? low : threshold;
  const double dwellHigh = withTarget ? high : INFINITY;
  const auto dwell = current && (withTarget || light)
      ? history.dwell(*selected, windowMs, dwellLow, dwellHigh) : RangeDwell{};
  if (light) {
    auto exposure = report["light_exposure"].to<JsonObject>();
    const float latestLux = selected->values[history.current];
    if (current && isfinite(latestLux) && latestLux >= 0) exposure["latest_lux"] = latestLux;
    else exposure["latest_lux"] = nullptr;
    exposure["observed_s"] = dwell.observedMs / 1000.0;
    exposure["unknown_s"] = (windowMs - dwell.observedMs) / 1000.0;
    if (withLightThreshold) {
      const auto lightDwell = current && withTarget
          ? history.dwell(*selected, windowMs, threshold, INFINITY) : dwell;
      const double above = fmin(lightDwell.insideMs, lightDwell.observedMs);
      exposure["threshold_lux"] = threshold;
      exposure["at_or_above_s"] = above / 1000.0;
      exposure["below_s"] = (lightDwell.observedMs - above) / 1000.0;
      const auto transitions = current ? history.lightTransitions(*selected, windowMs, threshold)
                                       : LightTransitions{};
      auto changes = exposure["transitions"].to<JsonObject>();
      changes["checked"] = transitions.checked;
      changes["count"] = transitions.count;
      if (transitions.count) {
        auto latest = changes["latest"].to<JsonObject>();
        latest["uptime_ms"] = transitions.latestUptime;
        latest["before_lux"] = transitions.latestBefore;
        latest["after_lux"] = transitions.latestAfter;
        latest["direction"] = transitions.latestAfter > transitions.latestBefore ? "rising" : "falling";
      }
    }
    if (dwell.observedMs >= windowMs / 2) {
      exposure["lux_hours"] = dwell.valueMs / 3600000.0;
    } else {
      exposure["lux_hours"] = nullptr;
    }
  }
  if (withTarget) {
    const double inside = fmin(dwell.insideMs, dwell.observedMs);
    auto target = report["target"].to<JsonObject>();
    target["lower"] = low;
    target["upper"] = high;
    target["inside_s"] = inside / 1000.0;
    target["outside_s"] = (dwell.observedMs - inside) / 1000.0;
    target["unknown_s"] = (windowMs - dwell.observedMs) / 1000.0;
  }
  output = "";
  if (report.overflowed() || !output.reserve(measureJson(report)) ||
      !founderJson::appendObject(output, report)) {
    output = HistoryMemoryError;
    return 503;
  }
  return 200;
}

int pidPreviewJson(const String& body, String& output, const char* cube, const char* boot) {
  JsonDocument request;
  const auto reject = [&]() {
    output = R"({"error":"PID_PARAMETERS"})";
    return 400;
  };
  if (body.length() > MaxPidRequestBytes || !founderJson::readStrictObject(body, request, 2) ||
      request.size() != 13) return reject();
  const auto q = request.as<JsonObjectConst>();
  for (const char* key : {"source", "signal", "direction"}) {
    const auto value = q[key].as<JsonString>();
    if (!value || !value.size() || value.size() > 64 || strlen(value.c_str()) != value.size()) return reject();
  }
  for (const char* key : {"kp", "ki", "kd", "filter_s", "min_percent", "max_percent", "rate_pct_s",
                          "initial_percent", "target"}) {
    if (!q[key].is<double>()) return reject();
  }
  const founderAutomation::PidParameters p{q["kp"], q["ki"], q["kd"], q["filter_s"],
      q["min_percent"], q["max_percent"], q["rate_pct_s"], q["direction"] == "lower"};
  const double target = q["target"], initial = q["initial_percent"];
  const unsigned minutes = q["minutes"];
  if (!p.valid() || (!p.lower && q["direction"] != "raise") || !(fabs(target) <= 1e6) ||
      !(initial >= p.minimum && initial <= p.maximum) || !q["minutes"].is<unsigned>() ||
      !minutes || minutes > 60) return reject();
  const auto* series = sensorSeries(q["source"], q["signal"]);
  if (!series || !history.count) {
    output = R"({"error":"HISTORY_SERIES_NOT_FOUND"})";
    return 404;
  }
  const uint32_t end = history.stamps[history.current].uptime;
  founderAutomation::PidPreview pid(p);
  JsonDocument report;
  report["simulation"] = true;
  report["cube_id"] = cube;
  report["boot_session_id"] = boot;
  report["source"] = series->source;
  report["signal"] = metricName(series->metric);
  auto ticks = report["uptimes_ms"].to<JsonArray>();
  auto values = report["percent"].to<JsonArray>();
  uint32_t previous = 0, lastTick = 0;
  bool connected = false;
  unsigned gaps = 0, tracked = 0, limited = 0;
  for (unsigned i = 0; i < history.count; ++i) {
    const auto slot = history.position(i);
    const uint32_t tick = history.stamps[slot].uptime;
    if (end - tick > minutes * 60000U) continue;
    const auto age = history.age(*series, slot);
    const auto measured = tick - age;
    const uint32_t span = measured - previous;
    ticks.add(tick);
    founderAutomation::PidResult point{};
    if (age <= IntervalMs && (!connected || (tick - lastTick <= MaxCaptureGapMs && span && span <= MaxCaptureGapMs)))
      point = pid.step(series->values[slot], target, connected ? span / 1000.0 : 1.0, initial);
    if (!point.available) {
      pid.reset();
      connected = false;
      ++gaps;
      values.add(nullptr);
      continue;
    }
    previous = measured;
    lastTick = tick;
    connected = true;
    tracked += point.tracked;
    limited += point.limited;
    values.add(point.percent);
  }
  report["gaps"] = gaps;
  report["tracked"] = tracked;
  report["limited"] = limited;
  if (founderJson::writeBoundedObject(output, report, 8192)) return 200;
  output = HistoryMemoryError;
  return 503;
}

int recipeJson(const String& body, String& output, const char* cube, const char* boot) {
  JsonDocument request;
  auto recipe = std::unique_ptr<Recipe>(new (std::nothrow) Recipe);
  if (!recipe) { output = HistoryMemoryError; return 503; }
  const auto lookup = [](const char* source, const char* signal, const char*& unit) -> const Series* {
    for (const auto& row : history.series) {
      if (row.used && !strcmp(source, row.source) && !strcmp(signal, metricName(row.metric))) {
        unit = metricUnit(row.metric);
        return &row;
      }
    }
    return nullptr;
  };
  if (body.length() > MaxRecipeRequestBytes || !founderJson::readStrictObject(body, request, 18) ||
      !recipe->compile(request.as<JsonObjectConst>(), lookup)) {
    output = R"({"error":"INVALID_RECIPE"})";
    return 400;
  }
  JsonDocument report;
  report["schema"] = 1;
  report["signal"] = request["result"];
  report["unit"] = recipe->unit();
  report["capture"]["cube_id"] = cube;
  report["capture"]["boot_session_id"] = boot;
  auto ticks = report["uptimes_ms"].to<JsonArray>();
  auto values = report["values"].to<JsonArray>();
  for (unsigned i = 0; i < history.count; ++i) {
    const auto position = history.position(i);
    const auto uptime = history.stamps[position].uptime;
    double value;
    if (const char* error = recipe->sample(history, i, value)) {
      report.clear();
      report["error"] = error;
      report["uptime_ms"] = uptime;
      if (founderJson::writeBoundedObject(output, report, 256)) return 400;
      output = HistoryMemoryError;
      return 503;
    }
    ticks.add(uptime);
    if (isfinite(value)) values.add(value);
    else values.add(nullptr);
  }
  if (founderJson::writeBoundedObject(output, report, 8192)) return 200;
  output = HistoryMemoryError;
  return 503;
}

int climateScoreJson(const String& body, String& output) {
  constexpr unsigned MaxComponents = 3;
  constexpr unsigned MinCoveragePercent = 75;
  const auto invalid = [&] {
    output = R"({"error":"INVALID_CLIMATE_SCORE"})";
    return 400;
  };
  JsonDocument request;
  if (body.length() > MaxClimateScoreRequestBytes ||
      !founderJson::readStrictObject(body, request, 3) || request.size() != 2 ||
      !request["window_min"].is<unsigned>()) return invalid();
  const unsigned window = request["window_min"];
  const auto components = request["components"].as<JsonArrayConst>();
  if ((window != 1 && window != 5 && window != 15 && window != 30 && window != 60) ||
      !components.size() || components.size() > MaxComponents) return invalid();

  struct Component {
    JsonString source, signal;
    double lower, upper;
    unsigned weight;
  };
  Component parsed[MaxComponents]{};
  unsigned count = 0, totalWeight = 0;
  for (JsonObjectConst item : components) {
    const auto source = item["source"].as<JsonString>(), signal = item["signal"].as<JsonString>();
    const double lower = item["lower"].as<double>(), upper = item["upper"].as<double>();
    const unsigned weight = item["weight"].as<unsigned>();
    if (item.size() != 5 || !source.size() || source.size() >= sizeof(Series::source) ||
        signal.size() <= 8 || signal.size() > 64 || !item["lower"].is<double>() ||
        !item["upper"].is<double>() || !isfinite(lower) || !isfinite(upper) || lower > upper ||
        !item["weight"].is<unsigned>() || !weight || weight > 100 ||
        memchr(source.c_str(), '\0', source.size()) || memchr(signal.c_str(), '\0', signal.size()) ||
        memcmp(signal.c_str(), "climate.", 8) != 0) return invalid();
    for (unsigned previous = 0; previous < count; ++previous) {
      if (source == parsed[previous].source && signal == parsed[previous].signal) return invalid();
    }
    parsed[count++] = {source, signal, lower, upper, weight};
    totalWeight += weight;
  }

  const uint32_t windowMs = window * 60000U;
  const bool current = history.count && uint32_t(millis() - history.last) < 2 * IntervalMs;
  JsonDocument report;
  report["window_min"] = window;
  report["minimum_coverage_percent"] = MinCoveragePercent;
  report["latest_uptime_ms"] = history.last;
  report["current"] = current;
  auto rows = report["components"].to<JsonArray>();
  double score = 0;
  bool complete = true;
  for (unsigned index = 0; index < count; ++index) {
    const auto& item = parsed[index];
    const Series* selected = nullptr;
    for (const auto& series : history.series) {
      if (series.used && item.source == series.source && item.signal == metricName(series.metric)) {
        selected = &series;
        break;
      }
    }
    const auto dwell = current && selected ? history.dwell(*selected, windowMs, item.lower, item.upper)
                                           : RangeDwell{};
    const double share = double(item.weight) / totalWeight;
    const double inside = fmin(dwell.insideMs, dwell.observedMs);
    const bool covered = dwell.observedMs * 100 >= windowMs * MinCoveragePercent;
    auto row = rows.add<JsonObject>();
    row["source"] = item.source;
    row["signal"] = item.signal;
    row["unit"] = selected ? metricUnit(selected->metric) : nullptr;
    row["lower"] = item.lower;
    row["upper"] = item.upper;
    row["weight"] = item.weight;
    row["weight_percent"] = 100 * share;
    row["coverage_percent"] = 100.0 * dwell.observedMs / windowMs;
    row["observed_s"] = dwell.observedMs / 1000.0;
    row["inside_s"] = inside / 1000.0;
    row["reason"] = !selected ? "SERIES_MISSING" : !current ? "STALE" :
                    !covered ? "INSUFFICIENT_COVERAGE" : "OK";
    if (covered) {
      const double inRange = 100 * inside / dwell.observedMs;
      row["in_range_percent"] = inRange;
      row["points"] = inRange * share;
      score += inRange * share;
    } else {
      row["in_range_percent"] = nullptr;
      row["points"] = nullptr;
    }
    complete &= covered;
  }
  if (complete) report["score_percent"] = fmin(100.0, score);
  else report["score_percent"] = nullptr;
  if (founderJson::writeBoundedObject(output, report, 4096)) return 200;
  output = HistoryMemoryError;
  return 503;
}

static int writeLiveHistory(String& output, const char* cubeId, const char* bootSession, const Series* selected) {
  size_t estimate = 768 + history.count * (selected ? 54 : 48);
  for (const auto& s : history.series) {
    if (s.used && (!selected || selected == &s)) {
      // Five bytes per gap, nine for a typical value such as -123.456,
      // including the separator. Wider numbers grow within the same cap.
      estimate += 180 + history.count * 5 + s.retainedSamples * 4;
    }
  }
  HistoryResponse out(output, estimate,
                      selected ? 24 * 1024 : LiveResponseMaxBytes);
  if (cubeId && bootSession) {
    JsonDocument envelope;
    envelope["capture"]["cube_id"] = cubeId;
    envelope["capture"]["boot_session_id"] = bootSession;
    out.object(envelope, true);
    out += ",\"volatile\":true,\"capacity\":";
  } else {
    out += "{\"volatile\":true,\"capacity\":";
  }
  out += Capacity;
  out += ",\"interval_s\":30,\"max_series\":";
  out += MaxSeries;
  out += ",\"omitted\":";
  out += history.omitted;
  out += ",\"samples\":[";
  for (unsigned n = 0; n < history.count && out.ok(); ++n) {
    if (n) {
      out += ',';
    }
    const auto& t = history.stamps[history.position(n)];
    out += "{\"uptime_ms\":";
    out += t.uptime;
    out += ",\"epoch_s\":";
    if (t.epoch) {
      out += t.epoch;
    } else {
      out += "null";
    }
    out += '}';
  }
  out += "],\"series\":[";
  bool comma = false;
  for (const auto& s : history.series) {
    if (!out.ok()) break;
    if (!s.used || (selected && selected != &s)) {
      continue;
    }
    if (comma) {
      out += ',';
    }
    comma = true;
    JsonDocument meta;
    meta["source"] = s.source;
    meta["kind"] = isOutputMetric(s.metric) ? "output" : "sensor";
    meta["signal"] = metricName(s.metric);
    meta["unit"] = metricUnit(s.metric);
    out.object(meta, true);
    out += ",\"values\":[";
    for (unsigned n = 0; n < history.count && out.ok(); ++n) {
      if (n) {
        out += ',';
      }
      const float v = s.values[history.position(n)];
      out.sample(v);
    }
    if (selected) {
      out += "],\"sample_age_ms\":[";
      for (unsigned n = 0; n < history.count && out.ok(); ++n) {
        if (n) out += ',';
        const auto age = history.age(s, history.position(n));
        if (age == UINT32_MAX) out += "null";
        else out += age;
      }
    }
    out += "]}";
  }
  out += "]}";
  return historyResult(out, output);
}
int liveJson(String& output, const char* cubeId, const char* bootSession) {
  return writeLiveHistory(output, cubeId, bootSession, nullptr);
}

int sensorSeriesJson(const String& source, const String& signal, const char* cubeId, const char* boot, String& output) {
  if (!source.length() || source.length() >= sizeof(Series::source) || source.length() != strlen(source.c_str()) ||
      !signal.length() || signal.length() > 64 || signal.length() != strlen(signal.c_str())) {
    output = R"({"error":"HISTORY_SERIES_QUERY"})";
    return 400;
  }
  const auto* series = sensorSeries(source.c_str(), signal.c_str());
  if (!series) {
    output = R"({"error":"HISTORY_SERIES_NOT_FOUND"})";
    return 404;
  }
  return writeLiveHistory(output, cubeId, boot, series);
}
}  // namespace founderHistory
