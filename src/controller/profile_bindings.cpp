#include "controller/profile_bindings.h"

#include <ArduinoJson.h>
#include <initializer_list>

#include "firmware_info.h"

#include "controller/app.h"
#include "controller/equipment.h"
#include "controller/json_response.h"

namespace founderProfile {
namespace {
constexpr unsigned MaxSensorRoles = 16;
constexpr uint8_t MaxProfileDepth = 5;
constexpr uint8_t MaxImportDepth = MaxProfileDepth + 1;
constexpr const char* Quantities[] = {
    "climate.temperature_c", "climate.humidity_pct", "climate.co2_ppm", "climate.pressure_hpa",
    "light.lux", "climate.air_vpd_kpa", "climate.dew_point_c", "climate.absolute_humidity_g_m3"};

bool jsonWhitespace(char byte) {
  return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

bool asciiDigit(char byte) { return byte >= '0' && byte <= '9'; }

const char* afterDigits(const char* cursor, const char* end) {
  while (cursor != end && asciiDigit(*cursor)) ++cursor;
  return cursor;
}

const char* jsonNumberEnd(const char* cursor, const char* end) {
  if (*cursor == '-') ++cursor;
  if (cursor == end || !asciiDigit(*cursor)) return nullptr;
  cursor = *cursor == '0' ? cursor + 1 : afterDigits(cursor, end);

  if (cursor != end && *cursor == '.') {
    const char* fraction = cursor + 1;
    cursor = afterDigits(fraction, end);
    if (cursor == fraction) return nullptr;
  }
  if (cursor != end && (*cursor == 'e' || *cursor == 'E')) {
    ++cursor;
    if (cursor != end && (*cursor == '+' || *cursor == '-')) ++cursor;
    const char* exponent = cursor;
    cursor = afterDigits(exponent, end);
    if (cursor == exponent) return nullptr;
  }
  if (cursor != end && !jsonWhitespace(*cursor) && *cursor != ',' && *cursor != ']' && *cursor != '}') {
    return nullptr;
  }
  return cursor;
}

int readHexQuad(const char*& cursor, const char* end) {
  if (end - cursor < 4) return -1;
  int value = 0;
  for (unsigned i = 0; i < 4; ++i) {
    const char byte = *cursor++;
    int digit;
    if (asciiDigit(byte)) digit = byte - '0';
    else if (byte >= 'a' && byte <= 'f') digit = byte - 'a' + 10;
    else if (byte >= 'A' && byte <= 'F') digit = byte - 'A' + 10;
    else return -1;
    value = value * 16 + digit;
  }
  return value;
}

const char* jsonEscapeEnd(const char* cursor, const char* end) {
  if (++cursor == end) return nullptr;
  switch (*cursor++) {
    case '"':
    case '\\':
    case '/':
    case 'b':
    case 'f':
    case 'n':
    case 'r':
    case 't':
      return cursor;
    case 'u':
      break;
    default:
      return nullptr;
  }
  const int unit = readHexQuad(cursor, end);
  if (unit < 0 || (unit >= 0xDC00 && unit <= 0xDFFF)) return nullptr;
  if (unit < 0xD800 || unit > 0xDBFF) return cursor;
  if (end - cursor < 2 || cursor[0] != '\\' || cursor[1] != 'u') return nullptr;
  cursor += 2;
  const int low = readHexQuad(cursor, end);
  return low >= 0xDC00 && low <= 0xDFFF ? cursor : nullptr;
}

const char* utf8ScalarEnd(const char* cursor, const char* end) {
  const auto lead = static_cast<uint8_t>(*cursor++);
  if (lead < 0x80) return cursor;
  if (lead < 0xC2 || lead > 0xF4) return nullptr;
  const size_t remaining = lead < 0xE0 ? 1 : lead < 0xF0 ? 2 : 3;
  if (size_t(end - cursor) < remaining) return nullptr;
  // These leading bytes constrain the first continuation of a Unicode scalar.
  const auto first = static_cast<uint8_t>(*cursor);
  if ((lead == 0xE0 && first < 0xA0) || (lead == 0xED && first > 0x9F) ||
      (lead == 0xF0 && first < 0x90) || (lead == 0xF4 && first > 0x8F)) return nullptr;
  for (size_t offset = 0; offset < remaining; ++offset) {
    if ((static_cast<uint8_t>(*cursor++) & 0xC0) != 0x80) return nullptr;
  }
  return cursor;
}

class ProfileRequestReader {
 public:
  explicit ProfileRequestReader(const String& body)
      : current_(body.c_str()), end_(current_ + body.length()), checkedThrough_(current_) {}

  int read() {
    if (current_ == end_) return -1;
    if (current_ < checkedThrough_) return static_cast<uint8_t>(*current_++);
    const char byte = *current_;
    if (inString_) {
      if (static_cast<uint8_t>(byte) < 0x20) return -1;
      if (byte == '\\') {
        const char* escapeEnd = jsonEscapeEnd(current_, end_);
        if (!escapeEnd) return -1;
        checkedThrough_ = escapeEnd;
      } else if (byte == '"') {
        inString_ = false;
        afterString_ = true;
      } else if (static_cast<uint8_t>(byte) >= 0x80) {
        const char* scalarEnd = utf8ScalarEnd(current_, end_);
        if (!scalarEnd) return -1;
        checkedThrough_ = scalarEnd;
      }
    } else if (!jsonWhitespace(byte)) {
      // Keep invalid bytes unread so the trailing-byte check also rejects them.
      if (byte == '\'' || (byte == ':' && !afterString_)) return -1;
      if (byte == ':') ++memberCount_;
      if (asciiDigit(byte) || byte == '-' || byte == '+' || byte == '.') {
        const char* numberEnd = jsonNumberEnd(current_, end_);
        if (!numberEnd) return -1;
        checkedThrough_ = numberEnd;
      }
      afterString_ = false;
      inString_ = byte == '"';
    }
    ++current_;
    return static_cast<uint8_t>(byte);
  }

  size_t memberCount() const { return memberCount_; }

  bool onlyWhitespaceRemains() const {
    for (const char* byte = current_; byte != end_; ++byte) {
      if (!jsonWhitespace(*byte)) return false;
    }
    return true;
  }

 private:
  const char* current_;
  const char* end_;
  const char* checkedThrough_;
  size_t memberCount_ = 0;
  bool inString_ = false;
  bool afterString_ = false;
};

size_t countObjectMembers(JsonVariantConst value) {
  if (value.is<JsonObjectConst>()) {
    const auto object = value.as<JsonObjectConst>();
    size_t count = object.size();
    for (const auto member : object) count += countObjectMembers(member.value());
    return count;
  }
  size_t count = 0;
  for (const auto item : value.as<JsonArrayConst>()) count += countObjectMembers(item);
  return count;
}

bool readProfileRequest(const String& body, JsonDocument& document, uint8_t depth) {
  ProfileRequestReader reader(body);
  // ArduinoJson merges duplicate keys. Count member separators outside strings
  // while reading and compare with the parsed tree, whose depth is bounded.
  return !deserializeJson(document, reader, DeserializationOption::NestingLimit(depth)) &&
         document.is<JsonObjectConst>() && reader.onlyWhitespaceRemains() &&
         reader.memberCount() == countObjectMembers(document.as<JsonVariantConst>());
}

int failure(String& output, int code, const char* text) {
  JsonDocument error;
  error["message"] = text;
  if (founderJson::writeBoundedObject(output, error, MaxProfileBytes)) return code;
  output = static_cast<const char*>(nullptr);
  return 503;
}

bool allowedKeys(JsonObjectConst object, std::initializer_list<const char*> keys) {
  for (const auto item : object) {
    bool allowed = false;
    for (const char* key : keys) allowed |= item.key() == key;
    if (!allowed) return false;
  }
  return true;
}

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

bool appendCandidates(JsonArray target, JsonArrayConst devices, const char* quantity, bool physical,
                      size_t& bytesRemaining) {
  for (const auto device : devices) {
    if (!device["source"].is<const char*>()) continue;
    bool matched = false;
    for (const auto signal : device["signals"].as<JsonArrayConst>()) {
      if (signal["id"] != quantity) continue;
      auto row = target.add<JsonObject>();
      row["source"] = device["source"];
      row["quality"] = signal["quality"];
      if (!chargeCandidate(row, bytesRemaining)) return false;
      matched = true;
      break;
    }
    if (physical && !matched && !strcmp(quantity, "climate.air_vpd_kpa") && !device["air_vpd_kpa"].isUnbound()) {
      auto row = target.add<JsonObject>();
      row["source"] = device["source"];
      row["quality"] = device["air_vpd_kpa"].isNull() ? "UNAVAILABLE" : "OK";
      if (!chargeCandidate(row, bytesRemaining)) return false;
    }
  }
  return true;
}
int buildBindingCandidates(JsonObjectConst profile, JsonDocument& result, String& output) {
  if (profile["format"] != "grova-application-profile" ||
      !integerInRange(profile["schema_version"], 1, 1) ||
      !profile["sensor_roles"].is<JsonObjectConst>() || !profile["device_roles"].is<JsonObjectConst>()) {
    return failure(output, 400, "Invalid portable profile role declarations");
  }
  if (!allowedKeys(profile, {"format", "schema_version", "id", "name",
        "description", "category", "author", "license", "version", "minimum_firmware_version",
        "sensor_roles", "device_roles", "automation", "safety_notes"}) ||
      !profile["automation"].is<JsonObjectConst>() || profile["automation"].size() > founderEquipment::LocalDeviceCount) {
    return failure(output, 400, "Unsupported profile fields or automation shape");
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
    return failure(output, 400, "Profile firmware requirement could not be verified");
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
    const auto quantity = role["quantity"];
    bool supported = false;
    for (const char* candidate : Quantities) supported |= quantity == candidate;
    if (!roleId(item.key()) || !roleShape(role) || !supported) {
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
  JsonDocument snapshot;
  if (sensors.size()) {
    String signals;
    if (!founderApp::signalsStatus(signals) || deserializeJson(snapshot, signals)) {
      return failure(output, 503, "Signal catalog unavailable");
    }
  }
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
    if (!appendCandidates(choices, snapshot["devices"].as<JsonArrayConst>(), quantity, true, candidateBytesRemaining) ||
        !appendCandidates(choices, snapshot["virtual_sensors"]["items"].as<JsonArrayConst>(), quantity, false,
                          candidateBytesRemaining)) {
      return failure(output, 503, "Profile binding preview unavailable");
    }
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

int previewBindings(const String& body, String& output) {
  if (body.length() > MaxProfileBytes) return failure(output, 413, "Profile exceeds size limit");
  JsonDocument profile;
  if (!readProfileRequest(body, profile, MaxProfileDepth)) {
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
  if (!readProfileRequest(body, request, MaxImportDepth) ||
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

  JsonDocument snapshot;
  {
    String backup;
    if (!founderEquipment::backup(backup) || deserializeJson(snapshot, backup)) {
      return failure(output, 503, "Local equipment configuration unavailable");
    }
  }
  auto configuration = snapshot["configuration"].as<JsonObject>();
  configuration["expected_revision"] = request["expected_revision"];
  configuration["start_plans"] = false;
  JsonDocument result;
  auto changes = result["changes"].to<JsonArray>();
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
      for (JsonObject device : configuration["equipment"].as<JsonArray>()) {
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
    change["slot"] = slot;
    change["name"] = row["name"];
    change["rule_count"] = rules.size();
    row["mode"] = "automatic";
    row["automation"].set(config);
  }
  String message;
  if (snapshot.overflowed() || result.overflowed()) return failure(output, 503, "Profile preview unavailable");
  if (!changes.size()) return failure(output, 400, "Profile does not configure a bound device");
  if (!founderEquipment::configure(configuration, message, true)) {
    return failure(output, 400, message.length() ? message.c_str() : "Local rule validation failed");
  }
  result["equipment_revision"] = request["expected_revision"];
  result["configuration"].set(configuration);
  if (!founderJson::writeBoundedObject(output, result, founderEquipment::BackupMaxBytes)) {
    return failure(output, 503, "Profile preview unavailable");
  }
  return 200;
}
}  // namespace founderProfile
