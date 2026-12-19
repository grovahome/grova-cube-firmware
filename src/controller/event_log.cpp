#include "controller/event_log.h"

#include <ArduinoJson.h>
#include <cinttypes>
#include <cstdio>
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
  return reason && (!strcmp(reason, "POWER_ON") || !strcmp(reason, "EXTERNAL") ||
                    !strcmp(reason, "SOFTWARE") || !strcmp(reason, "DEEP_SLEEP") ||
                    !strcmp(reason, "SDIO"));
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
void observeExclusiveDemand(unsigned slot, const char* name, const founderAutomation::Config& config,
                            const founderAutomation::Decision& decision, uint32_t epoch) {
  if (config.demandPolicy == founderAutomation::DemandPolicy::Exclusive && decision.evaluated) {
    recorder.normalConflict(slot, name, !strcmp(decision.reason, "NORMAL_CONFLICT"), decision.evaluatedAt, epoch);
  }
}
void operation(bool paused) {
  recorder.operation(paused, millis(), epoch());
}
void overrideState(unsigned slot, const char* name, bool active, unsigned percent, uint32_t now, uint32_t epoch) {
  recorder.overrideState(slot, name, active, percent, now, epoch);
}
void observe(unsigned device, const char* name, const founderAutomation::Config& config,
             bool enabled, bool canRun) {
  const founderAutomation::ReadingAt read{uint32_t(millis())};
  recorder.observe(device, name, config, enabled, canRun, read.now, epoch(), read);
}
static void fillEvent(JsonObject row, const Event& e) {
  struct Kind {
    const char* name;
    const char* category;
    bool warning;
  };
  static constexpr Kind kinds[] = {
      {"BOOT", "system", false},
      {"CONFIGURATION_SAVED", "configuration", false},
      {"PAUSED", "operation", false},
      {"RELEASED", "operation", false},
      {"INPUT_LOST", "automation", true},
      {"INPUT_RECOVERED", "automation", false},
      {"BELOW_MINIMUM", "automation", true},
      {"ABOVE_MAXIMUM", "automation", true},
      {"LIMIT_CLEARED", "automation", false},
      {"FALLBACK_REQUIRED", "automation", true},
      {"FALLBACK_ACTIVE", "automation", true},
      {"FALLBACK_ENDED", "automation", false},
      {"OVERRIDE_ACTIVE", "operation", false},
      {"OVERRIDE_ENDED", "operation", false},
      {"NORMAL_CONFLICT", "automation", true},
      {"NORMAL_CONFLICT_ENDED", "automation", false},
      {"SOURCE_CHANGED", "automation", false},
  };
  static_assert(sizeof(kinds) / sizeof(*kinds) == unsigned(Type::Count),
                "Every event type needs a category");
  static constexpr const char* DeviceIds[Devices] = {
      "dev1", "dev2", "dev3", "dev4", "dev5", "FAN1", "FAN2"};
  row["sequence"] = e.sequence;
  const auto& kind = kinds[unsigned(e.type)];
  row["type"] = kind.name;
  row["category"] = kind.category;
  const char* resetReason = e.type == Type::Boot ? resetReasonName() : nullptr;
  const bool warning = kind.warning || (resetReason && !resetAllowsScheduleResume(resetReason));
  row["severity"] = warning ? "warning" : "info";
  if (resetReason) row["reset_reason"] = resetReason;
  row["uptime_ms"] = e.uptimeMs;
  if (e.epoch) {
    row["epoch_s"] = e.epoch;
  } else {
    row["epoch_s"] = nullptr;
  }
  if (e.device >= 0) {
    row["device"] = DeviceIds[e.device];
    row["name"] = e.name;
  }
  if (e.rule >= 0) {
    row["priority"] = e.rule + 1;
    row["source"] = e.source;
    row["signal"] = founderAutomation::quantityName(e.signal);
    row["unit"] = founderAutomation::quantityUnit(e.signal);
  }
  if (e.selectionReason) {
    row["selection_reason"] = e.selectionReason;
    row["primary_quality"] = e.primaryQuality;
  }
  if (e.hasLimit) row["limit"] = e.limit;
  if (e.hasValue) {
    row["value"] = e.value;
  } else {
    row["value"] = nullptr;
  }
  if (e.type == Type::InputLost) {
    row["input_state"] = e.inputState == 1 ? "MISSING" : e.inputState == 2 ? "STALE" : "INVALID";
  }
  if (e.type == Type::FallbackRequired || e.type == Type::FallbackActive || e.type == Type::OverrideActive) {
    row["percent"] = e.percent;
  }
  if (e.type == Type::ConfigurationSaved) {
    row["revision"] = e.revision;
  }
}

static bool writeSnapshot(String& output, founderJson::ObjectLayout layout, const Page* page = nullptr) {
  unsigned offset = 0;
  if (page && page->beforeSequence && page->beforeSequence <= recorder.total) {
    const uint64_t skipped = recorder.total - page->beforeSequence + 1;
    offset = skipped < recorder.count ? unsigned(skipped) : recorder.count;
  }
  const unsigned available = recorder.count - offset;
  const unsigned returned = page && page->limit < available ? page->limit : available;
  char header[160];
  const int length = snprintf(
      header, sizeof(header),
      "{\"event_log\":{\"volatile\":true,\"capacity\":%u,\"count\":%u,"
      "\"total\":%" PRIu64 ",\"overwritten\":%" PRIu64 ",\"events\":[",
      Capacity, recorder.count, recorder.total, recorder.total - recorder.count);
  if (length < 0 || size_t(length) >= sizeof(header)) return false;

  const bool members = layout == founderJson::ObjectLayout::Members;
  founderJson::BufferedWriter writer(output, members);
  if (writer.write(reinterpret_cast<const uint8_t*>(header), length) != size_t(length)) return false;
  JsonDocument document;
  auto row = document.to<JsonObject>();
  for (unsigned n = 0; n < returned; ++n) {
    if (n && !writer.write(',')) return false;
    // Clear the object while retaining its slot pool for the next event.
    row.clear();
    fillEvent(row, recorder.newest(offset + n));
    if (document.overflowed() || !serializeJson(document, writer)) return false;
  }
  if (page) {
    if (!writer.write(']')) return false;
    row.clear();
    row["returned_count"] = returned;
    if (page->bootSession && *page->bootSession) row["boot_session_id"] = page->bootSession;
    if (returned && returned < available) {
      row["next_before_sequence"] = recorder.newest(offset + returned - 1).sequence;
    } else {
      row["next_before_sequence"] = nullptr;
    }
    if (document.overflowed() || !writer.write(',')) return false;
    char metadata[128];
    const size_t bytes = serializeJson(document, metadata, sizeof(metadata));
    if (bytes < 2 || bytes >= sizeof(metadata) || metadata[bytes - 1] != '}') return false;
    return writer.write(reinterpret_cast<const uint8_t*>(metadata + 1), bytes - 1) == bytes - 1 &&
           writer.write('}') && writer.flush();
  }
  constexpr uint8_t Close[] = "]}}";
  const size_t closeLength = members ? 2 : 3;
  return writer.write(Close, closeLength) == closeLength && writer.flush();
}

bool snapshot(String& output) {
  String complete;
  if (!writeSnapshot(complete, founderJson::ObjectLayout::Whole)) return false;
  output = std::move(complete);
  return true;
}

bool snapshotPage(String& output, Page page) {
  String complete;
  if (!page.limit || page.limit > Capacity ||
      !writeSnapshot(complete, founderJson::ObjectLayout::Whole, &page)) return false;
  output = std::move(complete);
  return true;
}

bool appendJson(String& out) {
  return writeSnapshot(out, founderJson::ObjectLayout::Members);
}
}  // namespace founderEvents
