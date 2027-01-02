#include "controller/app.h"
#include "controller/web.h"
#include "controller/dashboard_layout.h"

#include <Preferences.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include "controller/system_monitor.h"
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <algorithm>
#include <utility>

#include "boards/grova_core_s3.h"
#include "device_identity.h"
#include "firmware_info.h"
#include "controller/access_policy.h"
#include "controller/automation.h"
#include "controller/clock.h"
#include "controller/devices.h"
#include "controller/display.h"
#include "controller/equipment.h"
#include "controller/ota_identity.h"
#include "controller/ota_partition.h"
#include "controller/ota_recovery.h"
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/sensor_offsets.h"
#include "controller/sensor_profiles.h"
#include "controller/local_records.h"
#include "controller/nvs_capacity.h"
#include "controller/json_response.h"
#include "controller/strict_json.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"
#include "controller/operation_intent.h"
#include "controller/i2c_bus.h"
#include "controller/network.h"
#include "controller/mqtt_inputs.h"
#include "controller/output_test.h"
#include "controller/phase_cursor.h"
#include "controller/outputs.h"
#include "controller/rtc.h"
#include "controller/timed_digital.h"
#include "controller/usage_meter.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "modules/command_deadline.h"
#include "modules/fan.h"
#include "modules/fan_hw_driver.h"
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
template <typename T>
struct CheckedClimateSetting {
  T values;
  uint32_t checksum;
};
static_assert(sizeof(Targets) == 12 && sizeof(CheckedClimateSetting<Targets>) == 16, "Founder target record layout");
static Targets targets;
struct ClimateInputs {
  uint32_t version = 1;
  char temperature[40] = {};
  char humidity[40] = {};
};
static_assert(sizeof(ClimateInputs) == 84 && sizeof(CheckedClimateSetting<ClimateInputs>) == 88,
              "Founder climate input layout");
static ClimateInputs climateInputs;

static bool climateInputsValid(const ClimateInputs& stored) {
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
static uint32_t operationChanges = 0;
uint32_t operationGeneration() { return operationChanges; }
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
static constexpr const char* HistoryRouteNames[] = {"live", "daily", "weekly", "monthly", "summary", "sensor_series", "system"};
static_assert(sizeof(HistoryRouteNames) / sizeof(*HistoryRouteNames) == unsigned(HistoryRoute::Count),
              "Each history route needs a name");
static constexpr const char* PreviewRouteNames[] = {
  "automation_saved", "automation_draft", "profile_bindings", "profile_import", "climate_score", "restore", "sensor_redundancy", "history_recipe", "pid"
};
static_assert(sizeof(PreviewRouteNames) / sizeof(*PreviewRouteNames) == unsigned(PreviewRoute::Count),
              "Each preview route needs a name");
static constexpr const char* SnapshotRouteNames[] = {
  "events", "signals", "equipment_configuration", "virtual_sensor_configuration", "dashboard_layout", "memory_blocks", "sensor_descriptors"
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

static HttpWriteFailure lastStatusWriteFailure;

void recordStatusHttp(const HttpResponseSample& response, const HttpWriteFailure& failure) {
  if (response.sendFailed) lastStatusWriteFailure = failure;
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
enum class RecoveryBlock : uint8_t { Clear, ThisBoot, Inherited, Unconfirmed };
static RecoveryBlock recoveryBlock = RecoveryBlock::Clear;
static bool bootRequiresPause = false;
static const char* pauseWriteFailure = nullptr;

// One retained word avoids flash writes on every start. The tag also
// distinguishes an uninitialized RTC region after a firmware change.
#ifdef ARDUINO_ARCH_ESP32
RTC_NOINIT_ATTR
#endif
static volatile uint32_t retainedBootMarker;
static constexpr uint32_t BootMarkerBase = 0x47524200;
static constexpr uint32_t BootLimit = 3;
static constexpr uint32_t BootStableMs = 60000;
static bool rapidRestartPause = false;
static bool awaitingStableControl = false, controlStarted = false;
static uint32_t firstControlMs = 0;

static void startBootWindow(const char* resetReason) {
  const uint32_t prior = retainedBootMarker - BootMarkerBase;
  const bool softwareRestart = resetReason && !strcmp(resetReason, "SOFTWARE");
  const uint32_t starts = softwareRestart && prior <= BootLimit
                              ? std::min(prior + 1, BootLimit) : 1;
  retainedBootMarker = BootMarkerBase + starts;
  rapidRestartPause = starts == BootLimit;
  awaitingStableControl = true;
  controlStarted = false;
}

static void noteControlPass() {
  if (!awaitingStableControl) return;
  const uint32_t now = millis();
  if (!controlStarted) {
    firstControlMs = now;
    controlStarted = true;
  } else if (now - firstControlMs >= BootStableMs) {
    retainedBootMarker = BootMarkerBase;
    awaitingStableControl = false;
  }
}

static const char* pauseSaveReason() {
  // A block that survived reset requires explicit recovery even after a
  // failed clear. Never imply durable protection if all writes failed.
  if (recoveryBlock == RecoveryBlock::Inherited) return "RECOVERY_INHERITED";
  if (recoveryBlock == RecoveryBlock::ThisBoot) return "RECOVERY_CURRENT";
  if (recoveryBlock == RecoveryBlock::Unconfirmed) return "SAVE_UNCONFIRMED";
  if (!restMode_settingsReady()) return "REST_INVALID";
  if (!operationIntentValid) return "INTENT_INVALID";
  return pauseWriteFailure;
}

static bool applicationSettingsReady() {
  return settingsReady && operationIntentValid && recoveryBlock == RecoveryBlock::Clear;
}

static bool pausedForMaintenance() {
  // Either unreadable gate could hide a release that returns on the next boot.
  return restMode_isEnabled() && restMode_settingsReady() && applicationSettingsReady() &&
         !intentActive && !resumePlans && !pauseWriteFailure;
}

bool stationChangeAllowed() {
  return pausedForMaintenance() && !founderOutputTest::running() && !founderOutputs::inhibited();
}

enum class BootAcceptance { Normal, Pending, Accepted, StateUnavailable, SafetyFailed, ConfirmationFailed };
static BootAcceptance bootAcceptance = BootAcceptance::Normal;
// Latch the first evaluation. A later repair or manual release must not
// turn a failed boot into a successful self-test (or vice versa).
struct UpdateSelfTest {
  bool ran, image, pause, settings, drivers, idle;
  bool passed() const { return image && pause && settings && drivers && idle; }
};
static UpdateSelfTest updateTest{};
#ifdef ARDUINO_ARCH_ESP32
RTC_NOINIT_ATTR
#endif
static founderOta::RetainedRecovery retainedRecovery;
static founderOta::RecoveryPair bootPair;
static const char* rollbackStatus = nullptr;
static char runningImageSha256[65] = {};
static uint32_t runningImageBytes = 0;
const char* runningImageDigest() { return runningImageSha256; }
bool requiresExtendedPlanLedger() { return founderEquipment::requiresExtendedPlanLedger(); }
static nvs_stats_t bootNvs{};

static bool formatDigest(const uint8_t (&digest)[32], char (&out)[65]) {
  constexpr char hex[] = "0123456789abcdef";
  uint8_t present = 0;
  for (size_t i = 0; i < sizeof(digest); ++i) {
    present |= digest[i];
    out[2 * i] = hex[digest[i] >> 4];
    out[2 * i + 1] = hex[digest[i] & 15];
  }
  out[64] = 0;
  return present != 0;
}

static void inspectRunningImage() {
  // Verify the running app once before the first control pass. Reading
  // status must never trigger a partition scan or retry a failed check.
  uint8_t digest[32]{};
  const auto* partition = esp_ota_get_running_partition();
  runningImageBytes = 0;
  if (!founderOta::validSlot(partition) || esp_partition_get_sha256(partition, digest) != ESP_OK ||
      !formatDigest(digest, runningImageSha256)) {
    runningImageSha256[0] = 0;
    return;
  }
  // Only for the monitor. A missing size must not affect OTA acceptance.
  const esp_partition_pos_t slot{partition->address, partition->size};
  esp_image_metadata_t metadata{};
  if (esp_image_get_metadata(&slot, &metadata) == ESP_OK && metadata.image_len <= slot.size)
    runningImageBytes = metadata.image_len;
}

void rememberOtaTransfer() {
  retainedRecovery.clear();
  if (!pausedForMaintenance() || !founderOutputs::inhibited() || hasFault() ||
      !*runningImageSha256 || rapidRestartPause) return;
  const auto* previous = esp_ota_get_running_partition();
  const auto* candidate = esp_ota_get_next_update_partition(nullptr);
  if (!founderOta::separateSlots(previous, candidate) || !founderOta::selectedSlot(candidate) ||
      !founderOta::slotState(previous, ESP_OTA_IMG_VALID) ||
      !founderOta::slotState(candidate, ESP_OTA_IMG_NEW)) return;
  founderOta::RecoveryPair pair{};
  uint8_t digest[32];
  if (esp_partition_get_sha256(candidate, digest) != ESP_OK ||
      !formatDigest(digest, pair.candidate) || !strcmp(pair.candidate, runningImageSha256)) return;
  pair.previousAddress = previous->address;
  pair.previousSize = previous->size;
  pair.candidateAddress = candidate->address;
  pair.candidateSize = candidate->size;
  memcpy(pair.previous, runningImageSha256, sizeof(pair.previous));
  memcpy(pair.publisher, founderOta::RecoveryPublisher, sizeof(founderOta::RecoveryPublisher));
  retainedRecovery.save(pair, founderOta::Staged);
}

static void inspectRecovery(const char* reason) {
  rollbackStatus = nullptr;
  if (!retainedRecovery.take(bootPair, reason)) {
    bootPair.format = 0;
    return;
  }
  if (bootPair.format == founderOta::Staged && bootAcceptance == BootAcceptance::Pending) return;
  const auto* running = esp_ota_get_running_partition();
  const auto* rejected = esp_ota_get_next_update_partition(nullptr);
  if (bootAcceptance == BootAcceptance::Normal && founderOta::matchesSlots(bootPair, running, rejected) &&
      founderOta::selectedSlot(running) && founderOta::slotState(running, ESP_OTA_IMG_VALID) &&
      founderOta::slotState(rejected, bootPair.format == founderOta::Returning ? ESP_OTA_IMG_INVALID : ESP_OTA_IMG_ABORTED) &&
      *runningImageSha256 && !memcmp(bootPair.previous, runningImageSha256, sizeof(runningImageSha256))) {
    rollbackStatus = "returned";
  } else {
    // A known transfer cannot use the blank-board exception for missing
    // otadata. An unverified return must not be allowed to resume.
    bootAcceptance = BootAcceptance::StateUnavailable;
    rollbackStatus = "unavailable";
  }
}

static BootAcceptance inspectBootAcceptance() {
  const auto* partition = esp_ota_get_running_partition();
  if (!founderOta::validSlot(partition)) return BootAcceptance::StateUnavailable;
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

bool bootAcceptanceBlocksOperation() {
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
static founderOperation::Intent release;
// If neither gate can be read, preserve both records for diagnosis. A
// separate block survives their recovery until both Pause writes verify.
static constexpr char RecoveryKey[] = "resume-block";
static bool loadRecoveryBlock() {
  using founderStorage::KeyState;
  if (!settingsReady) return false;
  const auto state = founderStorage::probeKey(prefs, RecoveryKey);
  if (state == KeyState::Missing) return false;
  uint32_t value[2];
  return state != KeyState::Present || prefs.getBytesLength(RecoveryKey) != sizeof(value) ||
         prefs.getBytes(RecoveryKey, value, sizeof(value)) != sizeof(value) ||
         value[0] != 0 || value[1] != UINT32_MAX;
}
static bool storeRecoveryBlock(bool blocked) {
  // RAM also stays blocked after an unconfirmed write. Retry the marker
  // on the next failed stop, even if this session is already interlocked.
  if (!blocked && recoveryBlock == RecoveryBlock::Clear) return true;
  const uint32_t flag = blocked ? 1U : 0U;
  const uint32_t value[] = {flag, ~flag};
  uint8_t saved[sizeof(value)];
  const bool confirmed = settingsReady &&
      founderStorage::writeWithBuffer(prefs, RecoveryKey, value, sizeof(value), saved) ==
          founderStorage::StorageWrite::Confirmed;
  // An unconfirmed write can still be visible on reboot. Force an explicit
  // verified clear before accepting a release in this session.
  if (!blocked && confirmed) recoveryBlock = RecoveryBlock::Clear;
  else if (recoveryBlock != RecoveryBlock::Inherited)
    recoveryBlock = confirmed ? RecoveryBlock::ThisBoot : RecoveryBlock::Unconfirmed;
  return confirmed;
}

// Preserve the release record for installations without runtime profiles.
// Once in use, a missing or changed profile bank must not resume an old plan.
static bool sensorFingerprint(uint32_t& value) {
  const auto& profiles = founderProfiles::registry();
  if (!profiles.ready || !founderVirtualSensors::releaseFingerprint(value)) return false;
  if (profiles.table.revision)
    value = founderStorage::bytesChecksum(&profiles.table.checksum, sizeof(profiles.table.checksum), value);
  return true;
}

static bool saveOperationIntent(bool paused) {
  using founderOperation::Intent;
  Intent next(Intent::Scope::Pause);
  if (!paused) {
    next.scope = Intent::Scope::Registry;
    if (!founderEquipment::releaseFingerprint(next.equipment) ||
        !sensorFingerprint(next.registry)) return false;
    next.timezone = founderClock::timezoneIndex();
    if (next.timezone >= founderClock::TimezoneCount) return false;
    next.revision = founderEquipment::localRevision();
  }
  founderOperation::Record record;
  const size_t bytes = record.encode(next);
  if (!settingsReady || !bytes || prefs.putBytes("operation", record.words, bytes) != bytes) return false;
  // Confirm the exact intent before opening the separate persistent Rest gate.
  founderOperation::Record stored;
  operationIntentValid = prefs.getBytesLength("operation") == bytes &&
      prefs.getBytes("operation", stored.words, bytes) == bytes && !memcmp(stored.words, record.words, bytes);
  if (operationIntentValid) release = next;
  return operationIntentValid;
}

void bootSafetyBegin(const char* resetReason) {
  founderOutputs::preinit();
  fan_preinit();
  startBootWindow(resetReason);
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
  bootNvs = founderStorage::inspectNvs();
  restMode_begin();
  resumeFailed = false;
  pauseWriteFailure = nullptr;
  const bool previouslyReleased = restMode_hasSavedRelease();
  updateTest = {};
  bootAcceptance = inspectBootAcceptance();
  inspectRunningImage();
  inspectRecovery(resetReason);
  bootRequiresPause = rapidRestartPause || rollbackStatus || bootAcceptanceBlocksOperation() ||
                      !founderEvents::resetAllowsScheduleResume(resetReason);
  bootReleased = previouslyReleased && !bootRequiresPause;
  resumePlans = intentActive = false;
  // Persist Pause only when a blocked boot must revoke a recorded release.
  // An unreadable Rest byte can hide a Run. On a mandatory Pause, revoke
  // its independent operation record in settingsBegin even if no write was possible here.
  resumeFailed = !restMode_setEnabled(true, previouslyReleased && bootRequiresPause) ||
                 (bootRequiresPause && !restMode_settingsReady());
}
static bool allSettingsReady() {
  return applicationSettingsReady() && founderEquipment::settingsReady() && restMode_settingsReady() &&
         time_settingsReady() && fanPolicy_settingsReady() && wifiOTA_storageReady() &&
         founderProfiles::registry().ready;
}

static void checkPendingRelease() {
  if (!resumePlans) return;
  uint32_t fingerprint = 0;
  uint32_t registry = 0;
  // Provisioning or equipment faults can persist Pause after the boot snapshot.
  if (!restMode_hasSavedRelease() || !allSettingsReady() ||
      (release.hasTimezone() && release.timezone != founderClock::timezoneIndex()) ||
      (release.hasRevision() && release.revision != founderEquipment::localRevision()) ||
      !sensorFingerprint(registry) ||
      (release.hasRegistry() ? release.registry != registry : founderEquipment::usesVirtualSource(nullptr)) ||
      (release.hasEquipment() && (!founderEquipment::releaseFingerprint(fingerprint) ||
                                    release.equipment != fingerprint))) {
    // Revoke both release records before a clock or network recovery can resume a different plan.
    setRest(true);
    resumeFailed = true;
  }
}

static bool confirmRunningSlot() {
  const auto* partition = esp_ota_get_running_partition();
  if (!founderOta::validSlot(partition) || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
  // For a previously pending boot, only an explicit valid record confirms
  // the write. The normal first-boot exceptions do not apply here.
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(partition, &state) == ESP_OK && state == ESP_OTA_IMG_VALID;
}

static void tryBootRollback() {
  // Never invalidate a slot on an ambiguous SDK acknowledgement or if
  // the previous application cannot be tied to this exact transfer.
  rollbackStatus = "unavailable";
  if (bootPair.format != founderOta::Staged || rapidRestartPause || resumeFailed || !pausedForMaintenance() ||
      restMode_hasSavedRelease() || restMode_missingSetting() || !*runningImageSha256 ||
      memcmp(bootPair.candidate, runningImageSha256, sizeof(runningImageSha256))) return;
  const auto* running = esp_ota_get_running_partition();
  const auto* previous = esp_ota_get_next_update_partition(nullptr);
  if (!founderOta::matchesSlots(bootPair, previous, running) || !founderOta::selectedSlot(running) ||
      !founderOta::slotState(running, ESP_OTA_IMG_PENDING_VERIFY) ||
      !founderOta::slotState(previous, ESP_OTA_IMG_VALID)) return;
  uint8_t digest[32];
  char actual[65];
  if (esp_partition_get_sha256(previous, digest) != ESP_OK || !formatDigest(digest, actual) ||
      memcmp(actual, bootPair.previous, sizeof(actual)) || !esp_ota_check_rollback_is_possible()) return;
  retainedRecovery.save(bootPair, founderOta::Returning);
  esp_ota_mark_app_invalid_rollback_and_reboot();
  // Successful SDK rollback never returns. Stay inhibited on any return.
  retainedRecovery.clear();
  rollbackStatus = "request_failed";
}

void finishBootAcceptance() {
  // Web and serial commands can restore a missing record before the first control pass.
  checkPendingRelease();
  const bool pending = bootAcceptance == BootAcceptance::Pending;
  if (pending) {
    // Inspect driver state only. Never energize a load to test an update.
    // PWM values 1 and 2 both round down to 0% on the dashboard.
    bool idle = !fanHw_getPwm(1) && !fanHw_getPwm(2) && !fan_testing() && !founderOutputs::testing();
    for (unsigned i = 0; i < sizeof(founder::OUTPUTS) / sizeof(founder::OUTPUTS[0]); ++i) {
      if (founderOutputs::applied(i) != 0 || founderOutputs::remainingMs(i)) idle = false;
    }
    updateTest = {true, *runningImageSha256 != 0, !resumeFailed && restMode_isEnabled(),
                  allSettingsReady(), founderOutputs::ready(), idle};
    if (!updateTest.passed()) {
      bootAcceptance = BootAcceptance::SafetyFailed;
    } else if (confirmRunningSlot()) {
      bootAcceptance = BootAcceptance::Accepted;
    } else {
      bootAcceptance = BootAcceptance::ConfirmationFailed;
    }
  }
  if (bootAcceptanceBlocksOperation()) {
    restMode_setEnabled(true, false);
    founderOutputs::inhibit();
    fan_forceOff();
    if (pending) tryBootRollback();
  }
}

static bool validTargets(const Targets& t) {
  return isfinite(t.temperature) && isfinite(t.humidity) &&
         t.temperature >= -20 && t.temperature <= 60 && t.humidity >= 0 && t.humidity <= 100;
}
// Targets and fixed sensor inputs share the legacy v1 and checksummed v2 layout.
template <typename T>
static bool loadClimateSetting(const char* key, T& current, bool (*valid)(const T&)) {
  current = T{};
  if (!settingsReady) return false;
  const auto state = founderStorage::probeKey(prefs, key);
  if (state != founderStorage::KeyState::Present) return state == founderStorage::KeyState::Missing;
  CheckedClimateSetting<T> stored{};
  const auto length = prefs.getBytesLength(key);
  const bool legacy = length == sizeof(T);
  if ((!legacy && length != sizeof(stored)) || prefs.getBytes(key, &stored, length) != length ||
      stored.values.version != (legacy ? 1u : 2u) || !valid(stored.values) ||
      (!legacy && stored.checksum != founderStorage::bytesChecksum(&stored.values, sizeof(T)))) return false;
  current = stored.values;
  return true;
}

template <typename T>
static bool storeClimateSetting(const char* key, const T& next, T& current, bool& ready) {
  if (!applicationSettingsReady()) return false;
  CheckedClimateSetting<T> stored{next, 0};
  stored.values.version = 2;
  stored.checksum = founderStorage::bytesChecksum(&stored.values, sizeof(T));
  if (!founderStorage::saveFixed(prefs, key, stored, ready)) return false;
  current = stored.values;
  return true;
}

static bool storeTargets(const Targets& next) {
  return storeClimateSetting("targets", next, targets, targetsOk);
}

static void loadOperationIntent() {
  using founderStorage::KeyState;
  using founderOperation::Intent;
  intentActive = resumePlans = false;
  release = Intent{};
  const auto key = settingsReady ? founderStorage::probeKey(prefs, "operation") : KeyState::Missing;
  operationIntentValid = key == KeyState::Missing && !(settingsReady && restMode_hasSavedRelease());
  if (key != KeyState::Missing) {
    founderOperation::Record record;
    const size_t bytes = prefs.getBytesLength("operation");
    if (record.accepts(bytes) && prefs.getBytes("operation", record.words, bytes) == bytes)
      release = record.decode(bytes, founderClock::TimezoneCount);
    // A second lookup may recover a record for mandatory revocation only.
    // Never authorize Run from inconsistent presence checks.
    operationIntentValid = key == KeyState::Present && release.scope != Intent::Scope::Invalid;
  }
  const bool observedPause = release.scope == Intent::Scope::Pause;
  if (release.running()) {
    if (restMode_missingSetting()) {
      operationIntentValid = false;
      if (bootRequiresPause) {
        resumeFailed = true;
        pauseWriteFailure = "REST_INVALID";
      }
    }
    intentActive = resumePlans = applicationSettingsReady() && bootReleased;
    if (resumeFailed || (!restMode_settingsReady() && operationIntentValid)) {
      // Even a normal boot must revoke Run if the Pause byte is unreadable.
      resumeFailed = true;
      if (!saveOperationIntent(true)) {
        pauseWriteFailure = "SAVE_UNCONFIRMED";
        storeRecoveryBlock(true);
      }
    }
  }
  if (!applicationSettingsReady() && !observedPause) {
    if (restMode_hasSavedRelease()) {
      // Leave an unreadable operation record untouched. Close its independent gate.
      resumeFailed = true;
      if (!restMode_setEnabled(true, true)) {
        pauseWriteFailure = "SAVE_UNCONFIRMED";
        storeRecoveryBlock(true);
      }
    } else if (!restMode_settingsReady()) {
      resumeFailed = true;
      if (!storeRecoveryBlock(true)) pauseWriteFailure = "SAVE_UNCONFIRMED";
    }
  }
}

void settingsBegin() {
  char suffix[13];
  grovaMacSuffix(ESP.getEfuseMac(), suffix);
  snprintf(identity, sizeof(identity), "grova-core-%s", suffix);
  settingsReady = prefs.begin("founder-app", false);
  founderHistory::loadRetention(prefs, settingsReady);
  founderPhases::begin(prefs, settingsReady);
  founderUsage::begin(prefs, settingsReady);
  founderProfiles::begin(prefs, settingsReady);
  founderOffsets::begin(prefs, settingsReady);
  recoveryBlock = loadRecoveryBlock() ? RecoveryBlock::Inherited : RecoveryBlock::Clear;
  founderVirtualSensors::begin(prefs, settingsReady, suffix);
  climateInputsOk = loadClimateSetting("climate-inputs", climateInputs, climateInputsValid);
  loadOperationIntent();
  targetsOk = loadClimateSetting("targets", targets, validTargets);
}
const char* deviceId() {
  return identity;
}
const char* bootSession() {
  return bootSessionId;
}
bool prepareOtaTransfer() {
  // A driver latch must protect even the first journal or settings write.
  founderOutputs::inhibit();
  fan_forceOff();
  return !bootAcceptanceBlocksOperation() && setRest(true) && founderEquipment::settingsReady();
}

bool canResume() {
  return !pauseWriteFailure && !founderOutputTest::running() && !bootAcceptanceBlocksOperation() &&
         !wifiOTA_requiresSetup() && !wifiOTA_isTesting() && !founderOutputs::inhibited() &&
         allSettingsReady() && founderOutputs::ready();
}

static void stopOperation() {
  founderPhases::operating(false);
  resumePlans = intentActive = false;
  restMode_setEnabled(true, false);
  founderOutputTest::stop();
  founderOutputs::stopTest();
  founderOutputs::interlock(true, wifiOTA_requiresSetup());
  founderEquipment::stopAll();
}

static const char* pauseAndSave() {
  // Even a repeated Pause or an unconfirmed write fences older HTTP input.
  ++operationChanges;
  stopOperation();
  const bool restSaved = restMode_setEnabled(true, true);
  const bool intentSaved = saveOperationIntent(true);
  // Either Pause record prevents a reboot into Run. If neither was
  // confirmed, try the independent marker before returning the failure.
  if (!restSaved && !intentSaved) storeRecoveryBlock(true);
  if (!restSaved) return "REST_INVALID";
  if (!intentSaved) return "INTENT_INVALID";
  return storeRecoveryBlock(false) ? nullptr : "SAVE_UNCONFIRMED";
}

static bool clearFanModes() {
  const bool first = fan_setManual(1, 0, true);
  const bool second = fan_setManual(2, 0, true);
  return first && second;
}

bool setRest(bool enabled) {
  if (enabled) {
    pauseWriteFailure = pauseAndSave();
    // Always try both fan stores even when a primary Pause write failed.
    if (!clearFanModes() && !pauseWriteFailure) pauseWriteFailure = "FAN_SAVE";
    if (!pauseWriteFailure) resumeFailed = false;
    return !pauseWriteFailure;
  }
  resumePlans = false;
  if (!canResume()) return false;
  ++operationChanges;
  // Close the Rest gate before replacing a Pause intent with a new release.
  if (restMode_isEnabled() && !intentActive && !restMode_setEnabled(true, true)) return false;
  const bool intentSaved = clearFanModes() && saveOperationIntent(false);
  if (!intentSaved || !restMode_setEnabled(false, true)) {
    stopOperation();
    // A rejected Rest release is safe if the byte still reads Pause.
    // If the intent failed first, we must explicitly close the Rest gate.
    const bool restPaused = intentSaved ? restMode_settingsReady() : restMode_setEnabled(true, true);
    if (!restPaused && !saveOperationIntent(true)) {
      pauseWriteFailure = "SAVE_UNCONFIRMED";
      storeRecoveryBlock(true);
    }
    return false;
  }
  founderOutputs::interlock(false, wifiOTA_requiresSetup());
  intentActive = true;
  founderPhases::operating(true);
  resumeFailed = false;
  return true;
}
// A shared journal failure invalidates the operating release immediately.
// A per-pump budget fault is isolated by the equipment layer.
static bool pauseOnEquipmentFault() {
  if (!intentActive || founderEquipment::settingsReady()) return false;
  setRest(true);
  resumeFailed = true;
  return true;
}
static const char* scheduleResumeBlocker(const founderClock::CalendarTime& calendar) {
  if (founderOutputTest::running()) return "OUTPUT_TEST";
  if (!founderEquipment::hasPlans()) return "NO_AUTOMATION";
  if (!calendar.epoch) return "WAIT_TIME";
  if (!allSettingsReady()) return "STORAGE";
  if (!founderOutputs::ready()) return "OUTPUT_INIT";
  if (founderOutputs::inhibited()) return "OTA";
  if (wifiOTA_requiresSetup() || wifiOTA_isTesting()) return "SETUP";
  return nullptr;
}

void loop() {
  auto& job = founderProfiles::registry().job;
  if (job.state != founderProfiles::State::Idle && (!pausedForMaintenance() || founderOutputTest::running()))
    job = founderProfiles::Job{};
  const auto calendar = founderClock::calendar();
  if (intentActive && restMode_isEnabled() && !resumeFailed) {
    resumePlans = true;
  }
  checkPendingRelease();
  if (resumePlans && !scheduleResumeBlocker(calendar)) {
    resumeFailed = !setRest(false);
  }
  founderVirtualSensors::loop();
  founderEquipment::loop(calendar);
  pauseOnEquipmentFault();
  founderEquipment::recordEvents(calendar);
  founderPhases::operating(intentActive && !restMode_isEnabled() && !founderOutputs::inhibited());
  founderHistory::loop();
  noteControlPass();
}
enum HealthFault : uint8_t {
  OtaBootFault = 1, PauseSaveFault = 2, ResumeFault = 4, SettingsFault = 8,
  OutputInitFault = 16, FanFault = 32,
};

static uint8_t activeHealthFaults(bool settingsOk, bool outputsReady) {
  uint8_t faults = 0;
  if (bootAcceptanceBlocksOperation()) faults |= OtaBootFault;
  if (pauseSaveReason()) faults |= PauseSaveFault;
  if (resumeFailed) faults |= ResumeFault;
  if (!settingsOk) faults |= SettingsFault;
  if (!outputsReady || founderOutputs::ledFault(0) || founderOutputs::ledFault(2)) faults |= OutputInitFault;
  if (fan_hasTachoFault()) faults |= FanFault;
  return faults;
}

uint8_t activeFaultMask() {
  return activeHealthFaults(allSettingsReady(), founderOutputs::ready());
}

bool hasFault() {
  return activeFaultMask() != 0;
}
struct ClimatePreview {
  const char* temperatureSource = nullptr;
  const char* humiditySource = nullptr;
  const char* commonSource = nullptr;
  founderVirtualClimate::Reading reading;
};

static ClimatePreview climatePreview(uint32_t now = millis()) {
  constexpr uint32_t RefreshMs = 8000;
  static founderVirtualClimate::Reading held;
  static ClimateInputs heldSources;
  static uint32_t refreshedAt = 0;
  ClimatePreview preview;
  if (*climateInputs.temperature) {
    preview.temperatureSource = climateInputs.temperature;
    preview.humiditySource = climateInputs.humidity;
  } else {
    const auto temperature = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
    const auto humidity = signalRegistry_read(SIGNAL_CLIMATE_HUMIDITY_PCT);
    if (!temperature.valid || !humidity.valid || strcmp(temperature.source, humidity.source)) {
      held = {};
      return preview;
    }
    preview.temperatureSource = temperature.source;
    preview.humiditySource = humidity.source;
  }
  if (!strcmp(preview.temperatureSource, preview.humiditySource)) {
    preview.commonSource = preview.temperatureSource;
  }
  if (held.quality == grovaSignal::Quality::Valid && now - refreshedAt < RefreshMs &&
      now - held.sampledAtMs < founderAutomation::InputMaxAgeMs &&
      !strcmp(heldSources.temperature, preview.temperatureSource) && !strcmp(heldSources.humidity, preview.humiditySource)) {
    const auto t = founderDevices::readInstance({preview.temperatureSource, SIGNAL_CLIMATE_TEMPERATURE_C}, now);
    const auto h = founderDevices::readInstance({preview.humiditySource, SIGNAL_CLIMATE_HUMIDITY_PCT}, now);
    if (founderVirtualClimate::pairTiming(t, h).quality == grovaSignal::Quality::Valid &&
        grovaClimate::temperatureSupported(t.value) && h.value >= 0 && h.value <= 100) {
      preview.reading = held;
      preview.reading.ageMs = now - held.sampledAtMs;
      return preview;
    }
  }
  preview.reading = founderDevices::readClimatePair(preview.temperatureSource, preview.humiditySource, now);
  held = preview.reading;
  if (held.quality == grovaSignal::Quality::Valid) {
    snprintf(heldSources.temperature, sizeof(heldSources.temperature), "%s", preview.temperatureSource);
    snprintf(heldSources.humidity, sizeof(heldSources.humidity), "%s", preview.humiditySource);
    refreshedAt = now;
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
  j["api_version"] = 1;
  j["cube_id"] = identity;
  j["firmware_name"] = "GROVA";
  // Keep the version used by status inside the image identity record.
  static constexpr char FirmwareImageIdentity[] =
      "\x1e" "GROVA-FOUNDER-S3:" GROVA_FIRMWARE_VERSION "\0" GROVA_OTA_CAPABILITIES;
  constexpr size_t VersionOffset =
      sizeof(FirmwareImageIdentity) - sizeof(GROVA_FIRMWARE_VERSION) - sizeof(GROVA_OTA_CAPABILITIES);
  j["firmware_version"] = FirmwareImageIdentity + VersionOffset;
  static const uint16_t chipRevision = [] {
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    return chip.full_revision;
  }();
  j["chip_revision"] = chipRevision;
  j["firmware_build_env"] = GROVA_BUILD_ENV;
#ifdef GROVA_SIGNED_OTA
  j["ota_publisher_ed25519"] = GROVA_OTA_KEY_HEX;
#endif
  j["firmware_build_date"] = GROVA_BUILD_DATE;
  j["firmware_build_time"] = GROVA_BUILD_TIME;
  if (const auto* description = esp_ota_get_app_description()) {
    // The SDK's formatted helper may return only a prefix of this digest.
    char elfSha256[65];
    formatDigest(description->app_elf_sha256, elfSha256);
    j["firmware_elf_sha256"] = elfSha256;
  }
  if (*runningImageSha256) j["firmware_image_sha256"] = runningImageSha256;
  else j["firmware_image_sha256"] = nullptr;
  const auto* partition = esp_ota_get_running_partition();
  const char* acceptance = bootAcceptanceStatus();
  const bool knownSlot = founderOta::validSlot(partition);
  if (knownSlot || acceptance) {
    auto ota = j["firmware_ota"].to<JsonObject>();
    if (knownSlot) {
      ota["running_slot"] = partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0 ? "ota_0" : "ota_1";
      ota["state"] = otaPartitionState(partition);
    }
    if (acceptance) ota["acceptance"] = acceptance;
    if (rollbackStatus) j["ota_rollback"] = rollbackStatus;
  }
  if (updateTest.ran) {
    auto test = j["update_self_test"].to<JsonObject>();
    test["image"] = updateTest.image;
    test["pause"] = updateTest.pause;
    test["settings"] = updateTest.settings;
    test["drivers"] = updateTest.drivers;
    test["idle"] = updateTest.idle;
    test["confirmed"] = bootAcceptance == BootAcceptance::Accepted;
  }
  j["hardware_profile"] = GROVA_BOARD_PROFILE_ID;
  j["uptime_s"] = uint64_t(esp_timer_get_time()) / 1000000;
  if (*bootSessionId) j["boot_session_id"] = bootSessionId;
#ifdef ARDUINO_ARCH_ESP32
  // One allocator snapshot for the current free space, usable size and largest block.
  multi_heap_info_t heap{};
  heap_caps_get_info(&heap, MALLOC_CAP_INTERNAL);
  j["free_heap"] = heap.total_free_bytes;
  j["minimum_free_heap"] = heap.minimum_free_bytes;
  j["largest_free_heap_block"] = heap.largest_free_block;
#else
  j["free_heap"] = ESP.getFreeHeap();
#endif
  // HTTP status, serial status and MQTT telemetry run on the Founder loop task.
  j["minimum_free_loop_stack"] = uxTaskGetStackHighWaterMark(nullptr);
  j["task_count"] = uxTaskGetNumberOfTasks();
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
  auto cutoffRow = j["timed_digital_cutoff"].to<JsonObject>();
  cutoffRow["deadline_count"] = cutoff.deadlineCount;
  cutoffRow["last_lag_us"] = cutoff.lastLagUs;
  cutoffRow["max_lag_us"] = cutoff.maxLagUs;
  if (cutoff.deadlineCount && view == StatusView::Local) {
    auto ports = cutoffRow["outputs"].to<JsonObject>();
    for (unsigned i = 0; i < 3; ++i) {
      const auto& counter = cutoff.outputs[i];
      if (!counter.deadlineCount) continue;
      auto port = ports[founder::OUTPUTS[i].id].to<JsonObject>();
      port["deadline_count"] = counter.deadlineCount;
      port["last_lag_us"] = counter.lastLagUs;
      port["max_lag_us"] = counter.maxLagUs;
    }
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
  if (view == StatusView::Local) {
    auto monitor = j["system_monitor"].to<JsonObject>();
    if (knownSlot) {
      monitor["slot_bytes"] = partition->size;
      if (runningImageBytes) monitor["app_bytes"] = runningImageBytes;
    }
#ifdef ARDUINO_ARCH_ESP32
    monitor["heap_bytes"] = heap.total_free_bytes + heap.total_allocated_bytes;
    founderMonitor::append(monitor);
#endif
    const auto page = founderWeb::dashboardTiming();
    auto timing = j["dashboard_http_timing"].to<JsonObject>();
    timing["active"] = page.active;
    timing["completed"] = page.completed;
    timing["timeouts"] = page.timeouts;
    timing["errors"] = page.errors;
    timing["busy"] = page.busy;
    timing["max_elapsed_ms"] = page.maxElapsedMs;
    timing["max_step_us"] = page.maxStepUs;
    const auto in = founderWeb::inputTiming();
    auto read = j["http_input"].to<JsonObject>();
    read["slots"] = in.slots;
    read["external_slots"] = in.externalSlots;
    read["active"] = in.active;
    read["max_active"] = in.maxActive;
    read["complete"] = in.complete;
    read["rejected"] = in.rejected;
    read["idle"] = in.idle;
    read["timeouts"] = in.timeouts;
    read["disconnected"] = in.disconnected;
    read["errors"] = in.errors;
    read["max_elapsed_ms"] = in.maxElapsedMs;
    read["max_step_us"] = in.maxStepUs;
  }
  if (statusHttpTiming.last.status) {
    statusHttpTiming.write(j["status_http_timing"].to<JsonObject>());
  }
  j["status_http_send_failures"] = statusHttpTiming.sendFailureCount;
  if (lastStatusWriteFailure.reason) {
    auto failed = j["last_status_write_failure"].to<JsonObject>();
    failed["reason"] = lastStatusWriteFailure.reason;
    failed["phase"] = lastStatusWriteFailure.phase;
    failed["requested_bytes"] = lastStatusWriteFailure.requested;
    failed["accepted_bytes"] = lastStatusWriteFailure.accepted;
  }
  appendRouteTimings(j, "preview_http_timing", PreviewRouteNames, previewHttpTiming, true);
  appendRouteTimings(j, "snapshot_http_timing", SnapshotRouteNames, snapshotHttpTiming, true);
  if (controlHttpTiming.last.status) {
    auto timing = j["control_http_timing"].to<JsonObject>();
    controlHttpTiming.write(timing);
    timing["fallback_count"] = controlHttpFallbacks;
    timing["send_failure_count"] = controlHttpTiming.sendFailureCount;
  }
  j["reset_reason"] = founderEvents::resetReasonName();
  j["flash_bytes"] = ESP.getFlashChipSize();
  const uint32_t psramBytes = ESP.getPsramSize();
  j["psram_bytes"] = psramBytes;
  if (psramBytes) {
    j["free_psram"] = ESP.getFreePsram();
    j["minimum_free_psram"] = ESP.getMinFreePsram();
    j["largest_free_psram_block"] = ESP.getMaxAllocPsram();
  }
  const bool settingsOk = allSettingsReady(), outputsReady = founderOutputs::ready();
  const uint8_t faults = activeHealthFaults(settingsOk, outputsReady);
  static constexpr struct { HealthFault flag; const char* code; } faultCodes[] = {
      {OtaBootFault, "OTA_BOOT"}, {PauseSaveFault, "PAUSE_SAVE_FAILED"},
      {ResumeFault, "RESUME_FAILED"}, {SettingsFault, "SETTINGS"},
      {OutputInitFault, "OUTPUT_INIT"}, {FanFault, "FAN_FAULT"},
  };
  auto active = j["active_faults"].to<JsonArray>();
  const char* warning = nullptr;
  for (const auto& fault : faultCodes) {
    if (faults & fault.flag) {
      if (!warning) warning = fault.code;
      active.add(fault.code);
    }
  }
  j["warning"] = warning ? warning : "OK";
  j["healthy"] = faults == 0;
  j["settings_ok"] = settingsOk;
  auto checks = j["settings_checks"].to<JsonObject>();
  checks["application"] = applicationSettingsReady();
  const bool equipmentOk = founderEquipment::settingsReady();
  checks["equipment"] = equipmentOk;
  if (view == StatusView::Local && (!equipmentOk || founderEquipment::pumpBudgetRepairNeeded())) {
    founderEquipment::appendStorageChecks(j["equipment_storage_checks"].to<JsonObject>());
  }
  checks["pause"] = restMode_settingsReady();
  checks["clock"] = time_settingsReady();
  checks["fan"] = fanPolicy_settingsReady();
  if (!fanPolicy_settingsReady() && view == StatusView::Local) {
    auto channels = j["fan_policy_checks"].to<JsonObject>();
    channels["FAN1"] = fanPolicy_channelReady(1);
    channels["FAN2"] = fanPolicy_channelReady(2);
  }
  checks["wifi"] = wifiOTA_storageReady();
  checks["sensor_profiles"] = founderProfiles::registry().ready;
  if (settingsReady) {
    auto optionalChecks = j["optional_settings_checks"].to<JsonObject>();
    optionalChecks["climate_inputs"] = climateInputsOk;
    optionalChecks["targets"] = targetsOk;
  }
  j["outputs_ready"] = outputsReady;
  if (view == StatusView::Local) {
    if (bootNvs.total_entries) {
      auto counters = j["boot_nvs"].to<JsonObject>();
      counters["total_entries"] = bootNvs.total_entries;
      counters["used_entries"] = bootNvs.used_entries;
      counters["free_entries"] = bootNvs.free_entries;
      counters["namespace_count"] = bootNvs.namespace_count;
    } else {
      j["boot_nvs"] = nullptr;
    }
    founderHistory::appendRetention(j["history_retention"].to<JsonObject>());
    founderPhases::append(j["profile_phase"].to<JsonObject>());
    founderUsage::append(j["usage_meters"].to<JsonObject>());
    auto records = j["local_records"].to<JsonObject>();
    founderPhases::appendRecord(records);
    founderUsage::appendRecord(records);
    const auto& offsets = founderOffsets::registry();
    founderStorage::appendRecord(records, "sensor_offsets", offsets.ready, offsets.table);
    const auto& profiles = founderProfiles::registry();
    founderStorage::appendRecord(records, "sensor_profiles", profiles.ready, profiles.table);
    founderEquipment::appendPumpRecords(j["pump_records"].to<JsonObject>());
  }
  j["oled_present"] = founderDisplay::present();
  j["display"]["controller"] = founderDisplay::controller();
  if (view == StatusView::Local) j["oled_language"] = founderDisplay::language();
  j["display"]["rotation"] = founderDisplay::rotation();
  j["display"]["offset"] = founderDisplay::offset();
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
    const auto transfer = wifiOTA_lastFailedTransfer();
    if (transfer.totalBytes) {
      auto progress = j["ota_last_failed_transfer"].to<JsonObject>();
      progress["written_bytes"] = transfer.writtenBytes;
      progress["total_bytes"] = transfer.totalBytes;
    }
    j["ota_hostname_settings_ok"] = wifiOTA_hostnameSettingsOk();
    j["ota_hostname_prefix"] = wifiOTA_savedHostnamePrefix();
    if (otaReady) j["ota_hostname"] = wifiOTA_hostname();
  }
  j["mqtt_connected"] = founderNetwork::connected();
  j["time_synced"] = calendar.epoch != 0;
  j["time_source"] = calendar.epoch ? time_getSourceName() : "none";
  j["manual_time_available"] = founderClock::manualTimeAvailable();
  j["manual_time_rtc_available"] = founderClock::manualRtcWriteAvailable();
  j["epoch_s"] = calendar.epoch;
  j["rest_mode"]["enabled"] = restMode_isEnabled();
  const char* pauseReason = pauseSaveReason();
  j["pause_save_failed"] = pauseReason != nullptr;
  if (pauseReason) j["pause_save_reason"] = pauseReason;
  j["automation_supported"] = true;
  j["schedule_timezone"] = founderClock::timezoneName();
  JsonArray zones = j["schedule_timezones"].to<JsonArray>();
  for (const auto& zone : founderClock::Timezones) zones.add(zone.name);
  j["schedule_resume_pending"] = resumePlans;
  j["rapid_restart_pause"] = rapidRestartPause;
  if (resumePlans) {
    if (const char* blocker = scheduleResumeBlocker(calendar)) j["schedule_resume_blocker"] = blocker;
  }
  j["schedule_run_enabled"] = intentActive;
  j["schedule_resume_error"] = resumeFailed;
  const auto next = founderEquipment::nextAction(
      calendar, view == StatusView::Local ? j["schedule_changes"].to<JsonObject>() : JsonObject{});
  if (next.name) {
    auto action = j["next_action"].to<JsonObject>();
    action["name"] = next.name;
    action["minute"] = next.minute;
    action["tomorrow"] = next.tomorrow;
    action["days_ahead"] = next.daysAhead;
    action["percent"] = next.percent;
    action["pulse"] = next.pulse;
    action["variable"] = next.variable;
  }
  j["output_roles_assigned"] = founderEquipment::hasAssignments();
  j["equipment_revision"] = founderEquipment::localRevision();
  if (founderEquipment::pumpBudgetRepairNeeded()) j["pump_budget_repair_needed"] = true;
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
  if (view == StatusView::Local) {
    const auto sample = founderClock::rtcBootSample();
    if (sample.epoch) {
      auto boot = j["rtc"]["boot_sample"].to<JsonObject>();
      boot["epoch_s"] = sample.epoch;
      boot["uptime_ms"] = sample.uptimeMs;
      boot["backup_configured"] = sample.backupConfigured;
    } else {
      j["rtc"]["boot_sample"] = nullptr;
    }
  }
  j["rtc"]["last_read_ok"] = rtc_lastReadOk();
  j["rtc"]["last_write_ok"] = rtc_lastWriteOk();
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
    environment[physicalSignals::EnvironmentKeys[n]] = item["value"];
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
    const auto usage = fanHw_commandUsage(fan);
    auto command = f["commanded_usage_since_boot"].to<JsonObject>();
    command["on_ms"] = usage.onMs;
    command["starts"] = usage.starts;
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
int exactSignal(const String& source, const String& quantity, String& output) {
  if (!founderDevices::validSourceId(source.c_str(), source.length()) || !quantity.length() ||
      quantity.length() > 64 || strlen(quantity.c_str()) != quantity.length()) {
    output = R"({"error":"SIGNAL_QUERY","message":"Provide one exact source and signal"})";
    return 400;
  }
  unsigned id;
  if (!founderAutomation::quantityId(quantity.c_str(), id)) {
    output = R"({"error":"SIGNAL_NOT_FOUND","message":"Unknown signal quantity"})";
    return 404;
  }
  const auto sample = founderAutomation::readSample(id, source.c_str(), millis());
  JsonDocument row;
  row["source"] = source;
  row["signal"] = quantity;
  row["unit"] = founderAutomation::quantityUnit(id);
  row["quality"] = grovaSignal::label(sample.quality);
  if (sample.quality == grovaSignal::Quality::Valid) row["value"] = sample.value;
  else row["value"] = nullptr;
  if (!sample.sampleTimeKnown || sample.ageMs == UINT32_MAX) {
    row["sampled_at_ms"] = nullptr;
    row["age_ms"] = nullptr;
    if (sample.ageMs != UINT32_MAX) {
      row["age_upper_bound_ms"] = sample.ageMs;
      const auto* input = founderMqttInputs::bank().find({source.c_str(), founderAutomation::physicalSignalId(id)});
      if (input && sample.quality == grovaSignal::Quality::Valid) row["sample_epoch_s"] = input->epoch;
    }
  } else {
    row["sampled_at_ms"] = sample.sampledAtMs;
    row["age_ms"] = sample.ageMs;
  }
  return founderJson::writeBoundedObject(output, row, 1024) ? 200 : 503;
}
bool signalsStatus(String& output) {
  const uint32_t now = millis();
  String snapshot;
  if (!snapshot.concat('{') || !founderDevices::appendJson(snapshot, now) ||
      !snapshot.concat(",\"virtual_sensors\":") ||
      !founderVirtualSensors::appendTelemetry(snapshot, now)) return false;
  const auto& inputs = founderMqttInputs::bank();
  if (inputs.count) {
    if (!snapshot.concat(",\"mqtt_inputs\":[")) return false;
    JsonDocument reading;
    for (unsigned i = 0; i < inputs.count; ++i) {
      founderMqttInputs::appendReading(reading.to<JsonObject>(), inputs.entries[i], now);
      if ((i && !snapshot.concat(',')) || !founderJson::appendObject(snapshot, reading)) return false;
    }
    if (!snapshot.concat(']')) return false;
  }
  if (!snapshot.concat('}')) return false;
  output = std::move(snapshot);
  return true;
}

static bool result(String& r, bool ok, const char* message, const char* error = nullptr) {
  JsonDocument j;
  j["ok"] = ok;
  j["message"] = message;
  if (!ok) j["error"] = error ? error : "COMMAND_REJECTED";
  founderJson::writeBoundedObject(r, j, 1024);
  return ok;
}

int previewRestore(const String& body, String& output) {
  JsonDocument request, reply;
  founderStorage::RestoreSize estimate;
  String message;
  const char* scope = nullptr;
  bool valid = false;
  if (body.length() <= founderEquipment::BackupMaxBytes && founderJson::readStrictObject(body, request) &&
      request.size() == 2 && request["expected_revision"].is<uint32_t>()) {
    const auto format = request["backup"]["format"].as<JsonString>();
    if (format == "grova-core-equipment") {
      scope = "equipment";
      valid = founderEquipment::restoreBackup(request.as<JsonObjectConst>(), message, true, &estimate,
                                             reply.to<JsonObject>());
    } else if (format == "grova-virtual-climate") {
      scope = "virtual_sensors";
      valid = founderVirtualSensors::restoreBackup(request.as<JsonObjectConst>(), message, true, &estimate.recordBytes);
    } else if (format == "grova-dashboard-layout") {
      scope = "dashboard_layout";
      const auto backup = request["backup"].as<JsonObjectConst>();
      if (backup.size() == 3 && backup["version"].is<unsigned>() && backup["version"].as<unsigned>() == 1) {
        const auto* error = founderDashboard::save(prefs, settingsReady, backup["layout"], request["expected_revision"],
                                                   true, &estimate.recordBytes);
        valid = !error;
        if (error) message = error->message;
      }
    }
  }
  reply["valid"] = valid;
  if (scope) reply["scope"] = scope;
  if (valid) {
    reply["expected_revision"] = request["expected_revision"];
    reply["boot_session_id"] = bootSession();
    const auto stats = founderStorage::inspectNvs();
    auto space = reply["nvs"].to<JsonObject>();
    space["record_bytes"] = estimate.recordBytes;
    if (estimate.initialBudgetEntries) space["initial_budget_entries"] = estimate.initialBudgetEntries;
    space["minimum_entries"] = estimate.minimumEntries();
    if (stats.total_entries) space["free_entries"] = stats.free_entries;
    else space["free_entries"] = nullptr;
  } else {
    reply["error"] = "RESTORE_PREVIEW_INVALID";
    reply["message"] = message.length() ? message.c_str() : "Expected a supported configuration backup and revision";
  }
  if (!founderJson::writeBoundedObject(output, reply, 1024)) return 503;
  return valid ? 200 : 400;
}

static const char* reserveOutputCommand(const char* id, uint32_t expiry, uint32_t epoch) {
  if (expiry - epoch > 60) return "Output command deadline must be within 60 seconds";

  // An expired reservation may be reused. A backward clock step must not make its packet valid again.
  latestOutputCommandEpoch = std::max(latestOutputCommandEpoch, epoch);
  if (expiry <= latestOutputCommandEpoch) return "Output command deadline has already passed";

  OutputCommandReservation* available = nullptr;
  for (auto& command : outputCommands) {
    if (command.expiry <= latestOutputCommandEpoch) {
      if (!available) available = &command;
    } else if (strcmp(command.id, id) == 0) {
      return "Duplicate command";
    }
  }
  if (!available) return "Output command window is full";
  strcpy(available->id, id);
  available->expiry = expiry;
  return nullptr;
}

int dashboardLayout(String& output) {
  return founderDashboard::snapshot(prefs, settingsReady, output);
}

static bool exactString(JsonVariantConst value, const char* expected = nullptr) {
  const auto text = value.as<JsonString>();
  return text && strlen(text.c_str()) == text.size() && (!expected || !strcmp(expected, text.c_str()));
}

// Translate one reviewed setting into an existing local command. Never
// dispatch a command or extra field supplied by the archive itself.
static bool settingCommand(JsonObjectConst step, JsonDocument& command) {
  const auto scope = step["scope"], before = step["expected"], value = step["value"];
  uint32_t fingerprint;
  if (!founderEquipment::settingsReady() || !founderVirtualSensors::releaseFingerprint(fingerprint) ||
      step.size() != 8u + !step["cmd_id"].isUnbound() + !step["expires_at_s"].isUnbound() ||
      !step["confirm"].is<bool>() || !step["confirm"].as<bool>() ||
      !exactString(step["boot_session_id"], bootSessionId) || !*bootSessionId ||
      !step["expected_revision"].is<uint32_t>() ||
      step["expected_revision"].as<uint32_t>() != founderEquipment::localRevision() ||
      !step["expected_dependency_revision"].is<uint32_t>() ||
      step["expected_dependency_revision"].as<uint32_t>() != founderVirtualSensors::localRevision()) return false;
  command["boot_session_id"] = step["boot_session_id"];
  for (const char* key : {"cmd_id", "expires_at_s"}) {
    if (!step[key].isUnbound()) command[key] = step[key];
  }
  if (exactString(scope, "climate_targets")) {
    if (!targetsOk || before.size() != 2 || value.size() != 2 ||
        !before["temperature_c"].is<float>() || before["temperature_c"].as<float>() != targets.temperature ||
        !before["humidity_pct"].is<float>() || before["humidity_pct"].as<float>() != targets.humidity ||
        !value["temperature_c"].is<float>() || !value["humidity_pct"].is<float>()) return false;
    command["cmd"] = "set_targets";
    command["temperature_c"] = value["temperature_c"];
    command["humidity_pct"] = value["humidity_pct"];
  } else if (exactString(scope, "climate_inputs")) {
    const bool fixed = *climateInputs.temperature;
    if (!climateInputsOk || before.size() != (fixed ? 3u : 1u) ||
        !exactString(before["mode"], fixed ? "fixed" : "auto") ||
        (fixed && (!exactString(before["temperature_source"], climateInputs.temperature) ||
                   !exactString(before["humidity_source"], climateInputs.humidity)))) return false;
    command["cmd"] = "set_climate_inputs";
    command["mode"] = value["mode"];
    if (exactString(value["mode"], "fixed") && value.size() == 3) {
      if (!exactString(value["temperature_source"]) || !exactString(value["humidity_source"])) return false;
      command["temperature_source"] = value["temperature_source"];
      command["humidity_source"] = value["humidity_source"];
    } else if (!exactString(value["mode"], "auto") || value.size() != 1) return false;
  } else if (exactString(scope, "rtc_enabled")) {
    if (!time_settingsReady() || !before.is<bool>() || before.as<bool>() != rtc_isEnabled() ||
        !value.is<bool>()) return false;
    command["cmd"] = "set_rtc_config";
    command["enabled"] = value;
  } else if (exactString(scope, "schedule_timezone")) {
    if (!time_settingsReady() || !exactString(before, founderClock::timezoneName()) || !exactString(value))
      return false;
    command["cmd"] = "set_schedule_timezone";
    command["timezone"] = value;
  } else if (exactString(scope, "saved_ota_hostname_prefix")) {
    if (!wifiOTA_hostnameSettingsOk() || !exactString(before, wifiOTA_savedHostnamePrefix()) || !exactString(value))
      return false;
    command["cmd"] = "set_ota_hostname";
    command["prefix"] = value;
  } else if (exactString(scope, "history_limit")) {
    if (!founderHistory::validRetention(before) || !founderHistory::retentionMatches(before) ||
        !founderHistory::validRetention(value)) return false;
    command["cmd"] = "set_history_retention";
    command["confirm"] = true;
    command["expected_limit"] = before;
    command["limit"] = value;
  } else if (exactString(scope, "display_geometry")) {
    if (before.size() != 3 || value.size() != 3 || !exactString(before["controller"], founderDisplay::controller()) ||
        !before["rotation"].is<unsigned>() || before["rotation"].as<unsigned>() != founderDisplay::rotation() ||
        !before["offset"].is<unsigned>() || before["offset"].as<unsigned>() != founderDisplay::offset() ||
        !value["rotation"].is<unsigned>() || !value["offset"].is<unsigned>()) return false;
    const char* model = exactString(value["controller"], "SH1107") ? "sh1107" :
                        exactString(value["controller"], "SSD1306") ? "ssd1306" :
                        exactString(value["controller"], "SSD1312") ? "ssd1312" :
                        exactString(value["controller"], "SSD1317") ? "ssd1317" : nullptr;
    if (!model) return false;
    command["cmd"] = "set_display_config";
    command["controller"] = model;
    command["rotation"] = value["rotation"];
    command["offset"] = value["offset"];
  } else return false;
  return !command.overflowed();
}

// A single output command has one target and one kind of demand. Never
// discard a caller's stop or time limit when dispatching another field.
static bool singleDemand(JsonObjectConst request, bool raw, bool timed) {
  const auto target = request[raw ? "output" : "id"].as<JsonString>();
  if (!target || !target.size() || strlen(target.c_str()) != target.size() ||
      !request[raw ? "id" : "output"].isUnbound()) return false;
  const bool state = !request["state"].isUnbound();
  const bool percent = !request["percent"].isUnbound();
  if (timed) return !state && !percent && founderEquipment::validPulseFields(request);
  if (state == percent || !request["runtime_ms"].isUnbound() || !request["event_id"].isUnbound()) return false;
  if (state) return request["state"].is<bool>();
  const auto level = request["percent"];
  return level.is<float>() && level.as<float>() >= 0 && level.as<float>() <= 100;
}

static bool usableCommandId(const char* id) {
  bool nonblank = false;
  for (; *id; ++id) {
    if (uint8_t(*id) < 32 || *id == 127) return false;
    if (*id != ' ') nonblank = true;
  }
  return nonblank;
}

static bool configureEquipmentCommand(JsonObjectConst j, String& response) {
  String message;
  if (!j["start_plans"].isUnbound() && !j["start_plans"].is<bool>()) {
    return result(response, false, "Invalid plan start flag", "COMMAND_VALIDATION");
  }
  if (!j["pause_before_save"].isUnbound() && !j["pause_before_save"].is<bool>()) {
    return result(response, false, "Invalid pause flag", "COMMAND_VALIDATION");
  }
  const bool pauseBeforeSave = j["pause_before_save"] | false;
  const bool startPlans = j["start_plans"] | false;
  const bool retryPause = restMode_isEnabled() && pauseWriteFailure;
  if (pauseBeforeSave) {
    if (startPlans) {
      return result(response, false, "A paused save cannot start plans", "COMMAND_VALIDATION");
    }
    if (!j["expected_revision"].is<uint32_t>()) {
      return result(response, false, "A paused save requires the current equipment revision", "EQUIPMENT_REVISION");
    }
  } else if (!settingsReady || !operationIntentValid || !restMode_settingsReady() ||
             recoveryBlock == RecoveryBlock::Inherited || (retryPause && startPlans)) {
    // A failed stop with readable gates can be retried by a paused save.
    // Unreadable records or a block from a prior boot need explicit Pause.
    return result(response, false, "Persist Pause before repairing equipment", "PAUSE_REQUIRED");
  }
  // Repair can recreate a released revision or inherit an unpinned legacy Run.
  // Close both gates first, including a failed attempt to persist Pause at boot.
  if (pauseBeforeSave || retryPause || (restMode_isEnabled() && intentActive)) {
    if (!founderEquipment::configure(j, message, true)) {
      return result(response, false, message.c_str());
    }
    if (!setRest(true)) {
      return result(response, false, "Could not persist Pause; configuration unchanged", "SETTINGS_STORAGE");
    }
  }
  bool ok = founderEquipment::configure(j, message);
  if (ok && startPlans && founderEquipment::hasPlans()) {
    ok = setRest(false);
    message = ok ? "Devices and automation saved; operation enabled"
                 : "Saved, but operation remains paused; check storage and interlocks";
  }
  return result(response, ok, message.c_str());
}

static bool applyActionsCommand(JsonObjectConst j, String& response, uint32_t commandEpoch, uint32_t expiry) {
  if (!allSettingsReady() || bootAcceptanceBlocksOperation() || pauseWriteFailure ||
      founderOutputTest::running() || restMode_isEnabled()) {
    return result(response, false, "Manual actions are blocked", "CONTROL_INTERLOCK");
  }
  String message;
  const auto applied = founderEquipment::applyActions(j["actions"].as<JsonArrayConst>(), message, commandEpoch, expiry);
  if (applied == founderEquipment::ActionResult::Rejected)
    return result(response, false, message.c_str(), "ACTION_INVALID");
  if (applied == founderEquipment::ActionResult::Failed) {
    const bool saved = setRest(true);
    return result(response, false, saved ? "Action failed during execution. Paused. Check state before retrying"
                                        : "Action failed during execution. Pause storage unconfirmed. Check state",
                  saved ? "ACTION_FAILED" : "SETTINGS_STORAGE");
  }
  return result(response, true, "Manual actions applied");
}

static bool pauseCommand(String& response, bool retry = false) {
  if (setRest(true)) return result(response, true, "Outputs off. Pause saved");
  // Only stop_all retries. Preserve the first failure in its receipt even
  // if the second write has already cleared the status warning.
  const bool recovered = retry && setRest(true);
  return result(response, false, recovered ? "Outputs off. Pause saved on retry. Check status"
                                          : "Outputs off. Pause storage unconfirmed. Retry Pause",
                "SETTINGS_STORAGE");
}

static bool operateDeviceCommand(JsonObjectConst j, String& response, bool stop,
                                 uint32_t commandEpoch, bool remote) {
  if (stop && founderEquipment::planEnabled(j["id"] | "")) {
    return pauseCommand(response);
  }
  founderOutputs::interlock(restMode_isEnabled(), wifiOTA_requiresSetup());
  String message;
  const bool ok = founderEquipment::operate(j, message, commandEpoch, remote);
  if (pauseOnEquipmentFault()) {
    return result(response, false, pauseSaveReason() ? "Equipment storage fault. Pause storage unconfirmed"
                                                    : "Equipment storage fault. Operation paused",
                  "SETTINGS_STORAGE");
  }
  return result(response, ok, message.c_str());
}

static bool setManualTimeCommand(JsonObjectConst j, String& response) {
  if (!restMode_isEnabled()) return result(response, false, "Pause operation before setting the clock", "PAUSE_REQUIRED");
  const JsonVariantConst rtcField = j["write_rtc"];
  if (!rtcField.isUnbound() && !rtcField.is<bool>()) {
    return result(response, false, "Invalid hardware clock option", "COMMAND_VALIDATION");
  }
  const bool writeRtc = rtcField.as<bool>();
  const uint32_t stamp = j["epoch_s"].as<uint32_t>();
  const bool allowed = j["epoch_s"].is<uint32_t>() && founderClock::canSetManualEpoch(stamp, writeRtc);
  // Setting the clock may clear WAIT_TIME in this same control pass.
  if (allowed && !pausedForMaintenance() && !setRest(true))
    return result(response, false, "Could not persist Pause before setting the clock", "SETTINGS_STORAGE");
  if (!allowed || !founderClock::setManualEpoch(stamp, writeRtc)) {
    if (writeRtc) return result(response, false, "Hardware clock write unavailable or failed", "CLOCK_UNAVAILABLE");
    return result(response, false, "Manual time unavailable or outside the supported range", "CLOCK_UNAVAILABLE");
  }
  if (writeRtc) return result(response, true, "Hardware clock verified; operation remains paused");
  return result(response, true, "Manual time set; operation remains paused");
}

static size_t optionalCommandFields(JsonObjectConst j) {
  return !j["cmd_id"].isUnbound() + !j["expires_at_s"].isUnbound();
}

static bool maintenanceBlocked(bool operationChanged) {
  return operationChanged || !pausedForMaintenance() || founderOutputTest::running();
}

// Validate and budget the whole restore before changing either Pause gate.
static bool restoreRegistryCommand(JsonObjectConst j, String& response, bool equipment) {
  String message;
  founderStorage::RestoreSize estimate;
  const bool valid = equipment ? founderEquipment::restoreBackup(j, message, true, &estimate)
                               : founderVirtualSensors::restoreBackup(j, message, true, &estimate.recordBytes);
  if (!valid) return result(response, false, message.c_str());
  if (!estimate.fits())
    return result(response, false, "Insufficient or unknown NVS space for restore", "RESTORE_SPACE");
  if (!setRest(true))
    return result(response, false, equipment ? "Could not persist Pause; configuration unchanged"
                                            : "Could not persist Pause; virtual sensors unchanged",
                  "SETTINGS_STORAGE");
  const bool restored = equipment ? founderEquipment::restoreBackup(j, message, false)
                                  : founderVirtualSensors::restoreBackup(j, message, false);
  if (!restored) return result(response, false, message.c_str());
  return result(response, true, equipment ? "Backup restored; operation remains paused"
                                          : "Virtual sensors restored; operation remains paused");
}

static bool setClimateInputsCommand(JsonObjectConst j, String& response) {
  ClimateInputs next;
  if (j["mode"] == "fixed") {
    const auto temperature = j["temperature_source"].as<JsonString>();
    const auto humidity = j["humidity_source"].as<JsonString>();
    if (!temperature || !humidity || !founderDevices::validSourceId(temperature.c_str(), temperature.size()) ||
        !founderDevices::validSourceId(humidity.c_str(), humidity.size())) {
      return result(response, false, "Select a temperature and a humidity source", "COMMAND_VALIDATION");
    }
    if ((strcmp(climateInputs.temperature, temperature.c_str()) &&
         !founderDevices::knowsInstance({temperature.c_str(), SIGNAL_CLIMATE_TEMPERATURE_C})) ||
        (strcmp(climateInputs.humidity, humidity.c_str()) &&
         !founderDevices::knowsInstance({humidity.c_str(), SIGNAL_CLIMATE_HUMIDITY_PCT}))) {
      return result(response, false, "Unknown climate source or incompatible measurement", "SIGNAL_UNAVAILABLE");
    }
    strcpy(next.temperature, temperature.c_str());
    strcpy(next.humidity, humidity.c_str());
  } else if (!(j["mode"] == "auto")) {
    return result(response, false, "Invalid climate input mode", "COMMAND_VALIDATION");
  }
  if (climateInputsOk && !strcmp(next.temperature, climateInputs.temperature) &&
      !strcmp(next.humidity, climateInputs.humidity)) {
    return result(response, true, "Climate inputs unchanged");
  }
  if (!storeClimateSetting("climate-inputs", next, climateInputs, climateInputsOk))
    return result(response, false, "Could not save climate inputs", "SETTINGS_STORAGE");
  return result(response, true, "Climate inputs saved");
}

static bool setScheduleTimezoneCommand(JsonObjectConst j, String& response) {
  const auto name = j["timezone"].as<JsonString>();
  unsigned index = 0;
  while (index < founderClock::TimezoneCount) {
    const char* option = founderClock::Timezones[index].name;
    if (name && name.size() == strlen(option) && !memcmp(name.c_str(), option, name.size())) break;
    ++index;
  }
  if (index == founderClock::TimezoneCount)
    return result(response, false, "Unsupported schedule timezone", "TIMEZONE_INVALID");
  if (!restMode_isEnabled())
    return result(response, false, "Pause before changing the schedule timezone", "PAUSE_REQUIRED");
  if (!setRest(true) || !founderClock::setTimezone(index))
    return result(response, false, "Could not persist Pause or timezone", "TIMEZONE_STORAGE");
  return result(response, true, "Schedule timezone saved; review schedules before release");
}

static bool restoreMqttInputsCommand(JsonObjectConst j, String& response) {
  const auto backup = j["backup"].as<JsonObjectConst>();
  const auto cube = backup["cube_id"].as<JsonString>();
  if (!pausedForMaintenance() || j["boot_session_id"].isUnbound() || !j["expected_inputs"].is<JsonArrayConst>() ||
      backup.size() != 4 || backup["format"].as<JsonString>() != "grova-mqtt-inputs" ||
      !backup["version"].is<unsigned>() || backup["version"].as<unsigned>() != 1 ||
      !cube || cube.size() != strlen(deviceId()) || memcmp(cube.c_str(), deviceId(), cube.size()) ||
      !backup["inputs"].is<JsonArrayConst>())
    return result(response, false, "Check Pause, backup identity and current input bindings", "MQTT_INPUT_RESTORE");
  if (!founderNetwork::configureInputs(backup["inputs"], j["expected_inputs"]))
    return result(response, false, "Bindings changed, invalid input or storage unavailable", "MQTT_INPUT_RESTORE");
  return result(response, true, "Restored MQTT input bindings");
}

static bool confirmSensorCommand(JsonObjectConst j, String& response, bool operationChanged) {
  if (maintenanceBlocked(operationChanged) ||
      founderOutputs::inhibited() || bootAcceptanceBlocksOperation())
    return result(response, false, "Confirm Pause before replacing a sensor", "PAUSE_REQUIRED");
  const auto source = j["source"].as<JsonString>();
  const auto previous = j["previous_serial_hex"].as<JsonString>();
  const auto current = j["serial_hex"].as<JsonString>();
  const JsonVariantConst count = j["replacements_since_boot"];
  if (j["boot_session_id"].isUnbound() || j.size() != 7U + optionalCommandFields(j) ||
      !j["confirm"].is<bool>() || !j["confirm"].as<bool>() || !count.is<uint32_t>() ||
      !source || strlen(source.c_str()) != source.size() || !previous || strlen(previous.c_str()) != previous.size() ||
      !current || strlen(current.c_str()) != current.size() ||
      !founderDevices::confirmReplacement(source.c_str(), previous.c_str(), current.c_str(), count.as<uint32_t>()))
    return result(response, false, "Refresh sensor identity and check storage", "SENSOR_BINDING");
  return result(response, true, "Sensor replacement saved. Waiting for a new reading");
}

using founderAccess::Command;

static bool dispatchLocalCommand(JsonObjectConst j, Command kind, String& response, bool operationChanged) {
  const auto bootField = j["boot_session_id"];
  const auto expectedRevision = j["expected_revision"];
  bool ok = false;
  if (kind == Command::SetDashboardLayout) {
    if (const auto* error = founderDashboard::save(prefs, settingsReady, j["layout"], j["expected_layout_revision"])) {
      return result(response, false, error->message, error->code);
    }
    return result(response, true, "Dashboard layout saved");
  } else if (kind == Command::ConfirmSensorReplacement) {
    return confirmSensorCommand(j, response, operationChanged);
  } else if (kind == Command::SensorProfile) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Confirm Pause before sensor setup", "PAUSE_REQUIRED");
    if (bootField.isUnbound()) return result(response, false, "Refresh the sensor list", "BOOT_SESSION_REQUIRED");
    if (j["action"] == "remove") {
      const auto* source = j["source"].as<const char*>();
      uint32_t fingerprint;
      if (!source || !*source || !founderEquipment::settingsReady() || !climateInputsOk ||
          !founderVirtualSensors::releaseFingerprint(fingerprint) ||
          !strcmp(source, climateInputs.temperature) || !strcmp(source, climateInputs.humidity) ||
          founderEquipment::usesSensor(source) || founderVirtualSensors::usesSensor(source))
        return result(response, false, "Check climate, rules and virtual sensor bindings", "SENSOR_IN_USE");
    }
    const auto change = founderProfiles::change(prefs, j);
    if (change == founderProfiles::Result::Storage)
      return result(response, false, "Sensor storage unconfirmed. Review settings", "SETTINGS_STORAGE");
    if (change == founderProfiles::Result::Conflict)
      return result(response, false, "Refresh the port and profile list", "SENSOR_CONFLICT");
    const bool accepted = change == founderProfiles::Result::Accepted;
    return result(response, accepted, accepted ? "Accepted" : "Check profile and repeat the test");
  } else if (kind == Command::SetSensorOffset || kind == Command::ResetSensorOffsets) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Confirm Pause before changing sensor display offsets", "PAUSE_REQUIRED");
    const auto change = founderOffsets::change(prefs, j, kind == Command::ResetSensorOffsets);
    if (change == founderOffsets::Result::Storage)
      return result(response, false, "Sensor display offsets unconfirmed. Check status", "SETTINGS_STORAGE");
    if (change != founderOffsets::Result::Saved)
      return result(response, false, "Review sensor identity, reading, offset and revision", "SENSOR_OFFSET");
    return result(response, true, "Sensor display offsets saved");
  } else if (kind == Command::UsageMeter) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Use saved Pause for usage meters", "PAUSE_REQUIRED");
    if (bootField.isUnbound()) return result(response, false, "Refresh usage meters", "BOOT_SESSION_REQUIRED");
    const auto changed = founderUsage::change(prefs, j);
    if (changed == founderUsage::Result::Storage)
      return result(response, false, "Usage meter write unconfirmed. Check status", "SETTINGS_STORAGE");
    if (changed != founderUsage::Result::Saved)
      return result(response, false, "Check port, fixed load, rates and revisions", "USAGE_METER");
    return result(response, true, "Usage meter updated");
  } else if (kind == Command::ProfilePhase) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Confirm Pause before changing the phase cursor", "PAUSE_REQUIRED");
    if (bootField.isUnbound()) return result(response, false, "Refresh the phase cursor", "BOOT_SESSION_REQUIRED");
    const auto changed = founderPhases::change(prefs, j);
    if (changed == founderPhases::Result::Storage)
      return result(response, false, "Phase checkpoint unconfirmed. Check status", "SETTINGS_STORAGE");
    if (changed != founderPhases::Result::Saved)
      return result(response, false, "Check the phase, minimum time and revision", "PROFILE_PHASE");
    return result(response, true, "Phase cursor updated");
  } else if (kind == Command::SetHistoryRetention) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Confirm Pause before changing history retention", "PAUSE_REQUIRED");
    const size_t fields = 5 + optionalCommandFields(j);
    if (j.size() != fields || bootField.isUnbound() || !j["confirm"].is<bool>() || !j["confirm"].as<bool>() ||
        !founderHistory::validRetention(j["limit"]) || !founderHistory::retentionMatches(j["expected_limit"]))
      return result(response, false, "Review the current history setting on this boot", "HISTORY_RETENTION");
    if (!founderHistory::saveRetention(prefs, j["limit"]))
      return result(response, false, "History setting unconfirmed. Check status", "SETTINGS_STORAGE");
    return result(response, true, "History limit saved. Check available tiers in status");
  } else if (kind == Command::ResetDashboardLayout) {
    if (const auto* error = founderDashboard::reset(prefs, settingsReady, j["expected_layout_revision"])) {
      return result(response, false, error->message, error->code);
    }
    return result(response, true, "Shared dashboard layout reset");
  } else if (kind == Command::RepairPumpBudget) {
    if (!pausedForMaintenance()) {
      return result(response, false, "Pause operation before repairing pump reservations", "PAUSE_REQUIRED");
    }
    String message;
    const bool repaired = founderEquipment::repairPumpBudget(j["expected_revision"], founderClock::epoch(), message);
    return result(response, repaired, message.c_str());
  } else if (kind == Command::ResetEquipment) {
    if (maintenanceBlocked(operationChanged))
      return result(response, false, "Confirm Pause before clearing assignments", "PAUSE_REQUIRED");
    const size_t fields = 4 + optionalCommandFields(j);
    if (bootField.isUnbound() || !j["confirm"].is<bool>() || !j["confirm"].as<bool>() || j.size() != fields)
      return result(response, false, "Confirm only the equipment reset on this boot", "EQUIPMENT_RESET");
    if (!expectedRevision.is<uint32_t>() || expectedRevision.as<uint32_t>() != founderEquipment::localRevision())
      return result(response, false, "Review the current assignments before clearing", "EQUIPMENT_REVISION");
    if (!founderEquipment::settingsReady())
      return result(response, false, "Check equipment storage before clearing", "SETTINGS_STORAGE");
    String message;
    if (!founderEquipment::resetAssignments(expectedRevision.as<uint32_t>(), message))
      return result(response, false, message.c_str(), "EQUIPMENT_RESET");
    return result(response, true, "Assignments cleared in Pause");
  } else if (kind == Command::ResetVirtualSensors) {
    if (!pausedForMaintenance()) {
      return result(response, false, "Pause operation before resetting virtual sensors", "PAUSE_REQUIRED");
    }
    String message;
    const bool cleared = founderVirtualSensors::reset(j["expected_revision"], message);
    return result(response, cleared, message.c_str());
  } else if (kind == Command::RestoreVirtualSensors || kind == Command::RestoreEquipment) {
    return restoreRegistryCommand(j, response, kind == Command::RestoreEquipment);
  } else if (kind == Command::ConfigureEquipment) {
    return configureEquipmentCommand(j, response);
  } else if (kind == Command::TestOutput && j["output"].is<const char*>()) {
    founderOutputs::interlock(restMode_isEnabled(), wifiOTA_requiresSetup());
    if (j["state"].is<bool>()) {
      ok = founderOutputs::set(j["output"], j["state"].as<bool>() ? 100 : 0);
    } else if (j["percent"].is<float>()) {
      ok = founderOutputs::set(j["output"], j["percent"].as<float>());
    }
  } else if (kind == Command::SaveVirtualSensor || kind == Command::DeleteVirtualSensor) {
    String message;
    // Recreating a missing sensor can restore the exact fingerprint of a hidden Run.
    if (!applicationSettingsReady() || !restMode_settingsReady() || pauseWriteFailure)
      return result(response, false, "Persist Pause before repairing virtual sensors", "PAUSE_REQUIRED");
    const bool saved = founderVirtualSensors::change(j, kind == Command::DeleteVirtualSensor, message);
    return result(response, saved, message.c_str());
  } else if (kind == Command::SetClimateInputs) {
    return setClimateInputsCommand(j, response);
  } else if (kind == Command::RepairFanPolicy) {
    const unsigned fan = j["fan"].as<unsigned>();
    if (!j["fan"].is<unsigned>() || fan < 1 || fan > FAN_CHANNEL_COUNT || bootField.isUnbound() ||
        !restMode_isEnabled() || founderOutputTest::running() || fanPolicy_channelReady(fan))
      return result(response, false, "Check Pause, boot and affected fan", "FAN_POLICY_REPAIR");
    // Revoke the release without trying to save the damaged fan policy.
    pauseWriteFailure = pauseAndSave();
    if (pauseWriteFailure || !fanPolicy_reset(fan))
      return result(response, false, "Could not save Pause or default fan policy", "SETTINGS_STORAGE");
    fan_applyPolicyConfig(fan);
    return result(response, true, "Fan policy reset in Pause");
  } else if (kind == Command::ResetClimateTargets) {
    const auto expected = j["expected_targets"].as<JsonObjectConst>();
    if (!pausedForMaintenance() || bootField.isUnbound() || !expected["temperature_c"].is<float>() ||
        !expected["humidity_pct"].is<float>() || expected["temperature_c"].as<float>() != targets.temperature ||
        expected["humidity_pct"].as<float>() != targets.humidity)
      return result(response, false, "Check Pause and refresh the current climate targets", "TARGET_RESET");
    if (!storeTargets(Targets{})) return result(response, false, "Could not save default targets", "SETTINGS_STORAGE");
    return result(response, true, "Climate targets reset");
  } else if (kind == Command::SetOtaHostname) {
    const auto prefix = j["prefix"].as<JsonString>();
    if (!pausedForMaintenance() || !prefix || strlen(prefix.c_str()) != prefix.size() ||
        !wifiOTA_saveHostnamePrefix(prefix.c_str()))
      return result(response, false, "Check Pause, hostname prefix and storage", "OTA_HOSTNAME");
    return result(response, true, "Hostname saved for next boot");
  } else if (kind == Command::SetScheduleTimezone) {
    return setScheduleTimezoneCommand(j, response);
  } else if (kind == Command::SetManualTime) {
    return setManualTimeCommand(j, response);
  } else if (kind == Command::RestoreMqttInputs) {
    return restoreMqttInputsCommand(j, response);
  } else if (kind == Command::SetMqttInputs) {
    ok = founderNetwork::configureInputs(j["inputs"], j["expected_inputs"]);
    if (!ok) return result(response, false, "Invalid MQTT inputs or storage unavailable", "MQTT_INPUTS");
  } else if (kind == Command::SetMqttConfig) {
    ok = founderNetwork::configure(j);
    if (!ok) return result(response, false, "Rejected: check Rest, range or storage", "MQTT_CONFIGURATION");
  } else {
    return result(response, false, "Unsupported command or invalid parameters", "COMMAND_VALIDATION");
  }
  return result(response, ok, ok ? "Applied" : "Rejected: check Rest, range or storage");
}

static bool dispatchCommand(JsonObjectConst j, Command kind, String& response, bool remote,
                            bool operationChanged, uint32_t commandEpoch) {
  bool ok = false;
  if (kind == Command::SetDevice || kind == Command::RunDevice || kind == Command::StopDevice) {
    return operateDeviceCommand(j, response, kind == Command::StopDevice, commandEpoch, remote);
  } else if (kind == Command::SetFanManual && j["fan"].is<int>() && j["percent"].is<int>()) {
    int fan = j["fan"], percent = j["percent"];
    if (fan >= 1 && fan <= 2 && percent >= 0 && percent <= 100 &&
        (percent == 0 || (allSettingsReady() && founderEquipment::fanEnabled(fan)))) {
      if (founderEquipment::fanControlled(fan)) {
        if (!percent) return pauseCommand(response);
        return result(response, false, "Fan is scheduled or automatic; pause or edit configuration");
      }
      ok = founderEquipment::setFanManual(fan, percent);
      if (!ok) {
        setRest(true);
      }
    }
  } else if (kind == Command::SetFanAuto || kind == Command::SetFanPolicy) {
    return result(
        response, false,
        "Use per-device automation in hardware settings; legacy fan policies are disabled");
  } else if (kind == Command::SetTargets && j["temperature_c"].is<float>() &&
             j["humidity_pct"].is<float>()) {
    Targets next;
    next.temperature = j["temperature_c"];
    next.humidity = j["humidity_pct"];
    if (!validTargets(next)) return result(response, false, "Rejected: check Rest, range or storage", "COMMAND_VALIDATION");
    ok = storeTargets(next);
    if (!ok) return result(response, false, "Rejected: check Rest, range or storage", "SETTINGS_STORAGE");
  } else if (kind == Command::SetDisplayConfig && j["rotation"].is<unsigned>() &&
             j["offset"].is<unsigned>()) {
    const JsonVariantConst profile = j["controller"];
    if (profile.isUnbound()) {
      ok = founderDisplay::configure(j["rotation"], j["offset"]);
    } else if (!remote && profile.is<const char*>()) {
      ok = founderDisplay::configure(j["rotation"], j["offset"], profile.as<const char*>());
    }
  } else if (kind == Command::SetRtcConfig && j["enabled"].is<bool>()) {
    // Restoring clock storage must not reactivate an earlier schedule release.
    if (!time_settingsReady() && !setRest(true))
      return result(response, false, "Could not persist Pause before RTC repair", "SETTINGS_STORAGE");
    ok = rtc_setEnabled(j["enabled"]);
  } else if (!remote) {
    return dispatchLocalCommand(j, kind, response, operationChanged);
  } else {
    return result(response, false, "Unsupported command or invalid parameters", "COMMAND_VALIDATION");
  }
  return result(response, ok, ok ? "Applied" : "Rejected: check Rest, range or storage");
}

static bool validResetScope(JsonObjectConst j, Command kind) {
  // Earlier local clients omit confirm. When supplied, confirmation
  // must be affirmative and refer to the current boot. Never interpret
  // a request that mixes reset scopes as a successful partial reset.
  const char* resetField = nullptr;
  if (kind == Command::ResetDashboardLayout) resetField = "expected_layout_revision";
  else if (kind == Command::ResetVirtualSensors || kind == Command::RepairPumpBudget)
    resetField = "expected_revision";
  else if (kind == Command::RepairFanPolicy) resetField = "fan";
  else if (kind == Command::ResetClimateTargets) resetField = "expected_targets";
  if (resetField) {
    const auto bootField = j["boot_session_id"];
    const JsonVariantConst confirm = j["confirm"];
    const size_t fields = 2 + !bootField.isUnbound() + !confirm.isUnbound() +
                         optionalCommandFields(j);
    if (j.size() != fields || j[resetField].isUnbound() ||
        (!confirm.isUnbound() && (bootField.isUnbound() || !confirm.is<bool>() || !confirm.as<bool>())) ||
        (kind == Command::ResetClimateTargets && j["expected_targets"].size() != 2))
      return false;
  }
  return true;
}

static bool admitCommand(JsonObjectConst j, String& response, bool remote,
                         CommandReceipt* receipt, bool operationChanged) {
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
    return result(response, false, "Invalid command JSON", "COMMAND_JSON");
  }
  const auto* spec = founderAccess::commandSpec(cmd);
  const Command kind = spec ? spec->kind : Command::Unknown;
  const bool restCommand = kind == Command::SetRestMode && j["enabled"].is<bool>();
  const bool releaseRequested = restCommand && !j["enabled"].as<bool>();
  const bool stopAllRequested = kind == Command::StopAll;
  const bool actionsRequested = kind == Command::ApplyActions;
  const bool rawOutput = kind == Command::TestOutput;
  const bool timedOutput = kind == Command::RunDevice;
  const bool assignedDemand = timedOutput || kind == Command::SetDevice;
  // A scheduled device stop pauses every output. Validate the complete
  // JSON value before matching a plan or consuming the command ID.
  if (kind == Command::StopDevice && !founderEquipment::validDeviceId(j["id"])) {
    return result(response, false, "Invalid stop target", "COMMAND_VALIDATION");
  }
  if ((rawOutput || assignedDemand) &&
      !singleDemand(j, rawOutput, timedOutput)) {
    return result(response, false, "Specify one output target and one demand", "COMMAND_VALIDATION");
  }
  if (actionsRequested && (remote || j.size() != 6 || !j["actions"].is<JsonArrayConst>() ||
      !j["expected_revision"].is<uint32_t>() ||
      j["expected_revision"].as<uint32_t>() != founderEquipment::localRevision())) {
    return result(response, false, "Use a local action list at the current equipment revision", "ACTION_SCOPE");
  }
  const bool pauseRequested = (restCommand && !releaseRequested) || stopAllRequested;
  // A Stop is still useful after a release. Reject earlier requests that
  // could energize an output, before reserving any ID or writing settings.
  if (operationChanged) {
    const bool positive = (j["state"].is<bool>() && j["state"].as<bool>()) ||
                          (j["percent"].is<float>() && j["percent"].as<float>() > 0);
    if (actionsRequested || releaseRequested || timedOutput ||
        (kind == Command::ConfigureEquipment && (j["start_plans"] | false)) ||
        (positive && (kind == Command::SetDevice || rawOutput || kind == Command::SetFanManual))) {
      return result(response, false, "Operation changed during request. Review status before retrying", "CONTROL_CHANGED");
    }
  }
  const JsonVariantConst bootField = j["boot_session_id"];
  // Device setpoints depend on the configured output type. For an unbound stop, use stop_device.
  // RTC configuration can change the clock available to automation.
  const bool positiveFan = kind == Command::SetFanManual && j["percent"].as<int>() > 0;
  const bool requiresBoot = actionsRequested ||
      (remote && (releaseRequested || assignedDemand || positiveFan || kind == Command::SetRtcConfig));
  if (bootField.isUnbound() && requiresBoot) {
    return result(response, false, "Command requires current boot_session_id; refresh status", "BOOT_SESSION_REQUIRED");
  }
  if (!bootField.isUnbound()) {
    const auto requestedBoot = bootField.as<JsonString>();
    if (requestedBoot.size() != sizeof(bootSessionId) - 1) {
      return result(response, false, "Invalid command boot session", "BOOT_SESSION_INVALID");
    }
    if (!*bootSessionId || memcmp(requestedBoot.c_str(), bootSessionId, requestedBoot.size()) != 0) {
      return result(response, false, "Controller boot session changed; refresh status", "BOOT_SESSION_CHANGED");
    }
  }
  if (!remote && !validResetScope(j, kind))
    return result(response, false, "Confirm only the selected reset on this boot", "RESET_SCOPE");
  const JsonVariantConst expectedRevision = j["expected_revision"];
  // Equipment rules and named inputs can depend on each other. Check the
  // other registry before even requesting Pause for a paired restore.
  const JsonVariantConst dependency = j["expected_dependency_revision"];
  if (!dependency.isUnbound() && (kind == Command::RestoreEquipment || kind == Command::RestoreVirtualSensors)) {
    const auto current = kind == Command::RestoreEquipment ? founderVirtualSensors::localRevision()
                                                          : founderEquipment::localRevision();
    if (bootField.isUnbound() || !dependency.is<uint32_t>() || dependency.as<uint32_t>() != current)
      return result(response, false, "Review both registries on this boot before restoring", "RESTORE_CONTEXT");
  }
  if ((releaseRequested || assignedDemand || positiveFan) && !expectedRevision.isUnbound() &&
      (!expectedRevision.is<uint32_t>() || expectedRevision.as<uint32_t>() != founderEquipment::localRevision())) {
    const char* reason = releaseRequested ? "Equipment configuration changed; review operation release again"
                                          : "Equipment configuration changed; review the assignment again";
    return result(response, false, reason, "EQUIPMENT_REVISION");
  }
  const JsonVariantConst deadline = j["expires_at_s"];
  const uint32_t expiry = deadline | 0UL;
  // Only omission opts a local command out of the deadline check.
  if (!deadline.isUnbound() && (!deadline.is<uint32_t>() || !expiry)) {
    return result(response, false, "Invalid deadline", "COMMAND_DEADLINE");
  }
  // An explicitly supplied output ID must participate in replay detection.
  // Keep the dedicated stop and Pause paths independent of this new check.
  const bool needsUsableId = assignedDemand || rawOutput || releaseRequested || actionsRequested;
  if (!validId || (needsUsableId && !idField.isUnbound() && !usableCommandId(request))) {
    return result(response, false, "Invalid command identity", "COMMAND_ID");
  }
  const uint32_t commandEpoch = expiry ? founderClock::epoch() : 0;
  if (((remote || actionsRequested) && (!*request || !expiry)) ||
      !commandDeadlineAllows(expiry, commandEpoch != 0, commandEpoch)) {
    return result(response, false, "Missing or expired command deadline / identity", "COMMAND_EXPIRED");
  }
  if (recent.contains(request)) {
    return result(response, false, "Duplicate command", "COMMAND_DUPLICATE");
  }
  if (requiresBoot) {
    if (const char* error = reserveOutputCommand(request, expiry, commandEpoch)) {
      return result(response, false, error, "COMMAND_RESERVATION");
    }
  }
  recent.remember(request);
  // A global stop can revoke saved run intent while a temporary interlock parks the outputs.
  if (!pauseRequested &&
      (wifiOTA_requiresSetup() || wifiOTA_isTesting() || founderOutputs::inhibited())) {
    return result(response, false, "Setup or OTA interlock active", "CONTROL_INTERLOCK");
  }
  if (pauseRequested) return pauseCommand(response, stopAllRequested);
  if (releaseRequested) {
    const bool ok = setRest(false);
    return result(response, ok, ok ? "Applied" : "Rejected: check Rest, range or storage");
  }
  if (actionsRequested) return applyActionsCommand(j, response, commandEpoch, expiry);
  return dispatchCommand(j, kind, response, remote, operationChanged, commandEpoch);
}

static bool executeCommand(const String& body, String& response, bool remote, CommandReceipt* receipt,
                           bool operationChanged
#ifdef GROVA_PAIRED_ACCESS
                           , founderAccess::Role role = founderAccess::Role::None, bool* forbidden = nullptr
#endif
                           ) {
  response = "";
  if (receipt) *receipt = {};
  JsonDocument j;
  if (body.length() > founderEquipment::BackupMaxBytes || !founderJson::readStrictObject(body, j)) {
    return result(response, false, "Invalid command JSON", "COMMAND_JSON");
  }
#ifdef GROVA_PAIRED_ACCESS
  // Check before translating a restore and before any command ID,
  // counter, settings or actuation state can change.
  const auto permitted = [&]() {
    const auto name = j["cmd"].as<JsonString>();
    return name && strlen(name.c_str()) == name.size() &&
           founderAccess::mayCommand(role, name.c_str(), remote);
  };
  const auto rejectRole = [&]() {
    if (forbidden) *forbidden = true;
    return result(response, false, "Command not permitted", "ACCESS_ROLE");
  };
  if (!permitted()) return rejectRole();
#endif
  if (exactString(j["cmd"], "restore_setting")) {
    if (remote || maintenanceBlocked(operationChanged))
      return result(response, false, "Use local saved Pause for a setting restore", "PAUSE_REQUIRED");
    JsonDocument command;
    if (!settingCommand(j.as<JsonObjectConst>(), command))
      return result(response, false, "Refresh the restore plan for this setting", "RESTORE_SETTING");
    j = std::move(command);
#ifdef GROVA_PAIRED_ACCESS
    if (!permitted()) return rejectRole();
#endif
  }
  return admitCommand(j.as<JsonObjectConst>(), response, remote, receipt, operationChanged);
}

#ifdef GROVA_PAIRED_ACCESS
bool authorizedCommand(const String& body, String& response, bool remote, CommandReceipt* receipt,
                       uint32_t startedGeneration, founderAccess::Role role, bool& forbidden) {
  forbidden = false;
  return executeCommand(body, response, remote, receipt, !remote && startedGeneration != operationChanges,
                        role, &forbidden);
}
#endif
bool command(const String& body, String& response, bool remote, CommandReceipt* receipt) {
  return executeCommand(body, response, remote, receipt, false);
}
bool httpCommand(const String& body, String& response, uint32_t startedGeneration) {
  return executeCommand(body, response, false, nullptr, startedGeneration != operationChanges);
}
}  // namespace founderApp
