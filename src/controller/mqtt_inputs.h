#pragma once

#include "controller/devices.h"
#include "controller/strict_json.h"

namespace founderMqttInputs {
constexpr unsigned Capacity = 4;
constexpr size_t MaxBody = 256;
constexpr char Prefix[] = "mqtt/";

struct Input {
  char source[24] = {};
  SignalId signal = SIGNAL_COUNT;
  uint32_t epoch = 0, sampledAt = 0;
  float value = NAN;
  grovaSignal::Quality quality = grovaSignal::Quality::Missing;
};

inline bool validId(const char* label, size_t size) {
  if (!label || !size || size > 18) return false;
  for (size_t i = 0; i < size; ++i) {
    if (!(label[i] >= 'a' && label[i] <= 'z') && !(label[i] >= '0' && label[i] <= '9')) return false;
  }
  return true;
}

struct Range { SignalId signal; int minimum, maximum; };
inline const Range* limits(SignalId signal) {
  static constexpr Range ranges[] = {
    {SIGNAL_CLIMATE_TEMPERATURE_C, -80, 150}, {SIGNAL_CLIMATE_HUMIDITY_PCT, 0, 100},
    {SIGNAL_CLIMATE_PRESSURE_HPA, 100, 1300}, {SIGNAL_CLIMATE_CO2_PPM, 0, 1000000},
    {SIGNAL_LIGHT_LUX, 0, 200000}, {SIGNAL_LIGHT_UV_INDEX, 0, 100},
    // Gateways may use a different ranging chip than the on-board VL53L0X driver.
    {SIGNAL_DISTANCE_MM, 0, 100000},
  };
  for (const auto& range : ranges) if (range.signal == signal) return &range;
  return nullptr;
}

class Bank {
 public:
  Input entries[Capacity];
  unsigned count = 0;

  bool parse(JsonVariantConst value) {
    auto array = value.as<JsonArrayConst>();
    if (array.isNull() || array.size() > Capacity) return false;
    Bank parsed;
    for (JsonObjectConst item : array) {
      auto id = item["id"].as<JsonString>(), name = item["signal"].as<JsonString>();
      SignalId signal;
      if (item.size() != 2 || !validId(id.c_str(), id.size()) || !name.size() ||
          strlen(name.c_str()) != name.size() || !signalRegistry_idFromName(name.c_str(), signal) ||
          !limits(signal)) return false;
      for (unsigned i = 0; i < parsed.count; ++i)
        if (!strcmp(parsed.entries[i].source + sizeof(Prefix) - 1, id.c_str())) return false;
      auto& entry = parsed.entries[parsed.count++];
      snprintf(entry.source, sizeof(entry.source), "%s%s", Prefix, id.c_str());
      entry.signal = signal;
    }
    *this = parsed;
    return true;
  }

  const Input* find(founderDevices::SignalRef ref) const {
    if (ref.source) for (unsigned i = 0; i < count; ++i)
      if (entries[i].signal == ref.quantity && !strcmp(entries[i].source, ref.source)) return entries + i;
    return nullptr;
  }

  bool sameBindings(const Bank& other) const {
    if (count != other.count) return false;
    for (unsigned i = 0; i < count; ++i)
      if (!other.find({entries[i].source, entries[i].signal})) return false;
    return true;
  }

  static founderDevices::SignalSample sample(const Input& entry, uint32_t now) {
    founderDevices::SignalSample out;
    out.sampleTimeKnown = false;
    out.quality = entry.quality;
    if (entry.quality != grovaSignal::Quality::Valid) return out;
    out.sampledAtMs = entry.sampledAt;
    out.ageMs = now - entry.sampledAt;
    out.value = entry.value;
    out.quality = grovaSignal::classify(out.value, true, out.ageMs, founderAutomation::InputMaxAgeMs);
    return out;
  }

  bool visitSourceQuality(const char* quantity, uint32_t now, founderDevices::SourceQualityVisitor visitor,
                          void* context) const {
    for (unsigned i = 0; i < count; ++i) {
      const auto& entry = entries[i];
      if (strcmp(quantity, signalRegistry_name(entry.signal))) continue;
      if (!visitor(context, entry.source, grovaSignal::label(sample(entry, now).quality))) return false;
    }
    return true;
  }

  void expire(uint32_t epoch, uint32_t now) {
    for (unsigned i = 0; i < count; ++i) {
      auto& entry = entries[i];
      if (!epoch || epoch < entry.epoch) entry.quality = grovaSignal::Quality::Missing;
      else if (entry.quality == grovaSignal::Quality::Valid &&
               (epoch - entry.epoch >= founderAutomation::InputMaxAgeMs / 1000 ||
                now - entry.sampledAt >= founderAutomation::InputMaxAgeMs)) entry.quality = grovaSignal::Quality::Stale;
    }
  }

  bool accept(unsigned slot, const char* bytes, size_t length, uint32_t epoch, uint32_t now) {
    if (slot >= count || !epoch || !length || length > MaxBody) return false;
    JsonDocument data;
    if (!founderJson::readStrictObject(bytes, length, data, 1) || data.size() != 4 ||
        !data["v"].is<unsigned>() || data["v"].as<unsigned>() != 1 || !data["epoch_s"].is<uint32_t>() ||
        !data["value"].is<double>()) return false;
    auto& entry = entries[slot];
    const auto unit = data["unit"].as<JsonString>();
    const auto expected = signalRegistry_unit(entry.signal);
    const double value = data["value"];
    const auto* range = limits(entry.signal);
    const uint32_t measured = data["epoch_s"];
    if (unit.size() != strlen(expected) || !unit.c_str() || memcmp(unit.c_str(), expected, unit.size()) ||
        !range || !(range->minimum <= value && value <= range->maximum) ||
        measured <= entry.epoch || measured > epoch) return false;
    // Whole-second clocks leave up to one second of uncertainty about sample age.
    const uint64_t age = (uint64_t(epoch - measured) + 1) * 1000;
    if (age >= founderAutomation::InputMaxAgeMs) return false;
    entry.epoch = measured;
    entry.sampledAt = now - uint32_t(age);
    entry.value = float(value);
    entry.quality = grovaSignal::Quality::Valid;
    return true;
  }
};

inline Bank& bank() {
  static Bank instance;
  return instance;
}

inline void appendReading(JsonObject row, const Input& entry, uint32_t now) {
  const auto sample = Bank::sample(entry, now);
  row["id"] = entry.source + sizeof(Prefix) - 1;
  row["source"] = entry.source;
  row["signal"] = signalRegistry_name(entry.signal);
  row["unit"] = signalRegistry_unit(entry.signal);
  row["quality"] = grovaSignal::label(sample.quality);
  if (sample.quality == grovaSignal::Quality::Valid) {
    row["value"] = sample.value;
    row["sample_epoch_s"] = entry.epoch;
    row["age_upper_bound_ms"] = sample.ageMs;
  } else row["value"] = nullptr;
}

inline void appendReadings(JsonArray rows, uint32_t now) {
  const auto& inputs = bank();
  for (unsigned i = 0; i < inputs.count; ++i)
    appendReading(rows.add<JsonObject>(), inputs.entries[i], now);
}
}  // namespace founderMqttInputs
