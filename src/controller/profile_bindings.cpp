#include "controller/profile_bindings.h"

#include <ArduinoJson.h>

#include "firmware_info.h"

#include "controller/devices.h"
#include "controller/equipment.h"
#include "controller/json_response.h"
#include "controller/mqtt_inputs.h"
#include "controller/strict_json.h"
#include "controller/virtual_sensors.h"

namespace founderProfile {
namespace {
constexpr unsigned MaxSensorRoles = 16;
constexpr uint8_t MaxProfileDepth = 5;
constexpr uint8_t MaxImportDepth = MaxProfileDepth + 1;
bool supportedQuantity(JsonVariantConst quantity) {
  for (const char* name : {"climate.temperature_c", "climate.humidity_pct", "climate.co2_ppm",
                           "climate.pressure_hpa", "light.lux"}) {
    if (quantity == name) return true;
  }
  using founderVirtualSensors::Quantity;
  for (unsigned index = 0; index < unsigned(Quantity::Count); ++index) {
    if (quantity == founderVirtualSensors::quantityInfo(static_cast<Quantity>(index)).id) return true;
  }
  return false;
}

using founderJson::strictDetail::asciiDigit;
using founderJson::strictDetail::utf8ScalarEnd;

const char* previewErrorCode(int status) {
  switch (status) {
    case 409: return "EQUIPMENT_REVISION";
    case 413: return "REQUEST_BODY_TOO_LARGE";
    case 503: return "PROFILE_PREVIEW_UNAVAILABLE";
    default: return "PROFILE_VALIDATION";
  }
}

int failure(String& output, int code, const char* text, const char* identifier = nullptr) {
  JsonDocument error;
  error["message"] = text;
  error["error"] = identifier ? identifier : previewErrorCode(code);
  if (founderJson::writeBoundedObject(output, error, MaxProfileBytes)) return code;
  output = static_cast<const char*>(nullptr);
  return 503;
}

using founderJson::allowedKeys;

bool asciiLower(char c) { return c >= 'a' && c <= 'z'; }

bool roleId(JsonString id) {
  const size_t length = id.size();
  const char* value = id.c_str();
  if (!length || length > 32 || !asciiLower(value[0])) return false;
  for (size_t i = 1; i < length; ++i) {
    const char c = value[i];
    if (!asciiLower(c) && !asciiDigit(c) && c != '_') return false;
  }
  return true;
}

bool validProfileId(JsonString id) {
  if (!id.size() || id.size() > 48 || !asciiLower(id.c_str()[0])) return false;
  for (size_t i = 1; i < id.size(); ++i) {
    const char c = id.c_str()[i];
    if (!asciiLower(c) && !asciiDigit(c) && c != '-') return false;
  }
  return true;
}

bool validProfileVersion(JsonString version) {
  const size_t length = version.size();
  if (!length || length > 40) return false;
  const char* text = version.c_str();
  size_t i = 0;
  for (unsigned component = 0; component < 3; ++component) {
    if (i == length || !asciiDigit(text[i])) return false;
    do { ++i; } while (i < length && asciiDigit(text[i]));
    if (component < 2 && (i == length || text[i++] != '.')) return false;
  }
  if (i == length) return true;
  if (text[i++] != '-' || i == length) return false;
  for (; i < length; ++i) {
    const char c = text[i];
    if (!asciiLower(c) && !asciiDigit(c) && !(c >= 'A' && c <= 'Z') && c != '-' && c != '.') {
      return false;
    }
  }
  return true;
}

bool validProfileText(JsonVariantConst value, size_t maxCharacters) {
  const auto text = value.as<JsonString>();
  if (!text.size() || text.size() > 4 * maxCharacters) return false;

  const char* cursor = text.c_str();
  const char* const end = cursor + text.size();
  size_t characters = 0;
  while (cursor != end) {
    if (++characters > maxCharacters) return false;
    cursor = utf8ScalarEnd(cursor, end);
    if (!cursor) return false;
  }
  return true;
}

bool roleShape(JsonObjectConst role) {
  return role.size() == 3 && role["required"].is<bool>() && validProfileText(role["label"], 80);
}

const char* capability(const founderEquipment::LocalDevice& device) {
  return device.timed ? "timed_pulse" : device.variable ? "variable" : "switch";
}

bool numberInRange(JsonVariantConst value, double minimum, double maximum) {
  if (!value.is<double>()) return false;
  const double number = value.as<double>();
  return number >= minimum && number <= maximum;
}

bool integerInRange(JsonVariantConst value, unsigned minimum, unsigned maximum) {
  if (!numberInRange(value, minimum, maximum)) return false;
  const double number = value.as<double>();
  return number == static_cast<unsigned>(number);
}

bool validPortableOptions(JsonObjectConst automation, JsonVariantConst capability) {
  const auto fallback = automation["fallback_percent"];
  const auto policy = automation["demand_policy"];
  if (!integerInRange(fallback, 0, 100) ||
      (!policy.isUnbound() && policy != "highest" && policy != "lowest" && policy != "priority")) {
    return false;
  }

  const auto pulse = automation["pulse_ms"];
  const auto cooldown = automation["cooldown_s"];
  if (capability == "timed_pulse") {
    return fallback.as<double>() == 0 &&
           integerInRange(pulse, 1, 10000) && integerInRange(cooldown, 60, 86400);
  }
  return pulse.isUnbound() && cooldown.isUnbound() &&
         (capability == "variable" || fallback.as<double>() == 0 || fallback.as<double>() == 100);
}

const char* portableAutomationError(JsonObjectConst profile) {
  const auto sensors = profile["sensor_roles"].as<JsonObjectConst>();
  const auto devices = profile["device_roles"].as<JsonObjectConst>();
  for (const auto item : profile["automation"].as<JsonObjectConst>()) {
    const auto automation = item.value().as<JsonObjectConst>();
    const auto deviceRole = devices[item.key()];
    const auto rules = automation["rules"].as<JsonArrayConst>();
    if (deviceRole.isNull() || automation.isNull() ||
        !allowedKeys(automation, {"rules", "fallback_percent", "demand_policy", "pulse_ms", "cooldown_s"}) ||
        !rules.size() || rules.size() > 6 || !validPortableOptions(automation, deviceRole["capability"])) {
      return "Invalid portable automation";
    }
    for (JsonObjectConst rule : rules) {
      const auto direction = rule["direction"];
      const auto delay = rule["delay_s"];
      if (rule.size() != 6 || !rule["sensor_role"].is<const char*>() ||
          (direction != "raise" && direction != "lower") ||
          !numberInRange(rule["target"], -1000000, 1000000) ||
          !numberInRange(rule["band"], 0.000001, 1000000) ||
          !numberInRange(rule["hysteresis"], 0, rule["band"].as<double>()) ||
          !integerInRange(delay, 0, 300)) {
        return "Invalid portable sensor rule";
      }
      if (sensors[rule["sensor_role"]].isNull()) return "A rule references an unknown sensor role";
    }
  }
  return nullptr;
}

bool chargeCandidate(JsonObjectConst candidate, size_t& bytesRemaining) {
  if (candidate.isNull()) return false;
  const size_t bytes = measureJson(candidate);
  if (bytes > bytesRemaining) return false;
  bytesRemaining -= bytes;
  return true;
}

struct CandidateRows {
  JsonArray target;
  size_t& bytesRemaining;
};

bool appendSourceCandidate(void* context, const char* source, const char* quality) {
  auto& candidates = *static_cast<CandidateRows*>(context);
  auto row = candidates.target.add<JsonObject>();
  if (!row["source"].set(source) || !row["quality"].set(quality)) return false;
  return chargeCandidate(row, candidates.bytesRemaining);
}
bool containsRole(JsonArrayConst roles, JsonString id) {
  for (const auto role : roles) {
    if (role.as<JsonString>() == id) return true;
  }
  return false;
}

bool validMembers(JsonArrayConst members, JsonObjectConst declared) {
  if (members.isNull() || members.size() > declared.size()) return false;
  for (size_t i = 0; i < members.size(); ++i) {
    const auto id = members[i].as<JsonString>();
    if (!roleId(id) || declared[id].isNull()) return false;
    for (size_t j = 0; j < i; ++j) {
      if (members[j].as<JsonString>() == id) return false;
    }
  }
  return true;
}

bool validZones(JsonObjectConst profile) {
  const auto zones = profile["zones"].as<JsonObjectConst>();
  const auto devices = profile["device_roles"].as<JsonObjectConst>();
  if (!zones.size() || zones.size() > devices.size()) return false;
  for (const auto zone : zones) {
    const auto members = zone.value()["devices"].as<JsonArrayConst>();
    const auto inputs = zone.value()["sensors"].as<JsonArrayConst>();
    if (!validProfileId(zone.key()) || !zone.value().is<JsonObjectConst>() || zone.value().size() != 2 ||
        !members.size() || !validMembers(members, devices) ||
        !validMembers(inputs, profile["sensor_roles"].as<JsonObjectConst>())) return false;
    for (const auto member : members) {
      const auto rules = profile["automation"][member.as<JsonString>()]["rules"].as<JsonArrayConst>();
      for (const auto rule : rules) {
        if (!containsRole(inputs, rule["sensor_role"].as<JsonString>())) return false;
      }
    }
  }
  for (const auto device : devices) {
    unsigned owners = 0;
    for (const auto zone : zones) {
      if (containsRole(zone.value()["devices"].as<JsonArrayConst>(), device.key())) ++owners;
    }
    if (owners != 1) return false;
  }
  return true;
}

int buildBindingCandidates(JsonObjectConst profile, JsonDocument& result, String& output) {
  if (profile["format"] != "grova-application-profile" ||
      !integerInRange(profile["schema_version"], 1, 2) ||
      !profile["sensor_roles"].is<JsonObjectConst>() || !profile["device_roles"].is<JsonObjectConst>()) {
    return failure(output, 400, "Invalid portable profile role declarations");
  }
  if (!allowedKeys(profile, {"format", "schema_version", "id", "name",
        "description", "category", "author", "license", "version", "minimum_firmware_version",
        "sensor_roles", "device_roles", "automation", "safety_notes", "overview", "phases", "zones"}) ||
      !profile["automation"].is<JsonObjectConst>() || profile["automation"].size() > founderEquipment::LocalDeviceCount) {
    return failure(output, 400, "Unsupported profile fields or automation shape");
  }
  const auto overview = profile["overview"];
  const auto phases = profile["phases"];
  const auto zones = profile["zones"];
  const bool hasExtension = !overview.isUnbound() || !phases.isUnbound() || !zones.isUnbound();
  if (hasExtension != (profile["schema_version"].as<unsigned>() == 2)) {
    return failure(output, 400, "Profile schema and extension declarations do not match");
  }
  if (!overview.isUnbound()) {
    const auto widgets = overview.as<JsonObjectConst>();
    if (!widgets.size() || !allowedKeys(widgets, {"widget.climate", "widget.schedule", "widget.resources",
          "widget.metrics", "widget.trends", "widget.alerts", "widget.profiles", "widget.zones"})) {
      return failure(output, 400, "Unknown or missing overview widgets");
    }
    for (const auto widget : widgets) {
      if (!widget.value().is<bool>()) return failure(output, 400, "Expected boolean widget visibility");
    }
  }
  if (!phases.isUnbound()) {
    const auto plan = phases.as<JsonArrayConst>();
    if (!plan.size() || plan.size() > 16) return failure(output, 400, "Expected 1 to 16 phases");
    if (!validPhasePlan(plan)) return failure(output, 400, "Invalid or duplicate phase ID or minimum active duration");
  }
  if (!validProfileId(profile["id"].as<JsonString>()) ||
      !validProfileVersion(profile["version"].as<JsonString>())) {
    return failure(output, 400, "Invalid portable profile ID or version");
  }
  const auto minimumFirmware = profile["minimum_firmware_version"];
  if (!validProfileText(profile["name"], 80) || !validProfileText(profile["description"], 1000) ||
      !validProfileText(profile["category"], 48) || !validProfileText(profile["author"], 100) ||
      !validProfileText(profile["license"], 40) ||
      (!minimumFirmware.isUnbound() && !validProfileText(minimumFirmware, 64))) {
    return failure(output, 400, "Invalid portable profile metadata");
  }
  if (!minimumFirmware.isUnbound() && minimumFirmware != GROVA_FIRMWARE_VERSION) {
    return failure(output, 400, "Profile firmware requirement could not be verified", "PROFILE_FIRMWARE");
  }
  const auto safetyNotes = profile["safety_notes"].as<JsonArrayConst>();
  if (!safetyNotes.size() || safetyNotes.size() > 8) {
    return failure(output, 400, "Profile must contain one to eight safety notes");
  }
  for (const auto note : safetyNotes) {
    if (!validProfileText(note, 400)) {
      return failure(output, 400, "Profile safety notes require 1 to 400 UTF-8 characters each");
    }
  }
  const auto sensors = profile["sensor_roles"].as<JsonObjectConst>();
  const auto devices = profile["device_roles"].as<JsonObjectConst>();
  if (sensors.size() > MaxSensorRoles || devices.size() > founderEquipment::LocalDeviceCount) {
    return failure(output, 400, "Too many portable profile roles");
  }
  for (const auto item : sensors) {
    const auto role = item.value().as<JsonObjectConst>();
    if (!roleId(item.key()) || !roleShape(role) || !supportedQuantity(role["quantity"])) {
      return failure(output, 400, "Invalid sensor role");
    }
  }
  for (const auto item : devices) {
    const auto role = item.value().as<JsonObjectConst>();
    const auto kind = role["capability"];
    if (!roleId(item.key()) || !roleShape(role) || sensors[item.key()].is<JsonObjectConst>() ||
        (kind != "timed_pulse" && kind != "variable" && kind != "switch")) {
      return failure(output, 400, "Invalid device role");
    }
  }

  if (const char* error = portableAutomationError(profile)) {
    return failure(output, 400, error);
  }
  if (!zones.isUnbound() && !validZones(profile)) return failure(output, 400, "Invalid zone membership or rule scope");
  if (sensors.size()) founderVirtualSensors::loop();
  const uint32_t now = millis();
  result["equipment_revision"] = founderEquipment::localRevision();
  auto sensorResults = result["sensor_roles"].to<JsonObject>();
  auto deviceResults = result["device_roles"].to<JsonObject>();
  // Serialized candidate rows alone give a lower bound on the whole response.
  size_t candidateBytesRemaining = MaxProfileBytes;
  bool missing = false;
  for (const auto item : sensors) {
    const auto role = item.value().as<JsonObjectConst>();
    auto row = sensorResults[item.key()].to<JsonObject>();
    row["required"] = role["required"];
    row["quantity"] = role["quantity"];
    auto choices = row["candidates"].to<JsonArray>();
    const char* quantity = role["quantity"];
    CandidateRows candidates{choices, candidateBytesRemaining};
    if (!founderDevices::visitSourceQuality(quantity, now, appendSourceCandidate, &candidates) ||
        !founderMqttInputs::bank().visitSourceQuality(quantity, now, appendSourceCandidate, &candidates) ||
        !founderVirtualSensors::visitSourceQuality(quantity, now, appendSourceCandidate, &candidates)) {
      return failure(output, 503, "Profile binding preview unavailable");
    }
    missing |= role["required"].as<bool>() && !choices.size();
  }
  for (const auto item : devices) {
    const auto role = item.value().as<JsonObjectConst>();
    auto row = deviceResults[item.key()].to<JsonObject>();
    row["required"] = role["required"];
    row["capability"] = role["capability"];
    for (const auto zone : zones.as<JsonObjectConst>()) {
      if (containsRole(zone.value()["devices"].as<JsonArrayConst>(), item.key())) row["zone"] = zone.key();
    }
    auto choices = row["candidates"].to<JsonArray>();
    for (unsigned slot = 0; slot < founderEquipment::LocalDeviceCount; ++slot) {
      founderEquipment::LocalDevice device{};
      if (!founderEquipment::localDevice(slot, device) || role["capability"] != capability(device)) continue;
      auto match = choices.add<JsonObject>();
      match["slot"] = slot;
      match["name"] = device.name;
      if (!chargeCandidate(match, candidateBytesRemaining)) {
        return failure(output, 503, "Profile binding preview unavailable");
      }
    }
    missing |= role["required"].as<bool>() && !choices.size();
  }
  result["missing_required_candidates"] = missing;
  const size_t size = measureJson(result);
  if (result.overflowed() || !size || size > MaxProfileBytes) {
    return failure(output, 503, "Profile binding preview unavailable");
  }
  return 200;
}
}  // namespace

bool validZoneId(JsonString id) {
  return validProfileId(id);
}

bool validPlanIdentity(JsonString id, JsonString version) {
  return validProfileId(id) && validProfileVersion(version);
}

bool validPhasePlan(JsonArrayConst phases) {
  if (!phases.size() || phases.size() > 16) return false;
  const char* ids[16];
  unsigned used = 0;
  for (const auto phase : phases) {
    if (!phase.is<JsonObjectConst>() || phase.size() != 2 || !validProfileId(phase["id"].as<JsonString>()) ||
        !integerInRange(phase["minimum_active_s"], 0, 366U * 86400U)) return false;
    const char* id = phase["id"];
    for (unsigned i = 0; i < used; ++i) if (!strcmp(ids[i], id)) return false;
    ids[used++] = id;
  }
  return true;
}

int previewBindings(const String& body, String& output) {
  if (body.length() > MaxProfileBytes) return failure(output, 413, "Profile exceeds size limit");
  JsonDocument profile;
  if (!founderJson::readStrictObject(body, profile, MaxProfileDepth)) {
    return failure(output, 400, "Invalid portable profile role declarations");
  }
  JsonDocument result;
  const int code = buildBindingCandidates(profile.as<JsonObjectConst>(), result, output);
  if (code != 200) return code;
  if (!founderJson::writeBoundedObject(output, result, MaxProfileBytes)) {
    return failure(output, 503, "Profile binding preview unavailable");
  }
  return 200;
}

int previewImport(const String& body, String& output) {
  if (body.length() > MaxImportBytes) return failure(output, 413, "Profile request exceeds size limit");
  JsonDocument request;
  if (!founderJson::readStrictObject(body, request, MaxImportDepth) ||
      !allowedKeys(request.as<JsonObjectConst>(), {"profile", "sensor_bindings", "device_bindings", "expected_revision"}) ||
      !request["profile"].is<JsonObjectConst>() ||
      !request["sensor_bindings"].is<JsonObjectConst>() || !request["device_bindings"].is<JsonObjectConst>() ||
      !request["expected_revision"].is<uint32_t>()) {
    return failure(output, 400, "Invalid profile import request");
  }
  if (request["expected_revision"].as<uint32_t>() != founderEquipment::localRevision()) {
    return failure(output, 409, "Equipment changed; review the bindings again");
  }
  const auto profile = request["profile"].as<JsonObjectConst>();
  if (measureJson(profile) > MaxProfileBytes) return failure(output, 413, "Profile exceeds size limit");
  JsonDocument candidates;
  const int code = buildBindingCandidates(profile, candidates, output);
  if (code != 200) return code;
  const auto sensors = request["sensor_bindings"].as<JsonObjectConst>();
  const auto devices = request["device_bindings"].as<JsonObjectConst>();
  if (sensors.size() > MaxSensorRoles || devices.size() > founderEquipment::LocalDeviceCount) {
    return failure(output, 400, "Too many role bindings");
  }
  for (const auto item : sensors) {
    const auto role = candidates["sensor_roles"][item.key()].as<JsonObjectConst>();
    bool matched = false;
    for (const auto choice : role["candidates"].as<JsonArrayConst>()) matched |= choice["source"] == item.value();
    if (!item.value().is<const char*>() || !matched) return failure(output, 400, "Sensor binding is not available");
  }
  unsigned occupied = 0;
  for (const auto item : devices) {
    const auto role = candidates["device_roles"][item.key()].as<JsonObjectConst>();
    const unsigned slot = item.value().as<unsigned>();
    bool matched = false;
    for (const auto choice : role["candidates"].as<JsonArrayConst>()) matched |= choice["slot"] == item.value();
    if (!item.value().is<unsigned>() || slot >= founderEquipment::LocalDeviceCount ||
        !matched || (occupied & (1U << slot))) {
      return failure(output, 400, "Device binding is incompatible or duplicated");
    }
    occupied |= 1U << slot;
  }
  for (const auto role : profile["sensor_roles"].as<JsonObjectConst>()) {
    if (role.value()["required"].as<bool>() && sensors[role.key()].isNull()) {
      return failure(output, 400, "A required sensor role is unassigned");
    }
  }
  for (const auto role : profile["device_roles"].as<JsonObjectConst>()) {
    if (role.value()["required"].as<bool>() && devices[role.key()].isNull()) {
      return failure(output, 400, "A required device role is unassigned");
    }
  }
  candidates.clear();

  JsonDocument result;
  auto changes = result["changes"].to<JsonArray>();
  result["equipment_revision"] = request["expected_revision"];
  auto configuration = result["configuration"].to<JsonObject>();
  if (!founderEquipment::buildBackupConfiguration(configuration) || result.overflowed()) {
    return failure(output, 503, "Local equipment configuration unavailable");
  }
  configuration["expected_revision"] = request["expected_revision"];
  configuration["start_plans"] = false;
  const auto sensorRoles = profile["sensor_roles"].as<JsonObjectConst>();
  for (const auto item : profile["automation"].as<JsonObjectConst>()) {
    const auto automation = item.value().as<JsonObjectConst>();
    const auto binding = devices[item.key()];
    if (binding.isNull()) continue;

    JsonDocument translated;
    auto config = translated.to<JsonObject>();
    config.set(automation);
    // Portable integers may use a decimal point or exponent. Store the
    // validated values in the local equipment format as integer tokens.
    config["fallback_percent"] = static_cast<unsigned>(automation["fallback_percent"].as<double>());
    if (!automation["pulse_ms"].isUnbound()) {
      config["pulse_ms"] = static_cast<unsigned>(automation["pulse_ms"].as<double>());
      config["cooldown_s"] = static_cast<unsigned>(automation["cooldown_s"].as<double>());
    }
    auto rules = config["rules"].as<JsonArray>();
    for (JsonObject rule : rules) {
      const auto sensor = rule["sensor_role"].as<JsonString>();
      if (sensors[sensor].isNull()) {
        return failure(output, 400, "A rule references an unassigned sensor role");
      }
      rule["source"] = sensors[sensor];
      rule["signal"] = sensorRoles[sensor]["quantity"];
      rule["delay_s"] = static_cast<unsigned>(rule["delay_s"].as<double>());
      rule.remove("sensor_role");
    }
    if (translated.overflowed()) return failure(output, 503, "Translated rule unavailable");

    const unsigned slot = binding;
    JsonObject row;
    if (slot >= 5) {
      row = configuration["fan_ports"][slot - 5].as<JsonObject>();
    } else {
      char id[5];
      snprintf(id, sizeof(id), "dev%u", slot + 1);
      const auto equipment = configuration["equipment"].as<JsonArray>();
      for (JsonObject device : equipment) {
        if (device["id"] == id) {
          row = device;
          break;
        }
      }
    }
    if (row.isNull() || row["mode"] != "manual" || row["automation"]["rules"].size()) {
      return failure(output, 400, "Profile preview requires a manual device without existing rules");
    }
    auto change = changes.add<JsonObject>();
    change["role"] = item.key();
    for (const auto zone : profile["zones"].as<JsonObjectConst>()) {
      if (containsRole(zone.value()["devices"].as<JsonArrayConst>(), item.key())) {
        change["zone"] = zone.key();
        row["zone"] = zone.key();
        if (configuration["schema"].as<unsigned>() != 10) configuration["schema"] = 9;
      }
    }
    change["slot"] = slot;
    change["name"] = row["name"];
    change["rule_count"] = rules.size();
    row["mode"] = "automatic";
    row["automation"].set(config);
  }
  String message;
  if (result.overflowed()) return failure(output, 503, "Profile preview unavailable");
  if (!changes.size()) return failure(output, 400, "Profile does not configure a bound device");
  if (!founderEquipment::configure(configuration, message, true)) {
    return failure(output, 400, message.length() ? message.c_str() : "Local rule validation failed");
  }
  if (!founderJson::writeBoundedObject(output, result, founderEquipment::BackupMaxBytes)) {
    return failure(output, 503, "Profile preview unavailable");
  }
  return 200;
}
}  // namespace founderProfile
