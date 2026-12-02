#include "controller/event_log.h"

#include <ArduinoJson.h>
#include <cstring>
#include <utility>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_system.h>
#endif

#include "controller/automation.h"
#include "controller/event_log_policy.h"
#include "controller/json_response.h"
#include "modules/time_sync.h"
namespace founderEvents {
static Recorder recorder;
const char* resetReasonName() {
#ifdef ARDUINO_ARCH_ESP32
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWER_ON";
    case ESP_RST_EXT: return "EXTERNAL";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INTERRUPT_WATCHDOG";
    case ESP_RST_TASK_WDT: return "TASK_WATCHDOG";
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_DEEPSLEEP: return "DEEP_SLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    default: break;
  }
#endif
  return "UNKNOWN";
}
bool resetAllowsScheduleResume(const char* reason) {
  return strcmp(reason, "PANIC") != 0 && strcmp(reason, "BROWNOUT") != 0 &&
         strcmp(reason, "INTERRUPT_WATCHDOG") != 0 && strcmp(reason, "TASK_WATCHDOG") != 0 &&
         strcmp(reason, "WATCHDOG") != 0;
}
static uint32_t epoch() {
  return isTimeSynced() ? getEpochSeconds() : 0;
}
void begin() {
  recorder.begin(millis(), epoch());
}
void configuration(uint32_t revision) {
  recorder.configuration(revision, millis(), epoch());
}
void operation(bool paused) {
  recorder.operation(paused, millis(), epoch());
}
void observe(unsigned device, const char* name, const founderAutomation::Config& config,
             bool enabled, bool canRun) {
  recorder.observe(device, name, config, enabled, canRun, millis(), epoch(),
                   founderAutomation::read);
}
static void buildSnapshot(JsonDocument& root) {
  static const char* types[] = {
      "BOOT",          "CONFIGURATION_SAVED", "PAUSED",          "RELEASED",
      "INPUT_LOST",    "INPUT_RECOVERED",     "BELOW_MINIMUM",   "ABOVE_MAXIMUM",
      "LIMIT_CLEARED", "FALLBACK_REQUIRED",   "FALLBACK_ACTIVE", "FALLBACK_ENDED"};
  auto log = root["event_log"].to<JsonObject>();
  log["volatile"] = true;
  log["capacity"] = Capacity;
  log["count"] = recorder.count;
  log["total"] = recorder.total;
  log["overwritten"] = recorder.total - recorder.count;
  auto rows = log["events"].to<JsonArray>();
  for (unsigned n = 0; n < recorder.count; ++n) {
    const auto& e = recorder.newest(n);
    auto row = rows.add<JsonObject>();
    row["sequence"] = e.sequence;
    row["type"] = types[unsigned(e.type)];
    if (e.type == Type::Boot) row["reset_reason"] = resetReasonName();
    row["uptime_ms"] = e.uptimeMs;
    if (e.epoch) {
      row["epoch_s"] = e.epoch;
    } else {
      row["epoch_s"] = nullptr;
    }
    if (e.device >= 0) {
      char id[6];
      snprintf(id, sizeof(id), e.device < 5 ? "dev%u" : "FAN%u",
               e.device < 5 ? e.device + 1 : e.device - 4);
      row["device"] = id;
      row["name"] = e.name;
    }
    if (e.rule >= 0) {
      row["priority"] = e.rule + 1;
      row["source"] = e.source;
      row["signal"] = founderAutomation::quantityName(e.signal);
      row["unit"] = founderAutomation::quantityUnit(e.signal);
    }
    if (e.hasLimit) {
      row["limit"] = e.limit;
    }
    if (e.hasValue) {
      row["value"] = e.value;
    } else {
      row["value"] = nullptr;
    }
    if (e.type == Type::InputLost) {
      row["input_state"] = e.inputState == 1 ? "MISSING" : e.inputState == 2 ? "STALE" : "INVALID";
    }
    if (e.type == Type::FallbackRequired || e.type == Type::FallbackActive) {
      row["percent"] = e.percent;
    }
    if (e.type == Type::ConfigurationSaved) {
      row["revision"] = e.revision;
    }
  }
}

bool snapshot(String& output) {
  JsonDocument root;
  buildSnapshot(root);
  String complete;
  if (root.overflowed() || !complete.reserve(measureJson(root)) ||
      !founderJson::appendObject(complete, root)) return false;
  output = std::move(complete);
  return true;
}

bool appendJson(String& out) {
  JsonDocument root;
  buildSnapshot(root);
  return founderJson::appendObject(out, root, founderJson::ObjectLayout::Members);
}
}  // namespace founderEvents
