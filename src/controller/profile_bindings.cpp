#include "controller/profile_bindings.h"

#include <ArduinoJson.h>

#include "controller/app.h"
#include "controller/equipment.h"

namespace founderProfile {
namespace {
constexpr size_t MaxProfileBytes = 12 * 1024;
constexpr unsigned MaxSensorRoles = 16;
constexpr const char* Quantities[] = {
    "climate.temperature_c", "climate.humidity_pct", "climate.co2_ppm", "climate.pressure_hpa",
    "light.lux", "climate.air_vpd_kpa", "climate.dew_point_c", "climate.absolute_humidity_g_m3"};

int failure(String& output, int code, const char* text) {
  JsonDocument error;
  error["message"] = text;
  output = "";
  serializeJson(error, output);
  return code;
}

bool roleId(const char* value) {
  const size_t length = strlen(value);
  if (!length || length > 32 || value[0] < 'a' || value[0] > 'z') return false;
  for (size_t i = 1; i < length; ++i) {
    const char c = value[i];
    if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_') return false;
  }
  return true;
}

bool roleShape(JsonObjectConst role) {
  if (role.size() != 3 || !role["label"].is<const char*>() || !role["required"].is<bool>()) return false;
  const auto label = role["label"].as<JsonString>();
  return label.size() && label.size() <= 320;
}

const char* capability(const founderEquipment::LocalDevice& device) {
  return device.timed ? "timed_pulse" : device.variable ? "variable" : "switch";
}

void appendCandidates(JsonArray target, JsonArrayConst devices, const char* quantity, bool physical) {
  for (const auto device : devices) {
    if (!device["source"].is<const char*>()) continue;
    bool matched = false;
    for (const auto signal : device["signals"].as<JsonArrayConst>()) {
      if (signal["id"] != quantity) continue;
      auto row = target.add<JsonObject>();
      row["source"] = device["source"];
      row["quality"] = signal["quality"];
      matched = true;
      break;
    }
    if (physical && !matched && !strcmp(quantity, "climate.air_vpd_kpa") && !device["air_vpd_kpa"].isUnbound()) {
      auto row = target.add<JsonObject>();
      row["source"] = device["source"];
      row["quality"] = device["air_vpd_kpa"].isNull() ? "UNAVAILABLE" : "OK";
    }
  }
}
}  // namespace

int previewBindings(const String& body, String& output) {
  if (body.length() > MaxProfileBytes) return failure(output, 413, "Profile exceeds size limit");
  JsonDocument profile;
  if (deserializeJson(profile, body) || profile["format"] != "grova-application-profile" ||
      !profile["schema_version"].is<unsigned>() || profile["schema_version"].as<unsigned>() != 1 ||
      !profile["sensor_roles"].is<JsonObjectConst>() || !profile["device_roles"].is<JsonObjectConst>()) {
    return failure(output, 400, "Invalid portable profile role declarations");
  }
  const auto sensors = profile["sensor_roles"].as<JsonObjectConst>();
  const auto devices = profile["device_roles"].as<JsonObjectConst>();
  if (sensors.size() > MaxSensorRoles || devices.size() > founderEquipment::LocalDeviceCount) {
    return failure(output, 400, "Too many portable profile roles");
  }
  for (const auto item : sensors) {
    const auto role = item.value().as<JsonObjectConst>();
    const char* quantity = role["quantity"] | "";
    bool supported = false;
    for (const char* candidate : Quantities) supported |= !strcmp(candidate, quantity);
    if (!roleId(item.key().c_str()) || !roleShape(role) || !supported) {
      return failure(output, 400, "Invalid sensor role");
    }
  }
  for (const auto item : devices) {
    const auto role = item.value().as<JsonObjectConst>();
    const char* kind = role["capability"] | "";
    if (!roleId(item.key().c_str()) || !roleShape(role) || sensors[item.key().c_str()].is<JsonObjectConst>() ||
        (strcmp(kind, "timed_pulse") && strcmp(kind, "variable") && strcmp(kind, "switch"))) {
      return failure(output, 400, "Invalid device role");
    }
  }

  JsonDocument snapshot;
  if (sensors.size()) {
    String signals;
    if (!founderApp::signalsStatus(signals) || deserializeJson(snapshot, signals)) {
      return failure(output, 503, "Signal catalog unavailable");
    }
  }
  JsonDocument result;
  result["equipment_revision"] = founderEquipment::localRevision();
  auto sensorResults = result["sensor_roles"].to<JsonObject>();
  auto deviceResults = result["device_roles"].to<JsonObject>();
  bool missing = false;
  for (const auto item : sensors) {
    const auto role = item.value().as<JsonObjectConst>();
    auto row = sensorResults[item.key()].to<JsonObject>();
    row["required"] = role["required"];
    row["quantity"] = role["quantity"];
    auto choices = row["candidates"].to<JsonArray>();
    const char* quantity = role["quantity"];
    appendCandidates(choices, snapshot["devices"].as<JsonArrayConst>(), quantity, true);
    appendCandidates(choices, snapshot["virtual_sensors"]["items"].as<JsonArrayConst>(), quantity, false);
    missing |= role["required"].as<bool>() && !choices.size();
  }
  for (const auto item : devices) {
    const auto role = item.value().as<JsonObjectConst>();
    auto row = deviceResults[item.key()].to<JsonObject>();
    row["required"] = role["required"];
    row["capability"] = role["capability"];
    auto choices = row["candidates"].to<JsonArray>();
    for (unsigned slot = 0; slot < founderEquipment::LocalDeviceCount; ++slot) {
      founderEquipment::LocalDevice device{};
      if (!founderEquipment::localDevice(slot, device) || role["capability"] != capability(device)) continue;
      auto match = choices.add<JsonObject>();
      match["slot"] = slot;
      match["name"] = device.name;
    }
    missing |= role["required"].as<bool>() && !choices.size();
  }
  result["missing_required_candidates"] = missing;
  const size_t expected = measureJson(result);
  output = "";
  if (result.overflowed() || !expected || expected > MaxProfileBytes || serializeJson(result, output) != expected) {
    return failure(output, 503, "Profile binding preview unavailable");
  }
  return 200;
}
}  // namespace founderProfile
