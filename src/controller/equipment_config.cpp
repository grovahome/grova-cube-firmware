#include "controller/equipment_config.h"

#include "controller/automation.h"
#include "controller/equipment_values.h"
#include "controller/json_response.h"
#include "controller/outputs.h"
#include "controller/profile_bindings.h"
#include "controller/storage_checksum.h"
#include "controller/strict_json.h"

namespace founderEquipment {

static constexpr unsigned MaxConfigurationSchema = 10;

bool supportedConfigurationSchema(JsonVariantConst value) {
  const unsigned schema = value | 0U;
  return value.is<unsigned>() && schema >= 1 && schema <= MaxConfigurationSchema;
}

bool usesBudget(const Device (&rows)[Count]) {
  for (const auto& row : rows) if (row.dailyLimitMs) return true;
  return false;
}

static bool parseZone(JsonObjectConst root, JsonVariantConst value, bool automatic, ZoneId& zone, String& error) {
  zone[0] = 0;
  if (value.isUnbound()) return true;
  const auto name = value.as<JsonString>();
  if (!automatic || (!root["schema"].isUnbound() && root["schema"] != 9 && root["schema"] != 10) ||
      !name || name.size() >= sizeof(zone) || !founderProfile::validZoneId(name)) {
    error = "Expected one valid zone per assigned automatic device";
    return false;
  }
  strcpy(zone, name.c_str());
  return true;
}

static bool parseAutomation(JsonObjectConst root, JsonObjectConst row, founderAutomation::Config& next, uint8_t& role,
                            bool analog, bool pulse, unsigned maximum, String& error,
                            bool allowClimateSignals = false) {
  if (!row["fan_role"].isNull()) {
    const auto value = row["fan_role"].as<JsonString>();
    if (value == "circulation") {
      role = 0;
    } else if (value == "intake") {
      role = 1;
    } else if (value == "exhaust") {
      role = 2;
    } else {
      error = "Invalid fan function";
      return false;
    }
  }
  if (!founderAutomation::parse(row["automation"], next, analog, pulse, maximum, error, allowClimateSignals)) return false;
  if (next.demandPolicy == founderAutomation::DemandPolicy::Branches &&
      !root["schema"].isUnbound() && root["schema"] != 10) {
    error = "Branch actions require equipment schema 10";
    return false;
  }
  return true;
}

static const char* roleName(unsigned role) {
  return role == 1 ? "intake" : role == 2 ? "exhaust" : "circulation";
}

void appendAutomation(JsonObject row, const founderAutomation::Config& config, uint8_t role,
                      bool fan, bool pulse) {
  founderAutomation::append(row, config);
  if (fan) {
    row["fan_role"] = roleName(role);
  }
  if (pulse) {
    row["automation"]["pulse_ms"] = config.pulseMs;
    row["automation"]["cooldown_s"] = config.cooldownSeconds;
  }
}

static bool parseMode(JsonVariantConst value, bool& automatic, String& error) {
  if (value.isNull()) {
    return true;
  }
  const auto mode = value.as<JsonString>();
  if (mode != "manual" && mode != "scheduled" && mode != "automatic") {
    error = "Expected manual or automatic fan mode";
    return false;
  }
  automatic = mode == "automatic";
  return true;
}

bool clockLossCandidate(const founderAutomation::Config& config, bool timed) {
  return !timed && config.count && !founderAutomation::conditionRequiresCalendar(config.condition);
}

static bool parseClockLoss(JsonVariantConst value, bool candidate, bool& enabled, String& error) {
  if (!value.isNull() && !value.is<bool>()) {
    error = "Invalid clock-loss setting";
    return false;
  }
  enabled = value | false;
  if (enabled && !candidate) {
    error = "Clock-loss operation requires an enabled continuous sensor configuration without calendar conditions";
    return false;
  }
  return true;
}

static bool parsePlan(JsonVariantConst value, founderSchedule::Plan& plan, const Profile& profile,
                      unsigned maxRuntime, String& error) {
  if (value.isNull()) {
    return true;  // Existing configurations remain manual.
  }
  if (!value.is<JsonObjectConst>() || !value["enabled"].is<bool>() ||
      !value["slots"].is<JsonArrayConst>() || value["slots"].size() > founderSchedule::MaxSlots) {
    error = "Invalid daily plan";
    return false;
  }
  plan.enabled = value["enabled"];
  if (!value["since_token"].isNull()) {
    if (!value["since_token"].is<uint32_t>()) {
      error = "Invalid plan baseline";
      return false;
    }
    plan.sinceToken = value["since_token"];
    // The runtime cursor is excluded from the portable release fingerprint.
    // Only the waiting-for-time sentinel may lack a valid calendar day.
    if (profile.timed && plan.sinceToken != UINT32_MAX && !validPlanToken(plan.sinceToken)) {
      error = "Invalid plan baseline";
      return false;
    }
  }
  if (!value["catch_up_minutes"].isNull()) {
    if (!profile.timed || !value["catch_up_minutes"].is<unsigned>() ||
        value["catch_up_minutes"].as<unsigned>() > 60) {
      error = "Catch-up applies only to pulse devices, 0..60 minutes";
      return false;
    }
    plan.catchUpMinutes = value["catch_up_minutes"];
  }
  if (!value["interval"].isNull()) {
    auto v = value["interval"];
    auto& i = plan.interval;
    if (!v.is<JsonObjectConst>() || !v["every_minutes"].is<unsigned>() ||
        v["every_minutes"].as<unsigned>() > 1440 || !v["anchor_minute"].is<unsigned>() ||
        v["anchor_minute"].as<unsigned>() >= 1440) {
      error = "Invalid repeating interval";
      return false;
    }
    i.enabled = true;
    i.everyMinutes = v["every_minutes"];
    i.anchor = v["anchor_minute"];
    if (profile.timed) {
      if (!v["runtime_ms"].is<unsigned>() || v["runtime_ms"].as<unsigned>() > maxRuntime) {
        error = "Invalid interval pulse";
        return false;
      }
      i.runtimeMs = v["runtime_ms"];
    } else {
      if (!v["duration_minutes"].is<unsigned>() || v["duration_minutes"].as<unsigned>() > 1440 ||
          !v["percent"].is<unsigned>() || v["percent"].as<unsigned>() > 100 ||
          (!profile.analog && v["percent"].as<unsigned>() != 100)) {
        error = "Invalid interval duration/percent";
        return false;
      }
      i.durationMinutes = v["duration_minutes"];
      i.percent = v["percent"];
    }
  }
  for (JsonObjectConst item : value["slots"].as<JsonArrayConst>()) {
    if (!item["start_minute"].is<unsigned>() || item["start_minute"].as<unsigned>() >= 1440) {
      error = "Invalid start time";
      return false;
    }
    auto& slot = plan.slots[plan.count++];
    slot.start = item["start_minute"];
    if (profile.timed) {
      if (!item["runtime_ms"].is<unsigned>() ||
          item["runtime_ms"].as<unsigned>() > maxRuntime || !item["end_minute"].isNull() ||
          !item["percent"].isNull()) {
        error = "Invalid pulse plan";
        return false;
      }
      slot.runtimeMs = item["runtime_ms"];
    } else {
      if (!item["end_minute"].is<unsigned>() || item["end_minute"].as<unsigned>() > 1440 ||
          !item["percent"].is<unsigned>() || item["percent"].as<unsigned>() > 100 ||
          (!profile.analog && item["percent"].as<unsigned>() != 100) ||
          !item["runtime_ms"].isNull()) {
        error = "Invalid on/off window";
        return false;
      }
      slot.end = item["end_minute"];
      slot.percent = item["percent"];
    }
  }
  if (!founderSchedule::valid(plan, profile.timed, maxRuntime)) {
    error = "Daily plan is empty, overlapping or exceeds runtime limits";
    return false;
  }
  return true;
}

void appendPlan(JsonObject row, const founderSchedule::Plan& plan, bool timed) {
  auto p = row["plan"].to<JsonObject>();
  p["enabled"] = plan.enabled;
  if (timed) {
    p["catch_up_minutes"] = plan.catchUpMinutes;
    p["since_token"] = plan.sinceToken;
  }
  if (plan.interval.enabled) {
    const auto& i = plan.interval;
    auto v = p["interval"].to<JsonObject>();
    v["anchor_minute"] = i.anchor;
    v["every_minutes"] = i.everyMinutes;
    if (timed) {
      v["runtime_ms"] = i.runtimeMs;
    } else {
      v["duration_minutes"] = i.durationMinutes;
      v["percent"] = i.percent;
    }
  }
  auto slots = p["slots"].to<JsonArray>();
  for (unsigned n = 0; n < plan.count; ++n) {
    const auto& s = plan.slots[n];
    auto item = slots.add<JsonObject>();
    item["start_minute"] = s.start;
    if (timed) {
      item["runtime_ms"] = s.runtimeMs;
    } else {
      item["end_minute"] = s.end;
      item["percent"] = s.percent;
    }
  }
}

bool parseFans(JsonObjectConst root, FanPort (&next)[2], String& error) {
  if (root["fan_ports"].isNull()) {
    return true;
  }
  if (!root["fan_ports"].is<JsonArrayConst>() || root["fan_ports"].size() != 2) {
    error = "Expected two fixed fan ports";
    return false;
  }
  for (unsigned i = 0; i < 2; ++i) {
    auto row = root["fan_ports"][i];
    const char* name = completeText(row["name"]);
    if (!row["enabled"].is<bool>() || !cleanText(name, 39)) {
      error = "Invalid fan port configuration";
      return false;
    }
    next[i].enabled = row["enabled"];
    strcpy(next[i].name, name);
    next[i].automatic = false;
    next[i].automation = founderAutomation::Config{};
    next[i].role = 0;
    if (!parseAutomation(root, row.as<JsonObjectConst>(), next[i].automation, next[i].role, true, false,
                         0, error, true)) {
      return false;
    }
    next[i].plan = {};
    if (!parseMode(row["mode"], next[i].automatic, error) ||
        !parsePlan(row["plan"], next[i].plan, *profile("fan_0_10v"), 0, error)) {
      return false;
    }
    if (next[i].automatic && next[i].plan.enabled) {
      error = "Automatic fans cannot use a manual daily plan";
      return false;
    }
    if (!parseZone(root, row["zone"], next[i].enabled && next[i].automatic, next[i].zone, error)) return false;
    if (!parseClockLoss(row[ContinueOnClockLoss],
                        next[i].enabled && next[i].automatic && clockLossCandidate(next[i].automation, false),
                        next[i].continueOnClockLoss, error)) return false;
  }
  return true;
}

bool parseDevices(JsonObjectConst root, Device (&next)[Count], String& error) {
  if (!root["equipment"].is<JsonArrayConst>() || root["equipment"].size() > Count) {
    error = "Expected equipment array, max 5 devices";
    return false;
  }
  bool used[5] = {};
  bool slots[Count] = {};
  for (JsonObjectConst row : root["equipment"].as<JsonArrayConst>()) {
    const char* id = completeText(row["id"]);
    const char* type = completeText(row["profile"]);
    const char* name = completeText(row["name"]);
    const char* output = completeText(row["output"]);
    if (!id || !type || !name || !output) {
      error = "Missing device identity, profile, name or output";
      return false;
    }
    const int i = slot(id);
    const Profile* p = profile(type);
    const int out = channelIndex(output);
    if (i < 0 || slots[i] || !p || out < 0 || used[out] || !cleanText(name, 39)) {
      error = "Unknown profile/channel, duplicate assignment or invalid name";
      return false;
    }
    if (channels()[out].analog != p->analog ||
        (p->kind == Kind::PwmLight && !founderOutputs::ledCapable(out))) {
      error = "Device requires a different output capability";
      return false;
    }
    Device& device = next[i];
    device.profile = p;
    device.output = out;
    strcpy(device.name, name);
    if (!p->analog) {
      if (!row["voltage"].is<unsigned>() ||
          row["voltage"].as<unsigned>() != channels()[out].voltage) {
        error = "Device voltage must match the selected 5V/12V supply";
        return false;
      }
      device.voltage = row["voltage"];
    } else if (!row["voltage"].isNull()) {
      error = "0-10V is a control signal; it does not supply the device";
      return false;
    }
    if (p->timed) {
      unsigned maximum = p->maxRuntimeMs;
      if (!row["max_runtime_ms"].isNull()) {
        if (!row["max_runtime_ms"].is<unsigned>()) {
          error = "Invalid maximum runtime";
          return false;
        }
        maximum = row["max_runtime_ms"];
      }
      if (!maximum || maximum > p->maxRuntimeMs) {
        error = "Maximum runtime exceeds the device protection limit";
        return false;
      }
      device.maxRuntime = maximum;
      const auto limit = row["max_daily_runtime_ms"];
      if (!limit.isUnbound()) {
        if (!limit.is<uint32_t>() || !limit.as<uint32_t>() || limit.as<uint32_t>() > DayMs) {
          error = "Invalid daily pump runtime limit";
          return false;
        }
        device.dailyLimitMs = limit.as<uint32_t>();
      }
    } else if (!row["max_runtime_ms"].isNull() || !row["max_daily_runtime_ms"].isUnbound()) {
      error = "Runtime applies only to timed devices";
      return false;
    }
    if (p->timed) {
      device.automation.pulseMs = device.maxRuntime < 1000 ? device.maxRuntime : 1000;
    }
    const bool fan = p->kind == Kind::SwitchedFan || p->kind == Kind::AnalogFan;
    if (!parseMode(row["mode"], device.automatic, error) || (!fan && !row["fan_role"].isNull()) ||
        !parseAutomation(root, row, device.automation, device.role, p->analog, p->timed,
                         device.maxRuntime, error, p->kind == Kind::AnalogFan)) {
      return false;
    }
    if (!parsePlan(row["plan"], device.plan, *p, device.maxRuntime, error)) {
      return false;
    }
    if (p->kind == Kind::PwmLight &&
        ((!row["mode"].isNull() && row["mode"].as<JsonString>() != "manual") ||
         device.plan.enabled || device.plan.count || device.plan.interval.enabled || device.automation.count)) {
      error = "12V PWM LEDs require manual operation without plans or rules";
      return false;
    }
    if (device.automatic && device.plan.enabled) {
      error = "Automatic fans cannot use a manual daily plan";
      return false;
    }
    if (!parseZone(root, row["zone"], device.automatic, device.zone, error)) return false;
    if (!parseClockLoss(row[ContinueOnClockLoss],
                        device.automatic && clockLossCandidate(device.automation, p->timed),
                        device.continueOnClockLoss, error)) return false;
    used[out] = true;
    slots[i] = true;
    if (!row["power_output"].isNull()) {
      const char* powerOutput = completeText(row["power_output"]);
      if (!p->optionalPower || !powerOutput ||
          !row["power_voltage"].is<unsigned>()) {
        error = "This profile does not support a switched power companion";
        return false;
      }
      const int power = channelIndex(powerOutput);
      if (power < 0 || used[power] || channels()[power].analog ||
          row["power_voltage"].as<unsigned>() != channels()[power].voltage) {
        error = "Invalid or occupied power output / wrong supply voltage";
        return false;
      }
      device.power = power;
      device.voltage = row["power_voltage"];
      used[power] = true;
    } else if (!row["power_voltage"].isNull()) {
      error = "Power voltage needs a power output";
      return false;
    }
  }
  return true;
}

void appendConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
                         uint32_t version, JsonObject root) {
  unsigned schema = 1;
  bool zoned = false, branched = false;
  bool usesSourcePolicy = false;
  bool clockLossConfigured = false;
  const auto addClockLoss = [&](JsonObject row, bool enabled) {
    if (!enabled) return;
    clockLossConfigured = true;
    row[ContinueOnClockLoss] = true;
  };
  const auto requireSchema = [&](const founderAutomation::Config& config) {
    for (unsigned n = 0; n < config.count; ++n) {
      const auto& rule = config.rules[n];
      if (rule.sourcePolicy) usesSourcePolicy = true;
      if (rule.curveHysteresis || rule.curveSlew) schema = 5;
      else if (schema < 4 && rule.curveCount) schema = 4;
    }
    if (config.demandPolicy == founderAutomation::DemandPolicy::Branches) branched = true;
    if (schema < 3 && config.demandPolicy != founderAutomation::DemandPolicy::Highest) schema = 3;
    if (schema == 1 && config.condition.count) schema = 2;
  };
  root["revision"] = version;
  auto fans = root["fan_ports"].to<JsonArray>();
  for (const auto& fan : nextFans) {
    auto row = fans.add<JsonObject>();
    row["enabled"] = fan.enabled;
    row["name"] = fan.name;
    if (*fan.zone) {
      row["zone"] = fan.zone;
      zoned = true;
    }
    row["mode"] = fan.automatic ? "automatic" : fan.plan.enabled ? "scheduled" : "manual";
    addClockLoss(row, fan.continueOnClockLoss);
    appendAutomation(row, fan.automation, fan.role, true, false);
    requireSchema(fan.automation);
    appendPlan(row, fan.plan, false);
  }
  JsonArray list = root["equipment"].to<JsonArray>();
  for (unsigned i = 0; i < Count; ++i) {
    if (next[i].profile) {
      auto row = list.add<JsonObject>();
      char id[5];
      snprintf(id, sizeof(id), "dev%u", i + 1);
      row["id"] = id;
      row["profile"] = next[i].profile->id;
      row["name"] = next[i].name;
      if (*next[i].zone) {
        row["zone"] = next[i].zone;
        zoned = true;
      }
      row["output"] = channels()[next[i].output].id;
      row["mode"] = next[i].automatic ? "automatic" : next[i].plan.enabled ? "scheduled" : "manual";
      addClockLoss(row, next[i].continueOnClockLoss);
      requireSchema(next[i].automation);
      appendAutomation(
          row, next[i].automation, next[i].role,
          next[i].profile->kind == Kind::SwitchedFan || next[i].profile->kind == Kind::AnalogFan,
          next[i].profile->timed);
      appendPlan(row, next[i].plan, next[i].profile->timed);
      if (!next[i].profile->analog) {
        row["voltage"] = next[i].voltage;
      }
      if (next[i].profile->timed) {
        row["max_runtime_ms"] = next[i].maxRuntime;
        if (next[i].dailyLimitMs) row["max_daily_runtime_ms"] = next[i].dailyLimitMs;
      }
      if (next[i].power >= 0) {
        row["power_output"] = channels()[next[i].power].id;
        row["power_voltage"] = next[i].voltage;
      }
    }
  }
  root["schema"] = branched ? 10 : zoned ? 9 : usesSourcePolicy ? 8 : usesBudget(next) ? 7 : clockLossConfigured ? 6 : schema;
}

// Keep the record valid JSON for older readers. Use the space previously
// occupied by the two derived fan readiness flags for the first member.
using ConfigurationHeader = char[sizeof("{\"_fnv1\":\"00000000\",")];
constexpr size_t HeaderBytes = sizeof(ConfigurationHeader) - 1;
static bool configurationHeader(ConfigurationHeader& header, uint32_t checksum) {
  return snprintf(header, sizeof(header), "{\"_fnv1\":\"%08lx\",",
                  static_cast<unsigned long>(checksum)) == static_cast<int>(HeaderBytes);
}

bool serializeConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
                            uint32_t version, String& bytes) {
  JsonDocument root;
  appendConfiguration(next, nextFans, version, root.to<JsonObject>());
  if (root.overflowed()) return false;
  founderStorage::ChecksumWriter checksum;
  const size_t payload = serializeJson(root, checksum);
  const size_t length = payload + HeaderBytes - 1;
  ConfigurationHeader header;
  bytes = "";
  return payload >= 2 && length <= founderAutomation::ConfigMaxBytes &&
         configurationHeader(header, checksum.value) && bytes.reserve(length) &&
         bytes.concat(header, HeaderBytes) &&
         founderJson::appendObject(bytes, root, founderJson::ObjectLayout::Members) &&
         bytes.concat('}') && bytes.length() == length;
}

bool decodeConfiguration(char* bytes, size_t size, JsonDocument& configuration) {
  const char* json = bytes;
  size_t length = size;
  constexpr char prefix[] = "{\"_fnv1\":";
  if (size > HeaderBytes && !memcmp(json, prefix, sizeof(prefix) - 1)) {
    const auto hash = founderStorage::bytesChecksum(json + HeaderBytes, size - HeaderBytes,
                                                   founderStorage::bytesChecksum("{", 1));
    ConfigurationHeader expected;
    if (!configurationHeader(expected, hash) || memcmp(json, expected, HeaderBytes)) return false;
    // Restore the opening brace in the private read buffer after verification.
    bytes[HeaderBytes - 1] = '{';
    json += HeaderBytes - 1;
    length -= HeaderBytes - 1;
  }
  // A damaged or relocated checksum key must not qualify as a legacy record.
  return founderJson::readStrictObject(json, length, configuration) &&
         founderJson::allowedKeys(configuration.as<JsonObjectConst>(),
                                  {"revision", "fan_ports", "equipment", "schema"});
}
}  // namespace founderEquipment
