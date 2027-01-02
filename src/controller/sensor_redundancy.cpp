#include "controller/app.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "controller/automation.h"
#include "controller/devices.h"
#include "controller/json_response.h"
#include "controller/mqtt_inputs.h"
#include "controller/strict_json.h"
#include "controller/virtual_climate.h"

// Validate new proposals without making deployed configurations unreadable.
// MQTT v1 supplies only an age bound. Disconnected local sensors can return
// with a precise time, so their current presence is intentionally irrelevant.
const char* founderAutomation::quorumIssue(const SourcePolicy& policy) {
  unsigned timed = 0;
  for (unsigned i = 0; i < policy.count; ++i) {
    if (!founderMqttInputs::isSource(policy.sources[i])) ++timed;
  }
  return timed >= policy.quorum ? nullptr : "Quorum requires enough sources with known sample times";
}

namespace founderApp {
using namespace founderAutomation;

bool readSourcePolicy(JsonObjectConst obj, SignalId& signal, founderAutomation::SourcePolicy& policy) {
  const auto quantity = obj["signal"].as<JsonString>();
  const auto list = obj["sources"].as<JsonArrayConst>();
  if (obj.size() != 4 || !quantity || quantity.size() != strlen(quantity.c_str()) ||
      !signalRegistry_idFromName(quantity.c_str(), signal) ||
      list.size() < 2 || list.size() > founderAutomation::MaxPolicySources || !obj["quorum"].is<uint8_t>() ||
      !obj["max_spread"].is<double>()) return false;
  policy.quorum = obj["quorum"].as<uint8_t>();
  policy.maxSpread = obj["max_spread"].as<double>();
  if (!policy.quorum || policy.quorum > list.size() || !std::isfinite(policy.maxSpread) || policy.maxSpread < 0)
    return false;
  for (auto item : list) {
    const auto source = item.as<JsonString>();
    if (!source || !founderDevices::validSourceId(source.c_str(), source.size()) ||
        !founderDevices::supportsReference({source.c_str(), signal})) return false;
    for (size_t i = 0; i < policy.count; ++i)
      if (!strcmp(source.c_str(), policy.sources[i])) return false;
    strcpy(policy.sources[policy.count++], source.c_str());
  }
  return true;
}

namespace {
void evaluate(SignalId signal, const SourcePolicy& policy, JsonDocument& reply) {
  const uint32_t now = millis();
  auto observations = reply["observations"].to<JsonArray>();
  const auto result = selectSources(policy, [&](const char* source) {
    const auto sample = founderDevices::readInstance({source, signal}, now);
    auto row = observations.add<JsonObject>();
    row["source"] = source;
    row["quality"] = grovaSignal::label(sample.quality);
    if (!sample.sampleTimeKnown) {
      if (sample.ageMs != UINT32_MAX) row["age_upper_bound_ms"] = sample.ageMs;
      row["timing"] = "unknown_sample_time";
    } else {
      if (sample.ageMs != UINT32_MAX) row["age_ms"] = sample.ageMs;
      if (sample.quality == grovaSignal::Quality::Valid) row["value"] = sample.value;
    }
    return Reading{sample.value, sample.quality == grovaSignal::Quality::Valid, sample.ageMs, sample.sampleTimeKnown};
  });
  reply["cube_id"] = deviceId();
  reply["signal"] = signalRegistry_name(signal);
  reply["quorum"] = policy.quorum;
  reply["max_sample_skew_ms"] = founderVirtualClimate::MaxInputSkewMs;
  reply["valid_sources"] = result.valid;
  reply["boot_session_id"] = bootSession();
  if (result.valid) {
    reply["spread"] = result.spread();
    reply["sample_skew_ms"] = result.oldest - result.youngest;
  }
  reply["state"] = result.reason;
  if (result.selected >= 0) {
    reply["selected_source"] = policy.sources[result.selected];
    reply["value"] = result.input.value;
  }
}
}

int previewSensorRedundancy(const String& body, String& output) {
  JsonDocument request, reply;
  SourcePolicy policy{};
  SignalId signal;
  if (!founderJson::readStrictObject(body, request) || !readSourcePolicy(request.as<JsonObjectConst>(), signal, policy)) {
    output = R"({"error":"SENSOR_POLICY_INVALID","message":"Expected distinct supported sources, a quorum and a finite spread"})";
    return 400;
  }
  if (const auto* issue = quorumIssue(policy)) {
    reply["error"] = "SENSOR_POLICY_INVALID";
    reply["message"] = issue;
    return founderJson::writeBoundedObject(output, reply, 2048) ? 400 : 503;
  }
  evaluate(signal, policy, reply);
  return founderJson::writeBoundedObject(output, reply, 2048) ? 200 : 503;
}
}  // namespace founderApp

