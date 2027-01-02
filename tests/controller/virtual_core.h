#pragma once

#include "controller/strict_json.h"

// Host-only fixture. Only the fixed equipment below reaches the command parser.
namespace virtualCore {
constexpr char Equipment[] = R"({"cmd":"configure_equipment","equipment":[
  {"id":"dev1","profile":"fan_0_10v","name":"Vent","output":"0_10V_OUT_1","mode":"automatic",
   "automation":{"fallback_percent":20,"rules":[{"signal":"climate.temperature_c","source":"SHT4x@ch0/0x44",
    "direction":"lower","target":24,"band":4,"hysteresis":0.5,"delay_s":0}]}},
  {"id":"dev2","profile":"light_0_10v","name":"Light","output":"0_10V_OUT_2","mode":"automatic",
   "automation":{"fallback_percent":0,"rules":[{"signal":"distance.mm","source":"VL53L0X@ch0/0x29",
    "direction":"lower","target":300,"band":100,"hysteresis":5,"delay_s":0}]}}
]})";

// One physical module per fixture slot. A moved module can supply a new
// alias without changing an existing rule's exact source binding.
struct Module {
  const char* home;
  const char* other = nullptr;
  const char* connected = home;
  uint32_t connectedAt = 0;
};
enum ModuleId { Sht, Bosch, Scd, Veml, Ltr, Laser };
Module modules[] = {
    {"SHT4x@ch0/0x44"}, {"BME280@ch2/0x76"}, {"SCD41@ch1/0x62"},
    {"VEML7700@ch3/0x10"}, {"LTR390@ch4/0x53"}, {"VL53L0X@ch0/0x29", "VL53L0X@ch1/0x29"}};
constexpr ModuleId Providers[] = {Sht, Sht, Bosch, Scd, Veml, Ltr, Laser};
static_assert(sizeof(Providers) / sizeof(*Providers) == SIGNAL_COUNT, "Missing virtual source");

uint32_t elapsedMs = 0;
uint32_t earliestDelayed[SIGNAL_COUNT] = {};

const char* connection(JsonString requested, bool plug) {
  if (!requested || requested.size() != strlen(requested.c_str())) return "UNKNOWN_SOURCE";
  for (auto& module : modules) {
    for (const auto* port : {module.home, module.other}) {
      if (!port || strcmp(requested.c_str(), port)) continue;
      if (plug) {
        if (module.connected) return "ALREADY_CONNECTED";
        module.connected = port;
        module.connectedAt = elapsedMs;
      } else {
        if (module.connected != port) return "NOT_CONNECTED";
        module.connected = nullptr;
        // Match founderDevices::release. A lost range is retired immediately.
        // The other modules retain their last sample with its original age.
        if (&module == &modules[Laser]) signalRegistry_invalidate(SIGNAL_DISTANCE_MM);
      }
      return nullptr;
    }
  }
  return "UNKNOWN_SOURCE";
}

// Validate the entire sample before updating any signal. A late reply cannot
// cross a reconnection or replace a newer value (including an explicit loss).
const char* sample(JsonObjectConst readings, uint32_t ageMs = 0) {
  if (!readings.size()) return "EMPTY_SAMPLE";
  if (ageMs > elapsedMs) return "BEFORE_CONNECTION";
  const uint32_t acquiredAt = elapsedMs - ageMs;
  for (auto item : readings) {
    SignalId id;
    if (!signalRegistry_idFromName(item.key().c_str(), id) ||
        item.key().size() != strlen(signalRegistry_name(id))) return "UNKNOWN_SIGNAL";
    const auto& module = modules[Providers[id]];
    if (!module.connected) return "NOT_CONNECTED";
    if (acquiredAt < module.connectedAt) return "BEFORE_CONNECTION";
    if (ageMs && acquiredAt < earliestDelayed[id]) return "OUT_OF_ORDER";
    if (item.value().isNull() && !ageMs) continue;
    if (!item.value().is<double>()) return "INVALID_VALUE";
    const auto* range = physicalSignals::inputRange(module.connected, id);
    const auto& limits = range ? *range : physicalSignals::find(id)->mqtt;
    const double value = item.value().as<double>();
    if (!(limits.minimum <= value && value <= limits.maximum)) return "OUT_OF_RANGE";
    if (id == SIGNAL_DISTANCE_MM && std::floor(value) != value) return "INVALID_VALUE";
  }
  for (auto item : readings) {
    SignalId id;
    signalRegistry_idFromName(item.key().c_str(), id);
    earliestDelayed[id] = acquiredAt + 1;  // Reject late duplicates, even after an explicit loss.
    if (item.value().isNull()) signalRegistry_invalidate(id);
    else signalRegistry_publishAt(id, item.value().as<float>(), modules[Providers[id]].connected,
                                  uint32_t(nowMs) - ageMs);
  }
  return nullptr;
}

void updateCalendar() {
  const auto time = founderClock::calendarAt(testEpoch);
  minuteOfDay = time.minute;
  simulatedDateKey = time.dayKey;
}

const char* step(JsonObjectConst command) {
  if (command.size() != 1) return "ONE_ACTION_REQUIRED";
  const auto key = command.begin()->key();
  if (key.size() != strlen(key.c_str())) return "UNKNOWN_ACTION";
  if (command["status"].is<bool>() && command["status"].as<bool>()) return nullptr;
  if (command["advance_ms"].is<uint32_t>()) {
    uint32_t remaining = command["advance_ms"];
    if (!remaining || remaining > 3600000 || elapsedMs > 30UL * 86400000UL - remaining)
      return "TIME_OUT_OF_RANGE";
    while (remaining) {
      const auto delta = remaining > 1000 ? 1000 : remaining;
      nowMs += delta;
      testEpoch += (elapsedMs % 1000 + delta) / 1000;
      elapsedMs += delta;
      remaining -= delta;
      updateCalendar();
      founderApp::loop();
    }
    return nullptr;
  }
  if (command["sample"].is<JsonObjectConst>()) {
    if (const auto* error = sample(command["sample"])) return error;
  } else if (command["delayed_sample"].is<JsonObjectConst>()) {
    const auto delayed = command["delayed_sample"].as<JsonObjectConst>();
    if (delayed.size() != 2 || !delayed["age_ms"].is<uint32_t>() || !delayed["age_ms"].as<uint32_t>() ||
        !delayed["values"].is<JsonObjectConst>()) return "INVALID_DELAYED_SAMPLE";
    if (const auto* error = sample(delayed["values"], delayed["age_ms"])) return error;
  } else if (command["plug"].is<const char*>() || command["unplug"].is<const char*>()) {
    const bool plug = command["plug"].is<const char*>();
    if (const auto* error = connection(command[plug ? "plug" : "unplug"].as<JsonString>(), plug)) return error;
  } else if (command["pause"].is<bool>()) {
    if (!founderApp::setRest(command["pause"])) return "PAUSE_REJECTED";
  } else if (command["clock_synced"].is<bool>()) {
    clockReady = command["clock_synced"];
  } else {
    return "UNKNOWN_ACTION";
  }
  founderApp::loop();
  return nullptr;
}

void report(const char* error) {
  const auto status = statusJson();
  JsonDocument reply;
  reply["ok"] = !error;
  if (error) reply["error"] = error;
  reply["elapsed_ms"] = elapsedMs;
  reply["epoch_s"] = status["epoch_s"];
  reply["clock_synced"] = status["time_synced"];
  reply["pause"] = status["rest_mode"]["enabled"];
  auto connections = reply["connections"].to<JsonObject>();
  for (const auto& module : modules) {
    connections[module.home] = module.connected == module.home;
    if (module.other) connections[module.other] = module.connected == module.other;
  }
  auto signals = reply["signals"].to<JsonObject>();
  for (auto item : status["signals"].as<JsonArrayConst>()) {
    const auto* id = item["id"].as<const char*>();
    signals[id] = item;
    signals[id].remove("id");
  }
  auto outputs = reply["outputs"].to<JsonObject>();
  for (auto item : status["outputs"].as<JsonArrayConst>()) {
    if (item["assigned"] == true) outputs[item["id"].as<const char*>()] = item["percent"];
  }
  serializeJson(reply, std::cout);
  std::cout << std::endl;
}

int runSession() {
  updateCalendar();
  String response;
  if (!founderApp::command(Equipment, response) || !restMode_isEnabled()) {
    std::cerr << "Virtual equipment setup failed: " << response.c_str() << '\n';
    return 1;
  }
  founderApp::loop();
  constexpr size_t limit = 1024;
  std::string line;
  while (std::cin.peek() != EOF) {
    line.clear();
    char ch;
    while (std::cin.get(ch) && ch != '\n')
      if (line.size() <= limit) line.push_back(ch);
    JsonDocument request;
    if (line.size() > limit) report("LINE_TOO_LONG");
    else if (!founderJson::readStrictObject(line.data(), line.size(), request, 3)) report("INVALID_JSON");
    else report(step(request.as<JsonObjectConst>()));
  }
  return std::cin.bad() ? 1 : 0;
}
}  // namespace virtualCore
