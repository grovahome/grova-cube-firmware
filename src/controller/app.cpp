#include "controller/app.h"
#include "controller/dashboard_layout.h"

#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <algorithm>
#include <utility>

#include "boards/grova_core_s3.h"
#include "device_identity.h"
#include "firmware_info.h"
#include "controller/automation.h"
#include "controller/clock.h"
#include "controller/devices.h"
#include "controller/display.h"
#include "controller/equipment.h"
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/json_response.h"
#include "controller/strict_json.h"
#include "controller/i2c_bus.h"
#include "controller/network.h"
#include "controller/outputs.h"
#include "controller/rtc.h"
#include "controller/timed_digital.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "modules/command_deadline.h"
#include "modules/fan.h"
#include "modules/fan_control.h"
#include "modules/fan_policy.h"
#include "modules/rest_mode.h"
#include "modules/signal_registry.h"
#include "modules/time_sync.h"
#include "modules/wifi_ota.h"
static Preferences prefs;
static char bootSessionId[17]{};
static bool settingsReady = false;
static bool climateInputsOk = true, targetsOk = true;
struct Targets {
  uint32_t version = 1;
  float temperature = 23, humidity = 65;
};
static Targets targets;
struct ClimateInputs {
  uint32_t version = 1;
  char temperature[40] = {};
  char humidity[40] = {};
};
static ClimateInputs climateInputs;

static bool climateInputsValid(const ClimateInputs& stored) {
  if (stored.version != 1) {
    return false;
  }
  const size_t temperatureLength = strnlen(stored.temperature, sizeof(stored.temperature));
  const size_t humidityLength = strnlen(stored.humidity, sizeof(stored.humidity));
  return (!temperatureLength && !humidityLength) ||
         (founderDevices::validSourceId(stored.temperature, temperatureLength) &&
          founderDevices::validSourceId(stored.humidity, humidityLength));
}
static char identity[32];
float getTargetTemp() {
  return targets.temperature;
}
float getTargetHum() {
  return targets.humidity;
}
namespace founderApp {
static RecentCommandIds recent;
struct OutputCommandReservation {
  char id[CommandIdMaxBytes + 1] = {};
  uint32_t expiry = 0;
};
static OutputCommandReservation outputCommands[16];
static uint32_t latestOutputCommandEpoch = 0;
static uint32_t lastLoopUs = 0, maxLoopUs = 0, maxLoopStageUs = 0;
static LoopStage maxLoopStage = LoopStage::Count;
static constexpr const char* LoopStageNames[] = {
    "wifi_ota", "sensors", "clock", "display_input", "web", "serial", "mqtt", "control"
};
static_assert(sizeof(LoopStageNames) / sizeof(*LoopStageNames) == unsigned(LoopStage::Count),
              "Each measured loop stage needs a name");
static uint32_t maxStageDurations[unsigned(LoopStage::Count)] = {};
static struct {
  bool measured = false, flushOk = false;
  uint32_t renderUs = 0, flushUs = 0, maxRenderUs = 0, maxFlushUs = 0;
} oledFrameTiming;
static constexpr const char* HistoryRouteNames[] = {"live", "daily", "weekly", "monthly", "summary"};
static_assert(sizeof(HistoryRouteNames) / sizeof(*HistoryRouteNames) == unsigned(HistoryRoute::Count),
              "Each history route needs a name");
static constexpr const char* PreviewRouteNames[] = {
  "automation_saved", "automation_draft", "profile_bindings", "profile_import", "climate_score"
};
static_assert(sizeof(PreviewRouteNames) / sizeof(*PreviewRouteNames) == unsigned(PreviewRoute::Count),
              "Each preview route needs a name");
static constexpr const char* SnapshotRouteNames[] = {
  "events", "signals", "equipment_configuration", "virtual_sensor_configuration", "dashboard_layout"
};
static_assert(sizeof(SnapshotRouteNames) / sizeof(*SnapshotRouteNames) == unsigned(SnapshotRoute::Count),
              "Each snapshot route needs a name");
struct HttpResponseTiming {
  HttpResponseSample last{};
  uint32_t maxBytes = 0, maxBuildUs = 0, maxSendUs = 0;
  uint32_t responseCount = 0, unavailableCount = 0, sendFailureCount = 0;

  void record(const HttpResponseSample& response) {
    last = response;
    maxBytes = std::max(maxBytes, response.bytes);
    maxBuildUs = std::max(maxBuildUs, response.buildUs);
    maxSendUs = std::max(maxSendUs, response.sendUs);
    if (responseCount != UINT32_MAX) ++responseCount;
    if (response.status == 503 && unavailableCount != UINT32_MAX) ++unavailableCount;
    if (response.sendFailed && sendFailureCount != UINT32_MAX) ++sendFailureCount;
  }

  void write(JsonObject row) const {
    row["last_status"] = last.status;
    row["last_bytes"] = last.bytes;
    row["last_build_us"] = last.buildUs;
    row["last_send_us"] = last.sendUs;
    row["max_bytes"] = maxBytes;
    row["max_build_us"] = maxBuildUs;
    row["max_send_us"] = maxSendUs;
    row["response_count"] = responseCount;
    row["unavailable_count"] = unavailableCount;
  }
};
static HttpResponseTiming historyHttpTiming[unsigned(HistoryRoute::Count)];
static HttpResponseTiming previewHttpTiming[unsigned(PreviewRoute::Count)];
static HttpResponseTiming snapshotHttpTiming[unsigned(SnapshotRoute::Count)];
static HttpResponseTiming statusHttpTiming;
static HttpResponseTiming controlHttpTiming;
static uint32_t controlHttpFallbacks = 0;

void recordHistoryHttp(HistoryRoute route, const HttpResponseSample& response) {
  historyHttpTiming[unsigned(route)].record(response);
}

void recordPreviewHttp(PreviewRoute route, const HttpResponseSample& response) {
  previewHttpTiming[unsigned(route)].record(response);
}

void recordSnapshotHttp(SnapshotRoute route, const HttpResponseSample& response) {
  snapshotHttpTiming[unsigned(route)].record(response);
}

template<size_t Count>
static void appendRouteTimings(JsonDocument& status, const char* group,
                               const char* const (&names)[Count],
                               const HttpResponseTiming (&routes)[Count], bool boundedSend = false) {
  for (size_t i = 0; i < Count; ++i) {
    const auto& timing = routes[i];
    if (!timing.last.status) continue;
    auto row = status[group][names[i]].template to<JsonObject>();
    timing.write(row);
    if (boundedSend) row["send_failure_count"] = timing.sendFailureCount;
  }
}

void recordStatusHttp(const HttpResponseSample& response) {
  statusHttpTiming.record(response);
}

void recordControlHttp(const HttpResponseSample& response, bool usedFallback) {
  controlHttpTiming.record(response);
  if (usedFallback && controlHttpFallbacks != UINT32_MAX) ++controlHttpFallbacks;
}

void recordLoopStage(LoopStage stage, uint32_t durationUs) {
  auto& peak = maxStageDurations[unsigned(stage)];
  if (durationUs > peak) peak = durationUs;
}

void recordOledFrame(uint32_t renderUs, uint32_t flushUs, bool flushOk) {
  oledFrameTiming.measured = true;
  oledFrameTiming.flushOk = flushOk;
  oledFrameTiming.renderUs = renderUs;
  oledFrameTiming.flushUs = flushUs;
  oledFrameTiming.maxRenderUs = std::max(oledFrameTiming.maxRenderUs, renderUs);
  oledFrameTiming.maxFlushUs = std::max(oledFrameTiming.maxFlushUs, flushUs);
}

void recordLoopDuration(uint32_t durationUs, LoopStage slowestStage, uint32_t stageUs) {
  lastLoopUs = durationUs;
  if (durationUs > maxLoopUs) {
    maxLoopUs = durationUs;
    maxLoopStage = slowestStage;
    maxLoopStageUs = stageUs;
  }
}
static bool resumePlans = false, resumeFailed = false, intentActive = false, bootReleased = false;
static bool operationIntentValid = true;
static bool pauseSaveFailed = false;

static bool pauseNeedsSave() {
  return pauseSaveFailed || !operationIntentValid;
}

static bool applicationSettingsReady() {
  return settingsReady && operationIntentValid;
}

enum class BootAcceptance { Normal, Pending, Accepted, StateUnavailable, SafetyFailed, ConfirmationFailed };
static BootAcceptance bootAcceptance = BootAcceptance::Normal;

static bool isFounderOtaSlot(const esp_partition_t* partition) {
  return partition && (partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
                       partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1);
}

static BootAcceptance inspectBootAcceptance() {
  const auto* partition = esp_ota_get_running_partition();
  if (!partition) return BootAcceptance::StateUnavailable;
  if (!isFounderOtaSlot(partition)) return BootAcceptance::Normal;
  esp_ota_img_states_t state;
  const auto result = esp_ota_get_state_partition(partition, &state);
  if (result == ESP_ERR_NOT_FOUND) return BootAcceptance::Normal;
  if (result != ESP_OK) return BootAcceptance::StateUnavailable;
  switch (state) {
    case ESP_OTA_IMG_VALID:
    case ESP_OTA_IMG_UNDEFINED:
      return BootAcceptance::Normal;
    case ESP_OTA_IMG_PENDING_VERIFY:
      return BootAcceptance::Pending;
    default:
      return BootAcceptance::StateUnavailable;
  }
}

static bool bootAcceptanceBlocksOperation() {
  return bootAcceptance != BootAcceptance::Normal && bootAcceptance != BootAcceptance::Accepted;
}

static const char* bootAcceptanceStatus() {
  switch (bootAcceptance) {
    case BootAcceptance::Pending: return "pending";
    case BootAcceptance::Accepted: return "accepted";
    case BootAcceptance::StateUnavailable: return "state_unavailable";
    case BootAcceptance::SafetyFailed: return "safety_failed";
    case BootAcceptance::ConfirmationFailed: return "confirmation_failed";
    default: return nullptr;
  }
}
static constexpr uint32_t IntentRun = 0x47525631, IntentPause = 0x50415553;
static bool saveOperationIntent(bool paused) {
  const uint32_t marker = paused ? IntentPause : IntentRun;
  const uint32_t record[2] = {marker, ~marker};
  if (!settingsReady || prefs.putBytes("operation", record, sizeof(record)) != sizeof(record)) {
    return false;
  }
  operationIntentValid = true;
  return true;
}
void bootSafetyBegin(const char* resetReason) {
  founderOutputs::preinit();
  fan_preinit();
  uint8_t sessionBytes[8];
  esp_fill_random(sessionBytes, sizeof(sessionBytes));
  constexpr char Hex[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(sessionBytes); ++i) {
    bootSessionId[2 * i] = Hex[sessionBytes[i] >> 4];
    bootSessionId[2 * i + 1] = Hex[sessionBytes[i] & 0xf];
  }
  recent = {};
  for (auto& command : outputCommands) command = {};
  latestOutputCommandEpoch = 0;
  restMode_begin();
  resumeFailed = false;
  pauseSaveFailed = false;
  Preferences bootState;
  const bool previouslyReleased =
      bootState.begin("vgrow-rest", true) && !bootState.getBool("enabled", true);
  bootAcceptance = inspectBootAcceptance();
  const bool requirePause = bootAcceptanceBlocksOperation() ||
                            !founderEvents::resetAllowsScheduleResume(resetReason);
  bootReleased = previouslyReleased && !requirePause;
  resumePlans = intentActive = false;
  // Persist Pause only when a blocked boot must revoke a recorded release.
  resumeFailed = !restMode_setEnabled(true, previouslyReleased && requirePause);
}
static bool allSettingsReady() {
  return applicationSettingsReady() && founderEquipment::settingsReady() && restMode_settingsReady() &&
         time_settingsReady() && fanPolicy_settingsReady() && wifiOTA_storageReady();
}

void finishBootAcceptance() {
  if (bootAcceptance == BootAcceptance::Pending) {
    if (resumeFailed || !restMode_isEnabled() || !allSettingsReady() || !founderOutputs::ready()) {
      bootAcceptance = BootAcceptance::SafetyFailed;
    } else if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
      bootAcceptance = BootAcceptance::Accepted;
    } else {
      bootAcceptance = BootAcceptance::ConfirmationFailed;
    }
  }
  if (bootAcceptanceBlocksOperation()) {
    restMode_setEnabled(true, false);
    founderOutputs::inhibit();
    fan_forceOff();
  }
}

static bool validTargets(const Targets& t) {
  return t.version == 1 && isfinite(t.temperature) && isfinite(t.humidity) &&
         t.temperature >= -20 && t.temperature <= 60 && t.humidity >= 0 && t.humidity <= 100;
}
void settingsBegin() {
  char suffix[13];
  grovaMacSuffix(ESP.getEfuseMac(), suffix);
  snprintf(identity, sizeof(identity), "grova-core-%s", suffix);
  settingsReady = prefs.begin("founder-app", false);
  founderVirtualSensors::begin(prefs, settingsReady, suffix);
  intentActive = resumePlans = false;
  operationIntentValid = true;
  climateInputs = ClimateInputs{};
  climateInputsOk = true;
  if (settingsReady && prefs.isKey("climate-inputs")) {
    ClimateInputs stored;
    climateInputsOk = prefs.getBytesLength("climate-inputs") == sizeof(stored) &&
        prefs.getBytes("climate-inputs", &stored, sizeof(stored)) == sizeof(stored) &&
        climateInputsValid(stored);
    if (climateInputsOk) climateInputs = stored;
  }
  if (settingsReady && prefs.isKey("operation")) {
    uint32_t record[2] = {};
    if (prefs.getBytesLength("operation") != sizeof(record) ||
        prefs.getBytes("operation", record, sizeof(record)) != sizeof(record) ||
        (record[0] != IntentRun && record[0] != IntentPause) || record[1] != ~record[0]) {
      operationIntentValid = false;
    } else {
      intentActive = resumePlans = bootReleased && record[0] == IntentRun;
      if (resumeFailed && record[0] == IntentRun) {
        // Rest storage failed. Revoke the other half of the persisted release.
        saveOperationIntent(true);
      }
    }
  }
  targets = Targets{};
  targetsOk = true;
  if (settingsReady && prefs.isKey("targets")) {
    Targets stored;
    targetsOk = prefs.getBytesLength("targets") == sizeof(stored) &&
        prefs.getBytes("targets", &stored, sizeof(stored)) == sizeof(stored) &&
        validTargets(stored);
    if (targetsOk) targets = stored;
  }
}
const char* deviceId() {
  return identity;
}
const char* bootSession() {
  return bootSessionId;
}
bool setRest(bool enabled) {
  resumePlans = false;
  if (!enabled && (bootAcceptanceBlocksOperation() || wifiOTA_requiresSetup() ||
                   wifiOTA_isTesting() || founderOutputs::inhibited() ||
                   !allSettingsReady() || !founderOutputs::ready())) {
    return false;
  }
  bool restSaved = true;
  bool intentSaved = false;
  if (enabled) {
    intentActive = false;
    restMode_setEnabled(true, false);
    founderOutputs::interlock(true, wifiOTA_requiresSetup());
    founderOutputs::stopAll();
    founderEquipment::stopAll();
    fan_forceOff();
    restSaved = restMode_setEnabled(true, true);
    intentSaved = saveOperationIntent(true);
  } else if (restMode_isEnabled() && !intentActive && !restMode_setEnabled(true, true)) {
    // A Pause can survive with only one valid record. Close the Rest gate
    // before replacing a Pause intent with a new release.
    return false;
  }
  const bool first = fan_setManual(1, 0, true);
  const bool second = fan_setManual(2, 0, true);
  if (!enabled) {
    intentSaved = first && second && saveOperationIntent(false);
    restSaved = restMode_setEnabled(!intentSaved, true);
  }
  const bool success = intentSaved && restSaved && first && second;
  if (!success) restMode_setEnabled(true, false);
  founderOutputs::interlock(restMode_isEnabled(), wifiOTA_requiresSetup());
  if (enabled || !success) {
    founderEquipment::stopAll();
    fan_forceOff();
  }
  intentActive = success && !enabled;
  if (enabled) pauseSaveFailed = !success;
  if (success) {
    resumeFailed = false;
    pauseSaveFailed = false;
  }
  return success;
}
static const char* scheduleResumeBlocker(const founderClock::CalendarTime& calendar) {
  if (!founderEquipment::hasPlans()) return "NO_AUTOMATION";
  if (!calendar.epoch) return "WAIT_TIME";
  if (!allSettingsReady()) return "STORAGE";
  if (!founderOutputs::ready()) return "OUTPUT_INIT";
  if (founderOutputs::inhibited()) return "OTA";
  if (wifiOTA_requiresSetup() || wifiOTA_isTesting()) return "SETUP";
  return nullptr;
}

void loop() {
  const auto calendar = founderClock::calendar();
  if (intentActive && restMode_isEnabled() && !resumeFailed) {
    resumePlans = true;
  }
  if (resumePlans && !scheduleResumeBlocker(calendar)) {
    resumeFailed = !setRest(false);
  }
  founderVirtualSensors::loop();
  founderEquipment::loop(calendar);
  founderEquipment::recordEvents(calendar);
  founderHistory::loop();
}
bool hasFault() {
  return bootAcceptanceBlocksOperation() || resumeFailed || pauseSaveFailed || !allSettingsReady() ||
         !founderOutputs::ready() || fan_hasTachoFault();
}
struct ClimatePreview {
  const char* temperatureSource = nullptr;
  const char* humiditySource = nullptr;
  const char* commonSource = nullptr;
  founderVirtualClimate::Reading reading;
};

static ClimatePreview climatePreview(uint32_t now = millis()) {
  ClimatePreview preview;
  if (*climateInputs.temperature) {
    preview.temperatureSource = climateInputs.temperature;
    preview.humiditySource = climateInputs.humidity;
  } else {
    const auto temperature = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
    const auto humidity = signalRegistry_read(SIGNAL_CLIMATE_HUMIDITY_PCT);
    if (!temperature.valid || !humidity.valid || strcmp(temperature.source, humidity.source)) {
      return preview;
    }
    preview.temperatureSource = temperature.source;
    preview.humiditySource = humidity.source;
  }
  if (!strcmp(preview.temperatureSource, preview.humiditySource)) {
    preview.commonSource = preview.temperatureSource;
    preview.reading = founderDevices::readClimate(preview.commonSource, now);
  } else {
    preview.reading = founderVirtualClimate::evaluate(
        founderDevices::readInstance({preview.temperatureSource, SIGNAL_CLIMATE_TEMPERATURE_C}, now),
        founderDevices::readInstance({preview.humiditySource, SIGNAL_CLIMATE_HUMIDITY_PCT}, now));
  }
  return preview;
}

grovaClimate::AirValues climatePreviewValues() {
  return climatePreview().reading.values;
}

static const char* otaPartitionState(const esp_partition_t* partition) {
  esp_ota_img_states_t state;
  const auto result = esp_ota_get_state_partition(partition, &state);
  if (result == ESP_ERR_NOT_FOUND) return "not_recorded";
  if (result != ESP_OK) return "unavailable";
  switch (state) {
    case ESP_OTA_IMG_NEW: return "new";
    case ESP_OTA_IMG_PENDING_VERIFY: return "pending_verify";
    case ESP_OTA_IMG_VALID: return "valid";
    case ESP_OTA_IMG_INVALID: return "invalid";
    case ESP_OTA_IMG_ABORTED: return "aborted";
    case ESP_OTA_IMG_UNDEFINED: return "undefined";
    default: return "unavailable";
  }
}

static void populateStatusRoot(JsonDocument& j, const founderClock::CalendarTime& calendar,
                               StatusView view, uint32_t now) {
  j["cube_id"] = identity;
  j["firmware_name"] = "GROVA";
  // Keep the version used by status inside the image identity record.
  static constexpr char FirmwareImageIdentity[] = "\x1e" "GROVA-FOUNDER-S3:" GROVA_FIRMWARE_VERSION;
  constexpr size_t VersionOffset = sizeof(FirmwareImageIdentity) - sizeof(GROVA_FIRMWARE_VERSION);
  j["firmware_version"] = FirmwareImageIdentity + VersionOffset;
  j["firmware_build_env"] = GROVA_BUILD_ENV;
  j["firmware_build_date"] = GROVA_BUILD_DATE;
  j["firmware_build_time"] = GROVA_BUILD_TIME;
  if (const auto* description = esp_ota_get_app_description()) {
    // The SDK's formatted helper may return only a prefix of this digest.
    const auto& digest = description->app_elf_sha256;
    constexpr char hex[] = "0123456789abcdef";
    char elfSha256[sizeof(digest) * 2 + 1]{};
    for (size_t index = 0; index < sizeof(digest); ++index) {
      elfSha256[2 * index] = hex[digest[index] >> 4];
      elfSha256[2 * index + 1] = hex[digest[index] & 0x0f];
    }
    j["firmware_elf_sha256"] = elfSha256;
  }
  const auto* partition = esp_ota_get_running_partition();
  const char* acceptance = bootAcceptanceStatus();
  if (isFounderOtaSlot(partition) || acceptance) {
    auto ota = j["firmware_ota"].to<JsonObject>();
    if (isFounderOtaSlot(partition)) {
      ota["running_slot"] = partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0 ? "ota_0" : "ota_1";
      ota["state"] = otaPartitionState(partition);
    }
    if (acceptance) ota["acceptance"] = acceptance;
  }
  j["hardware_profile"] = GROVA_BOARD_PROFILE_ID;
  j["uptime_s"] = uint64_t(esp_timer_get_time()) / 1000000;
  if (*bootSessionId) j["boot_session_id"] = bootSessionId;
  j["free_heap"] = ESP.getFreeHeap();
  // HTTP status, serial status and MQTT telemetry run on the Founder loop task.
  j["minimum_free_loop_stack"] = uxTaskGetStackHighWaterMark(nullptr);
  j["loop_timing"]["last_us"] = lastLoopUs;
  j["loop_timing"]["max_us"] = maxLoopUs;
  j["loop_timing"]["max_loop_stage"] =
      maxLoopStage == LoopStage::Count ? nullptr : LoopStageNames[unsigned(maxLoopStage)];
  auto stagePeaks = j["loop_timing"]["max_stage_us"].to<JsonObject>();
  for (unsigned i = 0; i < unsigned(LoopStage::Count); ++i) {
    stagePeaks[LoopStageNames[i]] = maxStageDurations[i];
  }
  j["loop_timing"]["max_loop_stage_us"] = maxLoopStageUs;
  const auto cutoff = founderDigital::cutoffTiming();
  if (cutoff.deadlineCount) {
    auto row = j["timed_digital_cutoff"].to<JsonObject>();
    row["deadline_count"] = cutoff.deadlineCount;
    row["last_lag_us"] = cutoff.lastLagUs;
    row["max_lag_us"] = cutoff.maxLagUs;
  }
  if (oledFrameTiming.measured) {
    auto frame = j["loop_timing"]["oled_frame"].to<JsonObject>();
    frame["last_render_us"] = oledFrameTiming.renderUs;
    frame["last_flush_us"] = oledFrameTiming.flushUs;
    frame["last_flush_ok"] = oledFrameTiming.flushOk;
    frame["max_render_us"] = oledFrameTiming.maxRenderUs;
    frame["max_flush_us"] = oledFrameTiming.maxFlushUs;
  }
  j["http_route_counts_omit_zero"] = true;
  founderHistory::appendCaptureTiming(j);
  appendRouteTimings(j, "history_http_timing", HistoryRouteNames, historyHttpTiming, true);
  if (statusHttpTiming.last.status) {
    statusHttpTiming.write(j["status_http_timing"].to<JsonObject>());
  }
  j["status_http_send_failures"] = statusHttpTiming.sendFailureCount;
  appendRouteTimings(j, "preview_http_timing", PreviewRouteNames, previewHttpTiming, true);
  appendRouteTimings(j, "snapshot_http_timing", SnapshotRouteNames, snapshotHttpTiming, true);
  if (controlHttpTiming.last.status) {
    auto timing = j["control_http_timing"].to<JsonObject>();
    controlHttpTiming.write(timing);
    timing["fallback_count"] = controlHttpFallbacks;
  }
  j["reset_reason"] = founderEvents::resetReasonName();
#ifdef ARDUINO_ARCH_ESP32
  j["minimum_free_heap"] = ESP.getMinFreeHeap();
  j["largest_free_heap_block"] = ESP.getMaxAllocHeap();
#endif
  j["flash_bytes"] = ESP.getFlashChipSize();
  const uint32_t psramBytes = ESP.getPsramSize();
  j["psram_bytes"] = psramBytes;
  if (psramBytes) {
    j["free_psram"] = ESP.getFreePsram();
    j["minimum_free_psram"] = ESP.getMinFreePsram();
    j["largest_free_psram_block"] = ESP.getMaxAllocPsram();
  }
  bool settingsOk = allSettingsReady();
  j["warning"] = bootAcceptanceBlocksOperation() ? "OTA_BOOT"
                 : pauseNeedsSave()              ? "PAUSE_SAVE_FAILED"
                 : resumeFailed                  ? "RESUME_FAILED"
                 : !settingsOk                   ? "SETTINGS"
                 : !founderOutputs::ready()      ? "OUTPUT_INIT"
                 : fan_hasTachoFault()           ? "FAN_FAULT"
                                                 : "OK";
  j["settings_ok"] = settingsOk;
  auto checks = j["settings_checks"].to<JsonObject>();
  checks["application"] = applicationSettingsReady();
  checks["equipment"] = founderEquipment::settingsReady();
  checks["pause"] = restMode_settingsReady();
  checks["clock"] = time_settingsReady();
  checks["fan"] = fanPolicy_settingsReady();
  checks["wifi"] = wifiOTA_storageReady();
  if (settingsReady) {
    auto optionalChecks = j["optional_settings_checks"].to<JsonObject>();
    optionalChecks["climate_inputs"] = climateInputsOk;
    optionalChecks["targets"] = targetsOk;
  }
  j["outputs_ready"] = founderOutputs::ready();
  j["oled_present"] = founderDisplay::present();
  j["display"]["controller"] = founderDisplay::controller();
  j["display"]["rotation"] = founderDisplay::rotation();
  j["display"]["offset"] = founderDisplay::offset();
  j["healthy"] = !hasFault();
  const bool wifiConnected = wifiOTA_isConnected();
  j["wifi_connected"] = wifiConnected;
  const bool directWifi = wifiOTA_directMode();
  j["wifi_direct"] = directWifi;
  const int wifiSignal = wifiConnected ? wifiOTA_signalStrengthDbm() : 0;
  if (wifiSignal < 0) j["wifi_rssi_dbm"] = wifiSignal;
  const bool otaReady = wifiOTA_otaReady();
  j["ota_ready"] = otaReady;
  j["ota_failure_count"] = wifiOTA_otaFailureCount();
  if (const char* error = wifiOTA_lastError()) j["ota_last_error"] = error;
  if (view == StatusView::Local) {
    j["ip"] = directWifi ? wifiOTA_setupIP() : wifiOTA_getIP();
    if (otaReady) j["ota_hostname"] = wifiOTA_setupSSID();
  }
  j["mqtt_connected"] = founderNetwork::connected();
  j["time_synced"] = calendar.epoch != 0;
  j["time_source"] = calendar.epoch ? time_getSourceName() : "none";
  j["manual_time_available"] = founderClock::manualTimeAvailable();
  j["manual_time_rtc_available"] = founderClock::manualRtcWriteAvailable();
  j["epoch_s"] = calendar.epoch;
  j["rest_mode"]["enabled"] = restMode_isEnabled();
  j["pause_save_failed"] = pauseNeedsSave();
  j["automation_supported"] = true;
  j["schedule_timezone"] = "Europe/Berlin";
  j["schedule_resume_pending"] = resumePlans;
  if (resumePlans) {
    if (const char* blocker = scheduleResumeBlocker(calendar)) j["schedule_resume_blocker"] = blocker;
  }
  j["schedule_run_enabled"] = intentActive;
  j["schedule_resume_error"] = resumeFailed;
  const auto next = founderEquipment::nextAction(calendar);
  if (next.name) {
    auto action = j["next_action"].to<JsonObject>();
    action["name"] = next.name;
    action["minute"] = next.minute;
    action["tomorrow"] = next.tomorrow;
    action["percent"] = next.percent;
    action["pulse"] = next.pulse;
    action["variable"] = next.variable;
  }
  j["output_roles_assigned"] = founderEquipment::hasAssignments();
  j["equipment_revision"] = founderEquipment::localRevision();
  j["mux_present"] = founderBus::hasMux();
  const auto scan = founderDevices::rootScanStatus();
  auto rootScan = j["i2c_root_scan"].to<JsonObject>();
  rootScan["mux_state"] = founderBus::muxStateName();
  rootScan["completed_count"] = scan.completed;
  rootScan["scope_failure_count"] = scan.scopeFailures;
  rootScan["transport_failure_count"] = scan.transportFailures;
  if (scan.completed) rootScan["inventory_age_ms"] = now - scan.completedAtMs;
  else rootScan["inventory_age_ms"] = nullptr;
  j["rtc"]["type"] = "RV-3032";
  j["rtc"]["enabled"] = rtc_isEnabled();
  j["rtc"]["present"] = rtc_isPresent();
  j["rtc"]["valid"] = rtc_hasValidTime();
  j["rtc"]["backup_configured"] = founderRtc::backupConfigured();
  j["rtc"]["used_for_boot"] = rtc_wasUsedForBoot();
  j["rtc"]["last_read_ok"] = rtc_lastReadOk();
  j["rtc"]["last_write_ok"] = rtc_lastWriteOk();
  static constexpr const char* keys[] = {"temperature_c", "humidity_pct", "pressure_hpa",
                                         "co2_ppm", "lux", "uv_index"};
  JsonArray signals = j["signals"].to<JsonArray>();
  JsonObject environment = j["environment"].to<JsonObject>();
  for (int n = 0; n < SIGNAL_COUNT; ++n) {
    const auto id = static_cast<SignalId>(n);
    const auto reading = signalRegistry_read(id);
    const uint32_t age = reading.valid ? now - uint32_t(reading.updatedAtMs) : UINT32_MAX;
    const auto quality = grovaSignal::classify(reading.value, reading.valid, age, founderAutomation::InputMaxAgeMs);
    const bool valid = quality == grovaSignal::Quality::Valid;
    JsonObject item = signals.add<JsonObject>();
    item["id"] = signalRegistry_name(id);
    item["unit"] = signalRegistry_unit(id);
    item["valid"] = valid;
    item["quality"] = grovaSignal::label(quality);
    item["source"] = reading.source;
    if (age != UINT32_MAX) item["age_ms"] = age;
    else item["age_ms"] = nullptr;
    if (valid) item["value"] = reading.value;
    else item["value"] = nullptr;
    environment[keys[n]] = item["value"];
  }
  auto climate = j["virtual_climate"].to<JsonObject>();
  const auto preview = climatePreview(now);
  climate["input_mode"] = *climateInputs.temperature ? "fixed" : "auto";
  climate["temperature_source"] = preview.temperatureSource;
  climate["humidity_source"] = preview.humiditySource;
  climate["source"] = preview.commonSource;
  const auto& derived = preview.reading;
  climate["quality"] = grovaSignal::label(derived.quality);
  if (derived.quality == grovaSignal::Quality::Missing) {
    climate["age_ms"] = nullptr;
    climate["sampled_at_ms"] = nullptr;
  } else {
    climate["age_ms"] = derived.ageMs;
    climate["sampled_at_ms"] = derived.sampledAtMs;
  }
  auto addClimateValue = [&](const char* name, float value) {
    if (isfinite(value)) {
      climate[name] = value;
    } else {
      climate[name] = nullptr;
    }
  };
  addClimateValue("air_vpd_kpa", derived.values.vpdKpa);
  addClimateValue("dew_point_c", derived.values.dewPointC);
  addClimateValue("absolute_humidity_g_m3", derived.values.absoluteHumidityGm3);
  addClimateValue("wet_bulb_estimated_c", derived.values.wetBulbEstimatedC);
  addClimateValue("saturation_vapor_pressure_kpa", derived.values.saturationKpa);
  addClimateValue("vapor_pressure_kpa", derived.values.vaporKpa);
  j["temp_c"] = j["environment"]["temperature_c"];
  j["hum_pct"] = j["environment"]["humidity_pct"];
  j["environment"]["temperature_source"] = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).source;
  j["environment"]["humidity_source"] = signalRegistry_read(SIGNAL_CLIMATE_HUMIDITY_PCT).source;
  j["target_temp_c"] = targets.temperature;
  j["target_hum_pct"] = targets.humidity;
  j["targets"]["temperature_c"] = targets.temperature;
  j["targets"]["humidity_pct"] = targets.humidity;
  for (int fan = 1; fan <= 2; ++fan) {
    String key = "fan";
    key += fan;
    auto f = j[key].to<JsonObject>();
    f["enabled"] = founderEquipment::fanEnabled(fan);
    f["mode"] = fan_getModeName(fan);
    f["current_pct"] = fan == 1 ? getFanPercent() : getFan2Percent();
    f["target_pct"] = fan == 1 ? getFanTargetPercent() : getFan2TargetPercent();
    f["rpm"] = fan == 1 ? getFanRPM() : getFan2RPM();
    f["tacho_fault"] = fan_getTachoFault(fan);
    f["reason"] = fan_getReasonName(fan);
  }
  founderNetwork::appendStatus(j["mqtt"].to<JsonObject>(), view == StatusView::Local);
}

String status(StatusView view, StatusBudget* budget) {
  if (budget) budget->compact = false;
  String out;
  const uint32_t now = millis();
  const auto calendar = founderClock::calendar();
  constexpr size_t ReservationStep = 1024;
  constexpr size_t MaxReservation = 32 * ReservationStep;
  static size_t reserveHint = 0;
  {
    // The equipment and event documents can reuse the root document's heap.
    JsonDocument root;
    populateStatusRoot(root, calendar, view, now);
    if (root.overflowed()) return {};
    const size_t reservation = budget ? std::min(reserveHint, budget->maxBytes) : reserveHint;
    if (reservation) out.reserve(reservation);
    if (!founderJson::appendObject(out, root)) return {};
  }
  const size_t rootEnd = out.length() - 1;
  out.remove(rootEnd);
  const auto section = [&] {
    return (!budget || out.length() < budget->maxBytes) && out.concat(',');
  };
  const bool complete =
      section() && founderVirtualSensors::appendStatus(out, now) &&
      section() && founderOutputs::appendJson(out) &&
      section() && founderDevices::appendJson(out, now) &&
      section() && founderEquipment::appendJson(out, calendar.epoch) &&
      section() && founderEvents::appendJson(out) &&
      section() && fanControl_appendJson(out) &&
      (!budget || out.length() < budget->maxBytes) && out.concat('}');
  if (!complete) {
    constexpr char CompactEnd[] = ",\"mqtt_status_compact\":true}";
    if (!budget || rootEnd + sizeof(CompactEnd) - 1 > budget->maxBytes) return {};
    // Discard all partial sections. The root remains a complete operational summary.
    out.remove(rootEnd);
    if (!out.concat(CompactEnd)) return {};
    budget->compact = true;
    return out;
  }
  const size_t used = std::min(size_t(out.length()), MaxReservation);
  reserveHint = ((used + ReservationStep - 1) / ReservationStep) * ReservationStep;
  return out;
}
bool signalsStatus(String& output) {
  const uint32_t now = millis();
  String snapshot;
  if (!snapshot.concat('{') || !founderDevices::appendJson(snapshot, now) ||
      !snapshot.concat(",\"virtual_sensors\":") ||
      !founderVirtualSensors::appendTelemetry(snapshot, now) || !snapshot.concat('}')) return false;
  output = std::move(snapshot);
  return true;
}

static bool result(String& r, bool ok, const char* message, const char* error = nullptr) {
  JsonDocument j;
  j["ok"] = ok;
  j["message"] = message;
  if (error) j["error"] = error;
  founderJson::writeBoundedObject(r, j, 1024);
  return ok;
}

static const char* reserveOutputCommand(const char* id, uint32_t expiry, uint32_t epoch) {
  if (expiry - epoch > 60) return "MQTT output command deadline must be within 60 seconds";

  // An expired reservation may be reused. A backward clock step must not make its packet valid again.
  latestOutputCommandEpoch = std::max(latestOutputCommandEpoch, epoch);
  if (expiry <= latestOutputCommandEpoch) return "MQTT output command deadline has already passed";

  OutputCommandReservation* available = nullptr;
  for (auto& command : outputCommands) {
    if (command.expiry <= latestOutputCommandEpoch) {
      if (!available) available = &command;
    } else if (strcmp(command.id, id) == 0) {
      return "Duplicate command";
    }
  }
  if (!available) return "MQTT output command window is full";
  strcpy(available->id, id);
  available->expiry = expiry;
  return nullptr;
}

int dashboardLayout(String& output) {
  return founderDashboard::snapshot(prefs, settingsReady, output);
}

bool command(const String& body, String& response, bool remote, CommandReceipt* receipt) {
  response = "";
  if (receipt) *receipt = {};
  JsonDocument j;
  if (body.length() > founderEquipment::BackupMaxBytes || !founderJson::readStrictObject(body, j)) {
    return result(response, false, "Invalid command JSON");
  }
  const JsonVariantConst idField = j["cmd_id"];
  const auto commandId = idField.as<JsonString>();
  const char* request = idField.isNull() ? "" : commandId.c_str();
  const bool validId = request && commandId.size() <= CommandIdMaxBytes &&
                       strlen(request) == commandId.size();
  if (receipt && commandId && validId) {
    memcpy(receipt->id, request, commandId.size() + 1);
    receipt->hasId = true;
  }
  const auto commandName = j["cmd"].as<JsonString>();
  const char* cmd = commandName.c_str();
  if (!cmd || strlen(cmd) != commandName.size()) {
    return result(response, false, "Invalid command JSON");
  }
  const bool restCommand = !strcmp(cmd, "set_rest_mode") && j["enabled"].is<bool>();
  const bool releaseRequested = restCommand && !j["enabled"].as<bool>();
  const bool stopAllRequested = !strcmp(cmd, "stop_all");
  const bool pauseRequested = (restCommand && !releaseRequested) || stopAllRequested;
  const JsonVariantConst bootField = j["boot_session_id"];
  // Device setpoints depend on the configured output type. For an unbound stop, use stop_device.
  // RTC configuration can change the clock available to automation.
  const bool requiresBoot = remote &&
      (releaseRequested ||
       !strcmp(cmd, "run_device") || !strcmp(cmd, "set_device") ||
       (!strcmp(cmd, "set_fan_manual") && j["percent"].as<int>() > 0) ||
       !strcmp(cmd, "set_rtc_config"));
  if (bootField.isUnbound() && requiresBoot) {
    return result(response, false, "Command requires current boot_session_id; refresh status");
  }
  if (!bootField.isUnbound()) {
    const auto requestedBoot = bootField.as<JsonString>();
    if (requestedBoot.size() != sizeof(bootSessionId) - 1) {
      return result(response, false, "Invalid command boot session");
    }
    if (!*bootSessionId || memcmp(requestedBoot.c_str(), bootSessionId, requestedBoot.size()) != 0) {
      return result(response, false, "Controller boot session changed; refresh status");
    }
  }
  const JsonVariantConst expectedRevision = j["expected_revision"];
  if (releaseRequested && !expectedRevision.isUnbound() &&
      (!expectedRevision.is<uint32_t>() || expectedRevision.as<uint32_t>() != founderEquipment::localRevision())) {
    return result(response, false, "Equipment configuration changed; review operation release again");
  }
  if (j["expires_at_s"].isNull() == false && !j["expires_at_s"].is<uint32_t>()) {
    return result(response, false, "Invalid deadline");
  }
  const uint32_t expiry = j["expires_at_s"] | 0UL;
  if (!validId) {
    return result(response, false, "Invalid command identity");
  }
  const uint32_t commandEpoch = expiry ? founderClock::epoch() : 0;
  if ((remote && (!*request || !expiry)) ||
      !commandDeadlineAllows(expiry, commandEpoch != 0, commandEpoch)) {
    return result(response, false, "Missing or expired command deadline / identity");
  }
  if (recent.contains(request)) {
    return result(response, false, "Duplicate command");
  }
  if (requiresBoot) {
    if (const char* error = reserveOutputCommand(request, expiry, commandEpoch)) {
      return result(response, false, error);
    }
  }
  recent.remember(request);
  // A global stop can revoke saved run intent while a temporary interlock parks the outputs.
  if (!pauseRequested &&
      (wifiOTA_requiresSetup() || wifiOTA_isTesting() || founderOutputs::inhibited())) {
    return result(response, false, "Setup or OTA interlock active");
  }
  bool ok = false;
  if (restCommand) {
    ok = setRest(pauseRequested);
  } else if (stopAllRequested) {
    bool paused = setRest(true);
    founderEquipment::stopAll();
    founderOutputs::stopAll();
    fan_forceOff();
    bool first = fan_setManual(1, 0, true);
    bool second = fan_setManual(2, 0, true);
    fan_forceOff();
    ok = paused && first && second;
    if (!ok) {
      setRest(true);
    }
  } else if (!strcmp(cmd, "set_dashboard_layout") && !remote) {
    if (const auto* error = founderDashboard::save(prefs, settingsReady, j["layout"], j["expected_layout_revision"])) {
      return result(response, false, error->message, error->code);
    }
    return result(response, true, "Dashboard layout saved");
  } else if (!strcmp(cmd, "reset_dashboard_layout") && !remote) {
    if (const auto* error = founderDashboard::reset(prefs, settingsReady, j["expected_layout_revision"])) {
      return result(response, false, error->message, error->code);
    }
    return result(response, true, "Shared dashboard layout reset");
  } else if (!strcmp(cmd, "restore_virtual_sensors") && !remote) {
    String message;
    if (!founderVirtualSensors::restoreBackup(j.as<JsonObjectConst>(), message, true)) {
      return result(response, false, message.c_str());
    }
    if (!setRest(true)) {
      return result(response, false, "Could not persist Pause; virtual sensors unchanged");
    }
    const bool restored = founderVirtualSensors::restoreBackup(j.as<JsonObjectConst>(), message, false);
    return result(response, restored,
                  restored ? "Virtual sensors restored; operation remains paused" : message.c_str());
  } else if (!strcmp(cmd, "restore_equipment") && !remote) {
    String message;
    if (!founderEquipment::restoreBackup(j.as<JsonObjectConst>(), message, true)) {
      return result(response, false, message.c_str());
    }
    if (!setRest(true)) {
      return result(response, false, "Could not persist Pause; configuration unchanged");
    }
    const bool restored = founderEquipment::restoreBackup(j.as<JsonObjectConst>(), message, false);
    return result(response, restored,
                  restored ? "Backup restored; operation remains paused" : message.c_str());
  } else if (!strcmp(cmd, "configure_equipment") && !remote) {
    String message;
    if (!j["start_plans"].isNull() && !j["start_plans"].is<bool>()) {
      return result(response, false, "Invalid plan start flag");
    }
    if (!j["pause_before_save"].isNull() && !j["pause_before_save"].is<bool>()) {
      return result(response, false, "Invalid pause flag");
    }
    if (j["pause_before_save"] | false) {
      if (j["start_plans"] | false) {
        return result(response, false, "A paused save cannot start plans");
      }
      if (!j["expected_revision"].is<uint32_t>()) {
        return result(response, false, "A paused save requires the current equipment revision");
      }
      if (!founderEquipment::configure(j.as<JsonObjectConst>(), message, true)) {
        return result(response, false, message.c_str());
      }
      if (!setRest(true)) {
        return result(response, false, "Could not persist Pause; configuration unchanged");
      }
    }
    ok = founderEquipment::configure(j.as<JsonObjectConst>(), message);
    if (ok && (j["start_plans"] | false) && founderEquipment::hasPlans()) {
      ok = setRest(false);
      message = ok ? "Devices and automation saved; operation enabled"
                   : "Saved, but operation remains paused; check storage and interlocks";
    }
    return result(response, ok, message.c_str());
  } else if (!strcmp(cmd, "set_device") || !strcmp(cmd, "run_device") ||
             !strcmp(cmd, "stop_device")) {
    if (!strcmp(cmd, "stop_device") && founderEquipment::planEnabled(j["id"] | "")) {
      bool paused = setRest(true);
      return result(response, paused, "Automatic operation paused; all outputs off");
    }
    founderOutputs::interlock(restMode_isEnabled(), wifiOTA_requiresSetup());
    String message;
    ok = founderEquipment::operate(j.as<JsonObjectConst>(), message);
    return result(response, ok, message.c_str());
  } else if (!strcmp(cmd, "test_output") && !remote && j["output"].is<const char*>()) {
    founderOutputs::interlock(restMode_isEnabled(), wifiOTA_requiresSetup());
    if (j["state"].is<bool>()) {
      ok = founderOutputs::set(j["output"], j["state"].as<bool>() ? 100 : 0);
    } else if (j["percent"].is<float>()) {
      ok = founderOutputs::set(j["output"], j["percent"].as<float>());
    }
  } else if (!strcmp(cmd, "set_fan_manual") && j["fan"].is<int>() && j["percent"].is<int>()) {
    int fan = j["fan"], percent = j["percent"];
    if (fan >= 1 && fan <= 2 && percent >= 0 && percent <= 100 &&
        (percent == 0 || (allSettingsReady() && founderEquipment::fanEnabled(fan)))) {
      if (founderEquipment::fanControlled(fan)) {
        return result(response, percent == 0 && setRest(true),
                      "Fan is scheduled or automatic; pause or edit configuration");
      }
      ok = founderEquipment::setFanManual(fan, percent);
      if (!ok) {
        setRest(true);
      }
    }
  } else if (!strcmp(cmd, "set_fan_auto") || !strcmp(cmd, "set_fan_policy")) {
    return result(
        response, false,
        "Use per-device automation in hardware settings; legacy fan policies are disabled");
  } else if ((!strcmp(cmd, "save_virtual_sensor") || !strcmp(cmd, "delete_virtual_sensor")) &&
             !remote) {
    String message;
    const bool saved = founderVirtualSensors::change(j.as<JsonObjectConst>(),
                                                      !strcmp(cmd, "delete_virtual_sensor"), message);
    return result(response, saved, message.c_str());
  } else if (!strcmp(cmd, "set_climate_inputs") && !remote) {
    ClimateInputs next;
    if (j["mode"] == "fixed") {
      const auto temperature = j["temperature_source"].as<JsonString>();
      const auto humidity = j["humidity_source"].as<JsonString>();
      if (!temperature || !humidity || !founderDevices::validSourceId(temperature.c_str(), temperature.size()) ||
          !founderDevices::validSourceId(humidity.c_str(), humidity.size())) {
        return result(response, false, "Select a temperature and a humidity source");
      }
      if ((strcmp(climateInputs.temperature, temperature.c_str()) &&
           !founderDevices::knowsInstance({temperature.c_str(), SIGNAL_CLIMATE_TEMPERATURE_C})) ||
          (strcmp(climateInputs.humidity, humidity.c_str()) &&
           !founderDevices::knowsInstance({humidity.c_str(), SIGNAL_CLIMATE_HUMIDITY_PCT}))) {
        return result(response, false, "Unknown climate source or incompatible measurement");
      }
      strcpy(next.temperature, temperature.c_str());
      strcpy(next.humidity, humidity.c_str());
    } else if (!(j["mode"] == "auto")) {
      return result(response, false, "Invalid climate input mode");
    }
    if (climateInputsOk && !strcmp(next.temperature, climateInputs.temperature) &&
        !strcmp(next.humidity, climateInputs.humidity)) {
      return result(response, true, "Climate inputs unchanged");
    }
    if (!applicationSettingsReady() ||
        prefs.putBytes("climate-inputs", &next, sizeof(next)) != sizeof(next)) {
      return result(response, false, "Could not save climate inputs");
    }
    climateInputs = next;
    climateInputsOk = true;
    return result(response, true, "Climate inputs saved");
  } else if (!strcmp(cmd, "set_targets") && j["temperature_c"].is<float>() &&
             j["humidity_pct"].is<float>()) {
    Targets next;
    next.temperature = j["temperature_c"];
    next.humidity = j["humidity_pct"];
    ok = validTargets(next) && applicationSettingsReady() &&
         prefs.putBytes("targets", &next, sizeof(next)) == sizeof(next);
    if (ok) {
      targets = next;
      targetsOk = true;
    }
  } else if (!strcmp(cmd, "set_display_config") && j["rotation"].is<unsigned>() &&
             j["offset"].is<unsigned>()) {
    const JsonVariantConst profile = j["controller"];
    if (profile.isUnbound()) {
      ok = founderDisplay::configure(j["rotation"], j["offset"]);
    } else if (!remote && profile.is<const char*>()) {
      ok = founderDisplay::configure(j["rotation"], j["offset"], profile.as<const char*>());
    }
  } else if (!strcmp(cmd, "set_manual_time") && !remote) {
    if (!restMode_isEnabled()) return result(response, false, "Pause operation before setting the clock");
    const JsonVariantConst rtcField = j["write_rtc"];
    if (!rtcField.isUnbound() && !rtcField.is<bool>()) {
      return result(response, false, "Invalid hardware clock option");
    }
    const bool writeRtc = rtcField.as<bool>();
    if (!j["epoch_s"].is<uint32_t>() || !founderClock::setManualEpoch(j["epoch_s"].as<uint32_t>(), writeRtc)) {
      if (writeRtc) return result(response, false, "Hardware clock write unavailable or failed");
      return result(response, false, "Manual time unavailable or outside the supported range");
    }
    if (writeRtc) return result(response, true, "Hardware clock verified; operation remains paused");
    return result(response, true, "Manual time set; operation remains paused");
  } else if (!strcmp(cmd, "set_rtc_config") && j["enabled"].is<bool>()) {
    ok = rtc_setEnabled(j["enabled"]);
  } else if (!strcmp(cmd, "set_mqtt_config") && !remote) {
    ok = founderNetwork::configure(j.as<JsonObjectConst>());
  } else {
    return result(response, false, "Unsupported command or invalid parameters");
  }
  return result(response, ok, ok ? "Applied" : "Rejected: check Rest, range or storage");
}
}  // namespace founderApp
