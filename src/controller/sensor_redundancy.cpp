#include "controller/app.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "controller/devices.h"
#include "controller/json_response.h"
#include "controller/strict_json.h"
#include "controller/virtual_climate.h"

namespace founderApp {
namespace {
constexpr size_t MaxSources = 8;
struct Policy {
  SignalId signal;
  uint8_t quorum;
  double maxSpread;
  const char* sources[MaxSources]{};
  size_t count = 0;
};

bool readPolicy(JsonObjectConst obj, Policy& policy) {
  const auto quantity = obj["signal"].as<JsonString>();
  const auto list = obj["sources"].as<JsonArrayConst>();
  if (obj.size() != 4 || !quantity || quantity.size() != strlen(quantity.c_str()) ||
      !signalRegistry_idFromName(quantity.c_str(), policy.signal) ||
      list.size() < 2 || list.size() > MaxSources || !obj["quorum"].is<uint8_t>() ||
      !obj["max_spread"].is<double>()) return false;
  policy.quorum = obj["quorum"].as<uint8_t>();
  policy.maxSpread = obj["max_spread"].as<double>();
  if (!policy.quorum || policy.quorum > list.size() || !std::isfinite(policy.maxSpread) || policy.maxSpread < 0)
    return false;
  for (auto item : list) {
    const auto source = item.as<JsonString>();
    if (!source || !founderDevices::validSourceId(source.c_str(), source.size()) ||
        !founderDevices::supportsReference({source.c_str(), policy.signal})) return false;
    for (size_t i = 0; i < policy.count; ++i)
      if (!strcmp(source.c_str(), policy.sources[i])) return false;
    policy.sources[policy.count++] = source.c_str();
  }
  return true;
}

void evaluate(const Policy& policy, JsonDocument& reply) {
  const uint32_t now = millis();
  auto observations = reply["observations"].to<JsonArray>();
  size_t valid = 0, selected = 0;
  uint32_t youngest = UINT32_MAX, oldest = 0;
  float low = 0, high = 0, selectedValue = 0;
  for (size_t i = 0; i < policy.count; ++i) {
    const auto sample = founderDevices::readInstance({policy.sources[i], policy.signal}, now);
    auto row = observations.add<JsonObject>();
    row["source"] = policy.sources[i];
    row["quality"] = grovaSignal::label(sample.quality);
    if (!sample.sampleTimeKnown) {
      if (sample.ageMs != UINT32_MAX) row["age_upper_bound_ms"] = sample.ageMs;
      row["timing"] = "unknown_sample_time";
      continue;
    }
    if (sample.ageMs != UINT32_MAX) row["age_ms"] = sample.ageMs;
    if (sample.quality != grovaSignal::Quality::Valid) continue;
    row["value"] = sample.value;
    if (!valid) {
      selected = i;
      selectedValue = low = high = sample.value;
    }
    ++valid;
    low = std::min(low, sample.value);
    high = std::max(high, sample.value);
    youngest = std::min(youngest, sample.ageMs);
    oldest = std::max(oldest, sample.ageMs);
  }
  reply["cube_id"] = deviceId();
  reply["signal"] = signalRegistry_name(policy.signal);
  reply["quorum"] = policy.quorum;
  reply["max_sample_skew_ms"] = founderVirtualClimate::MaxInputSkewMs;
  reply["valid_sources"] = valid;
  reply["boot_session_id"] = bootSession();
  const double spread = double(high) - low;
  if (valid) {
    reply["spread"] = spread;
    reply["sample_skew_ms"] = oldest - youngest;
  }
  if (valid < policy.quorum) reply["state"] = "below_quorum";
  else if (oldest - youngest > founderVirtualClimate::MaxInputSkewMs) reply["state"] = "sample_skew";
  else if (spread > policy.maxSpread) reply["state"] = "disagreement";
  else {
    reply["state"] = selected ? "fallback" : "primary";
    reply["selected_source"] = policy.sources[selected];
    reply["value"] = selectedValue;
  }
}
}

int previewSensorRedundancy(const String& body, String& output) {
  JsonDocument request, reply;
  Policy policy{};
  if (!founderJson::readStrictObject(body, request) || !readPolicy(request.as<JsonObjectConst>(), policy)) {
    output = R"({"error":"SENSOR_POLICY_INVALID","message":"Expected distinct supported sources, a quorum and a finite spread"})";
    return 400;
  }
  evaluate(policy, reply);
  return founderJson::writeBoundedObject(output, reply, 2048) ? 200 : 503;
}
}  // namespace founderApp

