#include "controller/app.h"
#include "controller/dashboard_layout.h"
#include "controller/output_test.h"
#include "controller/ota_recovery.h"

#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/timer.h>
#include <driver/ledc.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <nvs.h>
#include <esp_heap_caps.h>
#include <esp32s3/rom/miniz.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include <cassert>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <limits>

#include "boards/grova_core_s3.h"
#include "controller/automation.h"
#include "controller/clock.h"
#include "controller/device_profiles.h"
#include "controller/devices.h"
#include "controller/equipment.h"
#include "controller/event_log.h"
#include "controller/event_log_policy.h"
#include "controller/history.h"
#include "controller/history_checkpoint.h"
#include "controller/phase_cursor.h"
#include "controller/usage_meter.h"
#include "controller/timed_digital.h"
#include "controller/sensor_offsets.h"
#include "controller/history_policy.h"
#include "controller/http_request.h"
#include "controller/mqtt_inputs.h"
#include "controller/storage_checksum.h"
#include "controller/json_response.h"
#include "controller/profile_bindings.h"
#include "controller/network.h"
#include "controller/outputs.h"
#include "controller/schedule_policy.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "controller/web.h"
#include "firmware_info.h"
#include "modules/fan.h"
#include "modules/fan_hw_driver.h"
#include "modules/fan_policy.h"
#include "modules/rest_mode.h"
#include "modules/signal_registry.h"
#include "modules/time_sync.h"
#include "modules/wifi_web.h"
#include "modules/wifi_ota.h"
// Size the fault from the host library's actual make_shared allocation.
static size_t lastAllocationSize = 0, failAllocationSize = 0;
static size_t rejectAllocationSize = 0;
void* operator new(size_t bytes) {
  lastAllocationSize = bytes;
  if (bytes && bytes == rejectAllocationSize) throw std::bad_alloc();
  if (bytes && bytes == failAllocationSize) {
    failAllocationSize = 0;
    throw std::bad_alloc();
  }
  if (auto* value = std::malloc(bytes ? bytes : 1)) return value;
  throw std::bad_alloc();
}
void operator delete(void* value) noexcept { std::free(value); }
void operator delete(void* value, size_t) noexcept { std::free(value); }
static bool setup = false, testing = false, clockReady = true;
static bool oledPresent = true;
static unsigned long nowMs = 1000;
static unsigned minuteOfDay = 8 * 60;
static int simulatedDateKey = 2026001;
int getHour() {
  return minuteOfDay / 60;
}
int getMinute() {
  return minuteOfDay % 60;
}
int getDateKey() {
  return simulatedDateKey;
}
static unsigned millisStep = 0;
unsigned long millis() {
  const auto now = nowMs;
  nowMs += millisStep;
  return now;
}
static bool tickDuringDelay = false;
void delay(unsigned long ms) {
  if (!tickDuringDelay) {
    nowMs += ms;
    return;
  }
  while (ms--) {
    ++nowMs;
    testTimer::fire();
  }
}
static int gpio[49] = {};
static unsigned highWrites[49] = {};
static void (*afterHigh)(int) = nullptr;
static unsigned outputDriverWrites = 0;
void digitalWrite(int pin, int value) {
  ++outputDriverWrites;
  gpio[pin] = value;
  if (value == HIGH) ++highWrites[pin];
  if (value == HIGH && afterHigh) afterHigh(pin);
}
void pinMode(int, int) {}
static bool failOutputInit = false;
double ledcSetup(int, double f, int) {
  return failOutputInit ? 0 : f;
}
void ledcAttachPin(int, int) {}
void ledcWrite(int, int) { ++outputDriverWrites; }
void neopixelWrite(int, int, int, int) {}
extern const char GROVA_BUILD_DATE[] = "test", GROVA_BUILD_TIME[] = "test";
bool wifiOTA_requiresSetup() {
  return setup;
}
bool wifiOTA_isTesting() {
  return testing;
}
static bool setupPortalActive = false;
bool wifiOTA_setupActive() {
  return setup || setupPortalActive;
}
static bool otaAvailable = true;
static OtaObserver otaObserver = nullptr;
void wifiOTA_setObserver(OtaObserver value) { otaObserver = value; }
bool wifiOTA_otaReady() { return otaAvailable; }
static const char* otaLastError = nullptr;
static uint32_t otaFailures = 0;
static OtaTransferProgress failedTransfer;
OtaTransferProgress wifiOTA_lastFailedTransfer() { return failedTransfer; }
const char* wifiOTA_lastError() {
  return otaLastError;
}
uint32_t wifiOTA_otaFailureCount() { return otaFailures; }
static bool stationConnected = true;
static bool directWifi = false;
bool wifiOTA_isConnected() {
  return stationConnected;
}
bool wifiOTA_directMode() { return directWifi; }
const char* wifiOTA_setupIP() { return "192.168.4.1"; }
const char* wifiOTA_setupSSID() { return "GROVA-CCDDEEFF1234"; }
const char* wifiOTA_hostname() { return wifiOTA_setupSSID(); }
static std::string hostnamePrefix;
bool wifiOTA_hostnameSettingsOk() { return true; }
const char* wifiOTA_savedHostnamePrefix() { return hostnamePrefix.c_str(); }
bool wifiOTA_saveHostnamePrefix(const char* prefix) {
  if (!restMode_isEnabled()) return false;
  hostnamePrefix = prefix;
  return true;
}
static int stationRssi = 0;
int wifiOTA_signalStrengthDbm() {
  return stationRssi;
}
const char* wifiOTA_getIP() {
  return "127.0.0.1";
}
static bool wifiStorageOk = true;
bool wifiOTA_storageReady() {
  return wifiStorageOk;
}
// Use the production Wi-Fi routes and capture their calls at the radio boundary.
static std::string trialSsid, trialPassword;
static unsigned trials = 0, scans = 0, directRequests = 0;
const char* wifiOTA_setupPassword() { return "fixture-setup-key"; }
const char* wifiOTA_setupState() { return "ready"; }
const char* wifiOTA_setupError() { return ""; }
unsigned wifiOTA_disconnectReason() { return 0; }
unsigned wifiOTA_setupCloseDelayMs() { return 5000; }
const char* wifiOTA_savedSSID() { return "saved"; }
static unsigned stationAddressAttempts = 0;
bool wifiOTA_startAddress(const stationIpv4::Settings&) { ++stationAddressAttempts; return true; }
bool wifiOTA_confirmAddress(const char*) { return false; }
bool wifiOTA_useDhcp() { return false; }
bool wifiOTA_savedStatic() { return false; }
bool wifiOTA_addressSettingsOk() { return true; }
bool wifiOTA_canStartAddress() { return false; }
unsigned wifiOTA_addressSeconds() { return 0; }
bool wifiOTA_canConfirmAddress() { return false; }
const char* wifiOTA_addressTrial() { return ""; }
const char* wifiOTA_credentialAttempt() { return trials ? "0123456789abcdef" : ""; }
bool wifiOTA_submit(const char* ssid, const char* password) {
  ++trials;
  trialSsid = ssid;
  trialPassword = password;
  return !trialSsid.empty();
}
bool wifiOTA_startScan() { ++scans; return true; }
bool wifiOTA_useDirect() { ++directRequests; return true; }

static bool timeStorageOk = true;
bool time_settingsReady() {
  return timeStorageOk;
}
bool isTimeSynced() {
  return clockReady;
}
static unsigned long testEpoch = 1800000000;
static bool manualClockAllowed = false, manualClockSet = false;
static bool manualRtcPresent = false, manualRtcWorks = true;
static unsigned manualRtcWrites = 0;
static unsigned calendarReads = 0;
static unsigned commandEpochReads = 0;
unsigned long getEpochSeconds() {
  return testEpoch;
}
uint32_t founderClock::epoch() {
  ++commandEpochReads;
  return clockReady ? testEpoch : 0;
}
static unsigned testTimezoneIndex = 0;
unsigned founderClock::timezoneIndex() { return testTimezoneIndex; }
const char* founderClock::timezoneName() { return Timezones[testTimezoneIndex].name; }
bool founderClock::setTimezone(unsigned index) {
  if (index >= TimezoneCount) return false;
  testTimezoneIndex = index;
  return true;
}
bool founderClock::manualTimeAvailable() {
  return manualClockAllowed;
}
bool founderClock::manualRtcWriteAvailable() {
  return manualClockAllowed && manualRtcPresent;
}
bool founderClock::setManualEpoch(uint32_t stamp, bool writeRtc) {
  if (!manualClockAllowed || stamp < 1704067200 || stamp > 4102444799) return false;
  if (writeRtc) {
    if (!manualRtcWriteAvailable()) return false;
    ++manualRtcWrites;
    if (!manualRtcWorks) return false;
  }
  testEpoch = stamp;
  clockReady = manualClockSet = true;
  return true;
}
founderClock::CalendarTime founderClock::calendar() {
  ++calendarReads;
  if (!clockReady) return {};
  auto value = calendarAt(testEpoch);
  value.minute = minuteOfDay;
  value.dayKey = getDateKey();
  return value;
}
bool rtc_isEnabled() {
  return true;
}
bool rtc_isPresent() {
  return true;
}
bool rtc_hasValidTime() {
  return true;
}
static founderClock::RtcBootSample initialRtc = {};
founderClock::RtcBootSample founderClock::rtcBootSample() {
  return initialRtc;
}
bool rtc_wasUsedForBoot() {
  return initialRtc.epoch != 0;
}
bool rtc_lastReadOk() {
  return true;
}
bool rtc_lastWriteOk() {
  return true;
}
bool rtc_setEnabled(bool) {
  timeStorageOk = true;
  return true;
}
const char* time_getSourceName() {
  return manualClockSet ? "manual" : "ntp";
}
namespace founderRtc {
bool backupConfigured() {
  return true;
}
}  // namespace founderRtc
namespace founderBus {
static const char* muxState = "available";
bool hasMux() {
  return strcmp(muxState, "available") == 0;
}
const char* muxStateName() { return muxState; }
}  // namespace founderBus
namespace founderDevices {
bool descriptorJson(String& output, const char*, const char*) { output = R"({"version":1,"items":[]})"; return true; }
static bool historyCapacityFixture = false;
static uint32_t secondClimateSample = UINT32_MAX;
static const char* currentSerial = "ABCD0123";
static unsigned replacementCalls = 0;
bool confirmReplacement(const char* source, const char* previous, const char* serial, uint32_t count) {
  ++replacementCalls;
  return !strcmp(source, "SHT4x@ch1/0x44") && !strcmp(previous, "01234567") &&
         !strcmp(serial, currentSerial) && count == 1;
}
bool matchesSerial(const char* source, const char* serial) {
  return !strcmp(source, "SHT4x@ch1/0x44") && !strcmp(serial, currentSerial);
}
static int replaySensorSkew = -1;
static float replayTemperature = 24;
static unsigned historyCaptureCostUs = 0;
static RootScanStatus scanStatus;
RootScanStatus rootScanStatus() {
  return scanStatus;
}
void forEachSignal(uint32_t now, MeasurementVisitor visitor) {
  simulatedTimerOffsetUs += historyCaptureCostUs;
  const auto& inputs = founderMqttInputs::bank();
  for (unsigned i = 0; i < inputs.count; ++i) {
    const auto& entry = inputs.entries[i];
    visitor(entry.source, entry.signal, inputs.sample(entry, now));
  }
  if (replaySensorSkew >= 0) {
    const auto age = uint32_t(replaySensorSkew);
    visitor("SHT4x@ch0/0x44", SIGNAL_CLIMATE_TEMPERATURE_C, {replayTemperature, now, 0, grovaSignal::Quality::Valid});
    visitor("SHT4x@ch1/0x44", SIGNAL_CLIMATE_TEMPERATURE_C, {20, now - age, age, grovaSignal::Quality::Valid});
    return;
  }
  if (historyCapacityFixture) {
    for (unsigned n = 0; n < 58; ++n) {
      char source[40];
      snprintf(source, sizeof(source), "history-probe-%02u-%020u", n, 0U);
      visitor(source, SIGNAL_CLIMATE_TEMPERATURE_C, {-std::numeric_limits<float>::max(), now, 0, grovaSignal::Quality::Valid});
    }
    return;
  }
  if (secondClimateSample != UINT32_MAX) {
    for (auto id : {SIGNAL_CLIMATE_TEMPERATURE_C, SIGNAL_CLIMATE_HUMIDITY_PCT}) {
      constexpr char source[] = "SHT4x@ch1/0x44";
      visitor(source, id, readInstance({source, id}, now));
    }
  }
  for (int n = 0; n < SIGNAL_COUNT; ++n) {
    auto id = static_cast<SignalId>(n);
    auto v = signalRegistry_read(id);
    if (strcmp(v.source, "NONE")) {
      const uint32_t age = now - uint32_t(v.updatedAtMs);
      visitor(v.source, id, {v.value, uint32_t(v.updatedAtMs), age,
                             grovaSignal::classify(v.value, v.valid, age, founderAutomation::InputMaxAgeMs)});
    }
  }
}

static const char* signalCatalog = "\"devices\":[]";
bool appendJson(String& j, uint32_t) {
  return j.concat(signalCatalog);
}
bool visitSourceQuality(const char* quantity, uint32_t, SourceQualityVisitor visitor, void* context) {
  JsonDocument inventory;
  const std::string snapshot = std::string("{") + signalCatalog + "}";
  if (deserializeJson(inventory, snapshot)) return false;
  for (const auto device : inventory["devices"].as<JsonArrayConst>()) {
    const auto* source = device["source"].as<const char*>();
    if (!source) continue;
    const char* quality = nullptr;
    for (const auto signal : device["signals"].as<JsonArrayConst>()) {
      if (signal["id"] == quantity) quality = signal["quality"].as<const char*>();
    }
    if (!quality && !strcmp(quantity, "climate.air_vpd_kpa") && !device["air_vpd_kpa"].isUnbound()) {
      quality = device["air_vpd_kpa"].isNull() ? "UNAVAILABLE" : "OK";
    }
    if (quality && !visitor(context, source, quality)) return false;
  }
  return true;
}
}  // namespace founderDevices
namespace founderNetwork {
static unsigned inputChanges = 0;
bool configureInputs(JsonVariantConst list, JsonVariantConst expected) {
  founderMqttInputs::Bank next, previous;
  auto& current = founderMqttInputs::bank();
  if (!next.parse(list) || (!expected.isUnbound() && (!previous.parse(expected) || !current.sameBindings(previous))))
    return false;
  current = next;
  ++inputChanges;
  return true;
}
static bool brokerConnected = false;
bool connected() {
  return brokerConnected;
}
bool configure(JsonObjectConst) {
  return true;
}
void appendStatus(JsonObject j, bool includeBrokerDetails) {
  if (includeBrokerDetails) {
    j["host"] = "bench-broker.example";
    if (founderMqttInputs::bank().count) founderMqttInputs::appendReadings(j["inputs"].to<JsonArray>(), millis());
  }
  j["connected"] = connected();
}
}  // namespace founderNetwork
static FanCommandUsage testFanUsage[2]{};
FanCommandUsage fanHw_commandUsage(int fan) {
  return testFanUsage[fan - 1];
}
int getFanPercent() {
  return 0;
}
int getFan2Percent() {
  return 0;
}
int getFanTargetPercent() {
  return 0;
}
int getFan2TargetPercent() {
  return 0;
}
int getFanRPM() {
  return 0;
}
int getFan2RPM() {
  return 0;
}
bool fan_hasTachoFault() {
  return false;
}
static bool simulatedFanFault = false;
bool fan_getTachoFault(int fan) {
  return fan == 1 && simulatedFanFault;
}
const char* fan_getModeName(int) {
  return "REST";
}
const char* fan_getReasonName(int) {
  return "REST";
}
void fan_preinit() {}
static bool fanUnderTest = false;
bool fan_startTest(int, int) {
  fanUnderTest = true;
  return true;
}
bool fan_setTestLevel(int) { return fanUnderTest; }
bool fan_testing() { return fanUnderTest; }
void fan_stopTest() { fanUnderTest = false; }
void fan_forceOff() { fanUnderTest = false; ++outputDriverWrites; }
static bool policyHealthy[] = {true, true};
static bool failPolicyRepair = false;
bool fanPolicy_channelReady(int fan) {
  return (fan == 1 || fan == 2) && policyHealthy[fan - 1];
}
bool fanPolicy_settingsReady() { return policyHealthy[0] && policyHealthy[1]; }
bool fanPolicy_reset(int fan) {
  if (failPolicyRepair || (fan != 1 && fan != 2)) return false;
  return policyHealthy[fan - 1] = true;
}
static int manualFans[2] = {};
static unsigned positiveFanWrites = 0;
static bool failFanSave = false;
bool fan_setDemand(int fan, int percent) {
  ++outputDriverWrites;
  if (percent > 0) ++positiveFanWrites;
  manualFans[fan - 1] = percent;
  return true;
}
bool fan_setManual(int fan, int percent, bool) {
  ++outputDriverWrites;
  if (percent > 0) ++positiveFanWrites;
  manualFans[fan - 1] = percent;
  return !failFanSave;
}
bool fan_setAuto(int, bool) {
  ++outputDriverWrites;
  return true;
}
bool fanPolicy_applyJson(const String&, String&) {
  return false;
}
int fanPolicy_extractFan(const String&) {
  return 1;
}
bool fan_applyPolicyConfig(int) {
  return true;
}
bool fanControl_appendJson(String& j) {
  return j.concat("\"fan_control\":{}");
}
extern float getTargetTemp();
extern float getTargetHum();
static bool run(const char* body, bool remote = false) {
  String response;
  return founderApp::command(body, response, remote);
}

static JsonDocument statusJson() {
  JsonDocument j;
  assert(!deserializeJson(j, founderApp::status()));
  return j;
}

static void checkPumpRecord(const char* field, const char* key, unsigned schema) {
  const auto before = testNvs::data;
  const auto status = statusJson();
  const auto pair = status["pump_records"][field];
  assert(pair.size() == 2 && pair[0] == schema);
  const auto& bytes = before.at(std::string("founder-devices/") + key);
  assert(bytes.size() > sizeof(uint32_t));
  assert(pair[1] == founderStorage::bytesChecksum(bytes.data(), bytes.size() - sizeof(uint32_t)));
  assert(before == testNvs::data);
}

static void checkScheduledClockChange(unsigned index, bool limited, const std::string& change) {
  const auto before = highWrites[founder::OUTPUTS[1].pin];
  testEpoch += 15;  // A one-second correction stays in the same UTC minute.
  const auto stamp = testEpoch;
  const auto minute = minuteOfDay;
  bool changed = false;
  testNvs::afterWrite = [&](const std::string& key) {
    if (changed || key != (limited ? "founder-devices/pump-budget" : "founder-devices/plan-ledger")) return;
    changed = true;
    if (change == "--clock-reverse-free") testEpoch -= 30;
    else if (change == "--clock-reverse") --testEpoch;
    else if (change == "--clock-same-minute") ++testEpoch;
    else if (change == "--clock-window" || change == "--clock-replaced" || change == "--clock-catch-up") {
      testEpoch += 60;
      ++minuteOfDay;
    } else if (limited && index) testEpoch += 86400;
    else clockReady = false;
  };
  founderApp::loop();
  testNvs::afterWrite = {};
  clockReady = true;
  testEpoch = stamp;
  minuteOfDay = minute;
  if (change == "--clock-catch-up" || change == "--clock-same-minute") {
    assert(changed && founderOutputs::remainingMs(1) == 500 && highWrites[founder::OUTPUTS[1].pin] > before);
    return;
  }
  assert(changed && !founderOutputs::applied(1) && highWrites[founder::OUTPUTS[1].pin] == before);
  const auto status = statusJson();
  assert(status["equipment"][index]["last_run"]["state"] == "START_FAILED");
  if (change == "--clock-reverse-free") {
    assert(status["equipment"][index]["last_run"]["recorded_at_s"] == stamp);
    assert(!status["equipment"][index]["last_run"]["command_started_at_s"].as<uint32_t>());
  }
  if (limited) assert(status["equipment"][index]["runtime_budget_reserved_ms"] == 500);
  founderApp::loop();
  assert(!founderOutputs::applied(1) && highWrites[founder::OUTPUTS[1].pin] == before);
}
static void checkStatusBufferReservation() {
  const String first = founderApp::status();
  testString::largestReserve = 0;
  const String repeated = founderApp::status();
  assert(repeated == first.c_str());
  assert(testString::largestReserve >= repeated.length());
  assert(testString::largestReserve - repeated.length() < 1024);
  assert(repeated.capacityGrowths() == 1 && first.capacityGrowths() > repeated.capacityGrowths());
  JsonDocument report;
  assert(!deserializeJson(report, repeated));

  testString::reserveLimit = testString::largestReserve - 1;
  const String fallback = founderApp::status();
  testString::reserveLimit = testString::NoLimit;
  assert(fallback == first.c_str() && fallback.capacityGrowths() == first.capacityGrowths());

  const auto savedCatalog = founderDevices::signalCatalog;
  const std::string oversized = "\"devices\":[\"" + std::string(36 * 1024, 'x') + "\"]";
  founderDevices::signalCatalog = oversized.c_str();
  const String large = founderApp::status();
  testString::largestReserve = 0;
  const String largeRepeated = founderApp::status();
  assert(testString::largestReserve == 32 * 1024);
  assert(largeRepeated == large.c_str() && largeRepeated.length() > 32 * 1024);
  assert(!deserializeJson(report, largeRepeated));
  assert(strlen(report["devices"][0].as<const char*>()) == 36 * 1024);

  founderDevices::signalCatalog = savedCatalog;
  assert(founderApp::status() == first.c_str());
  testString::largestReserve = 0;
  assert(founderApp::status() == first.c_str());
  assert(testString::largestReserve >= first.length() && testString::largestReserve - first.length() < 1024);
  std::cout << "Status buffer: " << first.length() << " bytes, " << first.capacityGrowths()
            << " cold and " << repeated.capacityGrowths() << " repeated host capacity increases\n";
}

static void checkSharedLayoutCapacity() {
  constexpr size_t limit = founderDashboard::MaxLayoutBytes;
  Preferences storage;
  assert(storage.begin("founder-app"));
  JsonDocument record;
  assert(!deserializeJson(record, R"({"version":1,"revision":1,"layout":{"hidden":[],"order":[],"wide":[],"sources":[],"sourceCards":[]}})"));
  auto order = record["layout"]["order"].as<JsonArray>();
  for (unsigned i = 0; measureJson(record) < limit; ++i) {
    const size_t remaining = limit - measureJson(record);
    const size_t punctuation = i ? 3 : 2;
    assert(remaining > punctuation);
    std::string id = "card." + std::to_string(i);
    id.resize(std::min(size_t(100), remaining - punctuation), 'a');
    assert(order.add(id));
  }
  assert(measureJson(record) == limit);
  const auto writes = outputDriverWrites;
  JsonDocument revision;
  revision.set(0);
  auto save = [&] { return founderDashboard::save(storage, true, record["layout"], revision.as<JsonVariantConst>()); };
  size_t proposedBytes = 0;
  assert(!founderDashboard::save(storage, true, record["layout"], revision.as<JsonVariantConst>(), true, &proposedBytes));
  const auto prior = testNvs::data;
  const auto attempts = testNvs::writeAttempts;
  testBootStats = {372, 258, 630, 16};
  const auto* full = save();
  assert(full && !strcmp(full->code, "RESTORE_SPACE"));
  testBootStatsError = -1;
  full = save();
  assert(full && !strcmp(full->code, "RESTORE_SPACE"));
  assert(prior == testNvs::data && testNvs::writeAttempts == attempts);
  testBootStatsError = 0;
  testBootStats = {371, 259, 630, 16};
  assert(!save());
  testBootStats = {300, 330, 630, 12};
  const auto persisted = testNvs::data;
  const auto storedBytes = persisted.at("founder-app/dashboard").size();
  assert(storedBytes == limit + 14 && proposedBytes == storedBytes);
  revision.set(1);
  testString::reserveLimit = storedBytes - 1;
  const auto* failure = save();
  testString::reserveLimit = testString::NoLimit;
  assert(failure && !strcmp(failure->code, "DASHBOARD_LAYOUT_SERIALIZE"));
  const auto last = order.size() - 1;
  std::string wider = order[last].as<const char*>();
  wider += 'b';
  assert(wider.size() <= 100 && order[last].set(wider) && measureJson(record) == limit + 1);
  failure = save();
  assert(failure && !strcmp(failure->code, "DASHBOARD_LAYOUT_SERIALIZE"));
  wider.pop_back();
  assert(order[last].set(wider));
  auto& server = *testWeb::started;
  testString::appendLimit = limit - 1;
  server.request("/api/v1/dashboard/layout", HTTP_GET);
  testString::appendLimit = testString::NoLimit;
  assert(server.code == 503 && server.usedSendP);
  server.request("/api/v1/dashboard/layout", HTTP_GET);
  JsonDocument recovered;
  assert(server.code == 200 && server.body.length() == limit && !deserializeJson(recovered, server.body));
  assert(recovered.as<JsonObjectConst>() == record.as<JsonObjectConst>());
  assert(testNvs::data == persisted && outputDriverWrites == writes);
  std::cout << "Full dashboard layout: " << limit << " JSON bytes, " << storedBytes << " stored bytes, reserve and read failures recovered\n";
}

static void checkStatusCapacity(bool complex, const char* inventory = nullptr) {
  JsonDocument request;
  request["cmd"] = "configure_equipment";
  request["expected_revision"] = founderEquipment::localRevision();
  const auto addAutomation = [complex](JsonObject row) {
    if (complex) {
      auto group = row["automation"]["condition"].to<JsonObject>();
      group["op"] = "and";
      auto args = group["args"].to<JsonArray>();
      for (unsigned i = 1; i < founderAutomation::Condition::MaxNodes; ++i) {
        auto predicate = args.add<JsonObject>();
        predicate["op"] = "is_valid";
        predicate["rule"] = i % founderAutomation::MaxRules;
      }
    }
    row["mode"] = "automatic";
    row["name"] = std::string(39, 'x');
    auto rules = row["automation"]["rules"].to<JsonArray>();
    for (unsigned n = 0; n < founderAutomation::MaxRules; ++n) {
      auto rule = rules.add<JsonObject>();
      rule["source"] = "SHT4x@ch0/0x44";
      rule["signal"] = "climate.temperature_c";
      rule["direction"] = "lower";
      rule["target"] = 20 + n;
      rule["band"] = 5;
      rule["hysteresis"] = 0.5;
      rule["delay_s"] = 0;
    }
  };
  struct Assignment {
    const char* output;
    const char* profile;
    unsigned voltage;
  };
  const Assignment assignments[] = {
      {"OUT12_1", "light_switch", 12}, {"OUT5_1", "pump", 5},
      {"OUT12_2", "fan_switch", 12}, {"0_10V_OUT_1", "light_0_10v", 0},
      {"0_10V_OUT_2", "fan_0_10v", 0}
  };
  auto devices = request["equipment"].to<JsonArray>();
  for (const auto& assignment : assignments) {
    auto row = devices.add<JsonObject>();
    row["id"] = "dev" + std::to_string(devices.size());
    row["output"] = assignment.output;
    row["profile"] = assignment.profile;
    if (assignment.voltage) row["voltage"] = assignment.voltage;
    addAutomation(row);
  }
  auto fans = request["fan_ports"].to<JsonArray>();
  for (size_t n = devices.size(); n < founderEquipment::LocalDeviceCount; ++n) {
    auto row = fans.add<JsonObject>();
    row["enabled"] = true;
    addAutomation(row);
  }
  String configuration;
  serializeJson(request, configuration);
  assert(restMode_isEnabled() && run(configuration.c_str()));
  unsigned acceptedCurves = 0;
  if (complex) {
    bool rejected = false;
    for (unsigned n = 0; n < 4 * founderAutomation::MaxRules && !rejected; ++n) {
      const unsigned port = n / founderAutomation::MaxRules, rule = n % founderAutomation::MaxRules;
      JsonObject row = port < 2 ? devices[3 + port].as<JsonObject>() : fans[port - 2].as<JsonObject>();
      auto curve = row["automation"]["rules"][rule]["curve"].to<JsonArray>();
      for (unsigned knot = 0; knot < founderAutomation::MaxCurvePoints; ++knot) {
        auto point = curve.add<JsonObject>();
        point["input"] = 12 + knot * 2;
        point["percent"] = knot * 20;
      }
      const auto before = testNvs::data;
      const auto revision = founderEquipment::localRevision();
      request["expected_revision"] = revision;
      configuration = "";
      serializeJson(request, configuration);
      String response;
      if (founderApp::command(configuration.c_str(), response, false)) {
        ++acceptedCurves;
      } else {
        assert(strstr(response.c_str(), "Device configuration exceeds storage limit"));
        assert(founderEquipment::localRevision() == revision && testNvs::data == before);
        rejected = true;
      }
    }
    assert(rejected && acceptedCurves);
  }
  const auto configBytes = testNvs::data.at("founder-devices/configuration").size();
  if (complex) assert(configBytes > founderAutomation::ConfigMaxBytes - 256);
  assert(configBytes <= founderAutomation::ConfigMaxBytes);
  for (unsigned n = 0; n < founderEvents::Capacity; ++n) {
    founderEvents::configuration(n + 1);
  }

  founderWeb::begin();
  assert(testWeb::started);
  auto& server = *testWeb::started;
  server.request("/api/v1/status", HTTP_GET);
  const auto firstBytes = server.body.length();
  JsonDocument first, second;
  assert(server.code == 200 && !deserializeJson(first, server.body));
  server.request("/api/status", HTTP_GET);
  const auto secondBytes = server.body.length();
  assert(server.code == 200 && !deserializeJson(second, server.body));
  assert(second["status_http_timing"]["last_bytes"] == firstBytes);
  second.remove("status_http_timing");
  assert(first.as<JsonObjectConst>() == second.as<JsonObjectConst>());

  assert(first["equipment"].size() == devices.size() && first["fan_ports"].size() == fans.size());
  unsigned catalogCount;
  founderEquipment::profiles(catalogCount);
  assert(first["device_catalog"].size() == catalogCount && first["output_capabilities"].size() == devices.size());
  unsigned reportedCurves = 0;
  for (const auto* key : {"equipment", "fan_ports"}) {
    for (const auto row : first[key].as<JsonArrayConst>()) {
      if (complex) {
        assert(row["automation"]["condition"]["args"].size() == founderAutomation::Condition::MaxNodes - 1);
        for (const auto rule : row["automation"]["rules"].as<JsonArrayConst>()) {
          if (!rule["curve"].isNull()) {
            assert(rule["curve"].size() == founderAutomation::MaxCurvePoints);
            ++reportedCurves;
          }
        }
      }
      assert(row["automation"]["rules"].size() == founderAutomation::MaxRules);
      assert(row["automation_status"]["rules"].size() == founderAutomation::MaxRules);
    }
  }
  assert(reportedCurves == acceptedCurves);
  const auto events = first["event_log"]["events"];
  assert(events.size() == founderEvents::Capacity);
  assert(events[0]["revision"] == founderEvents::Capacity);
  assert(events[founderEvents::Capacity - 1]["revision"] == 1);
  assert(first["outputs"].size() == devices.size());
  assert(restMode_isEnabled());

  founderApp::StatusBudget mqttBudget{32 * 1024 - 64};
  const String compact = founderApp::status(founderApp::StatusView::Mqtt, &mqttBudget);
  JsonDocument summary;
  assert(mqttBudget.compact && compact.length() <= mqttBudget.maxBytes && !deserializeJson(summary, compact));
  assert(summary["mqtt_status_compact"] == true && summary["equipment"].isUnbound() &&
         summary["event_log"].isUnbound() && summary["ip"].isUnbound());
  assert(summary["cube_id"].as<std::string>() == first["cube_id"].as<std::string>());
  assert(summary["boot_session_id"].as<std::string>() == first["boot_session_id"].as<std::string>());
  assert(summary["equipment_revision"].as<unsigned>() == first["equipment_revision"].as<unsigned>());
  assert(summary["rest_mode"]["enabled"] == true && summary["signals"].size() == SIGNAL_COUNT);
  mqttBudget.maxBytes = 64 * 1024;
  const String full = founderApp::status(founderApp::StatusView::Mqtt, &mqttBudget);
  assert(!mqttBudget.compact && !deserializeJson(summary, full));
  assert(summary["event_log"]["events"].size() == founderEvents::Capacity &&
         summary["equipment"].size() == devices.size() && summary["mqtt_status_compact"].isUnbound());
  // Exercise the exact MQTT payload limit and the String append limit independently.
  // Even a late failure must discard every partial section before returning the root.
  const auto boundedStatus = [&](size_t packetBytes, size_t appendBytes, const String& expected) {
    mqttBudget.maxBytes = packetBytes;
    testString::appendLimit = appendBytes;
    const String actual = founderApp::status(founderApp::StatusView::Mqtt, &mqttBudget);
    testString::appendLimit = testString::NoLimit;
    assert(actual.length() <= packetBytes && actual == expected.c_str());
    assert(mqttBudget.compact == (expected.length() == compact.length()));
  };
  for (bool memory : {false, true}) {
    const auto check = [&](size_t limit, const String& expected) {
      boundedStatus(memory ? full.length() : limit, memory ? limit : testString::NoLimit, expected);
    };
    check(full.length() - 1, compact);
    check(compact.length() - 1, String{});
    check(compact.length(), compact);
    check(full.length(), full);
  }
  mqttBudget.maxBytes = 64;
  assert(!founderApp::status(founderApp::StatusView::Mqtt, &mqttBudget).length() && !mqttBudget.compact);
  std::cout << "Founder full equipment and event status (" << acceptedCurves << " curves): " << configBytes << " stored bytes, "
            << firstBytes << " and " << secondBytes << " HTTP body bytes\n";

  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char LastRow[] = "{\"id\":\"dev5\",";
      return size >= sizeof(LastRow) - 1 && !memcmp(data, LastRow, sizeof(LastRow) - 1);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["equipment"].as<JsonArrayConst>() == first["equipment"].as<JsonArrayConst>());
  }

  founderAutomation::Config missing{};
  missing.count = 1;
  missing.fallbackPercent = 10;
  missing.rules[0].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  strcpy(missing.rules[0].source, "SHT4x@ch0/0x44");
  constexpr char FanName[] = "Fan \"A\" \\";
  founderEvents::observe(5, FanName, missing, true, false);
  server.request("/api/v1/events", HTTP_GET);
  JsonDocument standalone;
  assert(server.code == 200 && !deserializeJson(standalone, server.body));
  const auto snapshot = statusJson();
  assert(standalone["event_log"].as<JsonObjectConst>() == snapshot["event_log"].as<JsonObjectConst>());
  const auto mixed = standalone["event_log"]["events"];
  assert(mixed.size() == founderEvents::Capacity);
  assert(mixed[0]["type"] == "FALLBACK_REQUIRED" && mixed[0]["percent"] == 10 && mixed[0]["severity"] == "warning");
  assert(mixed[1]["type"] == "INPUT_LOST" && mixed[1]["priority"] == 1 && mixed[1]["severity"] == "warning");
  assert(mixed[1]["device"] == "FAN1" && mixed[1]["name"] == FanName);
  assert(mixed[1]["category"] == "automation");
  assert(mixed[1]["value"].isNull() && mixed[1]["percent"].isUnbound());
  assert(mixed[2]["type"] == "CONFIGURATION_SAVED" && mixed[2]["name"].isUnbound() && mixed[2]["severity"] == "info");
  assert(mixed[2]["category"] == "configuration");
  assert(mixed[2]["source"].isUnbound() && mixed[2]["input_state"].isUnbound());

  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 23.5f, "SHT4x@ch0/0x44");
  signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 53, "SHT4x@ch0/0x44");
  for (unsigned index = 0; index < 8; ++index) {
    JsonDocument sensor;
    sensor["cmd"] = "save_virtual_sensor";
    sensor["expected_revision"] = index;
    sensor["name"] = "Climate position " + std::to_string(index + 1);
    sensor["temperature_source"] = "SHT4x@ch0/0x44";
    sensor["humidity_source"] = "SHT4x@ch0/0x44";
    String body;
    serializeJson(sensor, body);
    assert(run(body.c_str()));
  }
  auto& external = founderMqttInputs::bank();
  JsonDocument bindings;
  for (unsigned i = 0; i < founderMqttInputs::Capacity; ++i) {
    auto row = bindings.add<JsonObject>();
    row["id"] = std::string(17, 'a') + std::to_string(i);
    row["signal"] = "climate.humidity_pct";
  }
  assert(external.parse(bindings.as<JsonArrayConst>()));
  for (unsigned i = 0; i < external.count; ++i) {
    const std::string payload = "{\"v\":1,\"epoch_s\":100,\"unit\":\"%\",\"value\":" + std::to_string(i) + "}";
    assert(external.accept(i, payload.c_str(), payload.size(), 100, millis()));
  }
  const auto originalCatalog = founderDevices::signalCatalog;
  if (inventory) founderDevices::signalCatalog = inventory;
  server.request("/api/v1/status", HTTP_GET);
  const size_t combinedBytes = server.body.length();
  JsonDocument combined, published;
  assert(server.code == 200 && !deserializeJson(combined, server.body));
  assert(combined["equipment"].size() == 5 && combined["fan_ports"].size() == 2 &&
         combined["event_log"]["events"].size() == founderEvents::Capacity &&
         combined["virtual_sensors"]["items"].size() == 8);
  String telemetry;
  assert(founderVirtualSensors::telemetry(telemetry) && telemetry.length() <= 16 * 1024);
  assert(!deserializeJson(published, telemetry) && published["items"].size() == 8);
  server.request("/api/v1/signals", HTTP_GET);
  JsonDocument signals;
  assert(server.code == 200 && !deserializeJson(signals, server.body));
  assert(signals["virtual_sensors"]["items"] == published["items"]);
  const size_t signalBytes = server.body.length();
  if (inventory) {
    const auto rows = signals["devices"].as<JsonArrayConst>();
    assert(rows.size() == 64 && rows == combined["devices"].as<JsonArrayConst>());
    unsigned samples = 0;
    for (auto row : rows) {
      assert(row["ready"] == true && row["valid"] == true);
      for (auto signal : row["signals"].as<JsonArrayConst>()) {
        assert(signal["valid"] == true && signal["quality"] == "OK" && signal["age_ms"] == 1234);
        ++samples;
      }
    }
    assert(samples == 136);
    // Host regression budgets with spare room for additional diagnostics.
    // These are serialized object lengths, not total allocator consumption.
    constexpr size_t localBudget = 128 * 1024, signalBudget = 48 * 1024;
    assert(combinedBytes > 64 * 1024 && combinedBytes * 5 <= localBudget * 4);
    assert(signalBytes * 5 <= signalBudget * 4);
    const auto saved = testNvs::data;
    const auto blocks = testExternalBlocks;
    const auto attempts = testExternalAttempts;
    assert(blocks == 6 && founderWeb::inputTiming().externalSlots == 2);
    const std::string get = "GET /api/v1/status?compression=deflate HTTP/1.1\r\nHost: cube\r\nAccept-Encoding: deflate\r\n\r\n";
    const std::string release = "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\nContent-Length: 16384\r\n\r\n{";
    testWeb::nextClient = 1;
    testSocket::input[1] = release;
    founderWeb::loop();
    assert(founderWeb::inputTiming().active == 1);
    size_t peak = 0;
    for (unsigned pass = 0; pass < 32; ++pass) {
      // Vary the maximum contiguous String size while a second client
      // remains incomplete. The request slots themselves must be reused.
      const bool constrained = !(pass % 2);
      testString::appendLimit = constrained ? 64 * 1024 : localBudget;
      testString::reserveLimit = constrained ? 8192 : localBudget;
      testSocket::secondSent.clear();
      testSocket::input[2] = get;
      testWeb::nextClient = 2;
      founderWeb::loop();
      founderWeb::loop();
      testString::appendLimit = testString::reserveLimit = testString::NoLimit;
      assert(testSocket::input[2].empty() && !testSocket::secondSent.empty());
      assert(testExternalBlocks == blocks && testExternalAttempts == attempts);
      assert(testNvs::data == saved && restMode_isEnabled());
      if (constrained) {
        assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
      } else {
        assert(server.code == 200 && server.responseHeaders.at("X-GROVA-Status-Encoding") == "input_limit");
        peak = std::max(peak, size_t(server.body.length()));
        JsonDocument reply;
        assert(!deserializeJson(reply, server.body));
        assert(reply["http_input"]["active"] == 1);
        assert(reply["devices"].as<JsonArrayConst>() == rows && reply["equipment"].size() == 5 &&
               reply["virtual_sensors"]["items"].size() == 8);
      }
    }
    testSocket::readError[1] = 0;
    founderWeb::loop();
    testSocket::readError[1] = EAGAIN;
    assert(!founderWeb::inputTiming().active && testNvs::data == saved);
    assert(peak >= combinedBytes && peak * 5 <= localBudget * 4);
    std::cout << "Full inventory under contention: 16 bounded failures, 16 recoveries, " << peak
              << " peak local bytes, " << localBudget - peak << " spare, fixed PSRAM allocations\n";
    std::cout << "Full inventory: 64 sensors, " << samples << " readings, " << strlen(inventory) << " bytes\n";
  }
  const auto readings = signals["mqtt_inputs"].as<JsonArrayConst>();
  assert(readings.size() == founderMqttInputs::Capacity && readings == combined["mqtt"]["inputs"].as<JsonArrayConst>());
  testString::appendLimit = signalBytes - 1;
  server.request("/api/v1/signals", HTTP_GET);
  testString::appendLimit = testString::NoLimit;
  assert(server.code == 503 && server.body == R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})");
  server.request("/api/v1/signals", HTTP_GET);
  JsonDocument recoveredSignals;
  assert(server.code == 200 && !deserializeJson(recoveredSignals, server.body));
  assert(recoveredSignals.as<JsonObjectConst>() == signals.as<JsonObjectConst>());
  for (unsigned i = 0; i < readings.size(); ++i) {
    assert(readings[i]["value"] == i && readings[i]["quality"] == "OK" && readings[i]["sample_epoch_s"] == 100);
    assert(readings[i]["source"] == external.entries[i].source);
  }
  for (unsigned i = 0; i < 8; ++i) {
    const auto item = combined["virtual_sensors"]["items"][i];
    assert(!item["air_vpd_kpa"].isNull() && item["source"] == published["items"][i]["source"]);
  }
  mqttBudget.maxBytes = 32 * 1024 - 64;
  const auto bounded = founderApp::status(founderApp::StatusView::Mqtt, &mqttBudget);
  assert(mqttBudget.compact && bounded.length() <= mqttBudget.maxBytes && !deserializeJson(summary, bounded));
  assert(summary["mqtt_status_compact"] == true && summary["rest_mode"]["enabled"] == true);
  founderDevices::signalCatalog = originalCatalog;
  checkSharedLayoutCapacity();
  std::cout << "Combined capacity: " << combinedBytes << " status bytes, " << telemetry.length()
            << " virtual telemetry bytes, " << signalBytes << " signal snapshot bytes, " << bounded.length() << " compact MQTT bytes\n";
}

static void saveNvs(const char* path) {
  std::ofstream file(path, std::ios::binary);
  assert(file);
  uint32_t n = testNvs::data.size();
  file.write((char*)&n, sizeof(n));
  for (const auto& entry : testNvs::data) {
    uint32_t k = entry.first.size(), v = entry.second.size();
    file.write((char*)&k, sizeof(k));
    file.write(entry.first.data(), k);
    file.write((char*)&v, sizeof(v));
    file.write((const char*)entry.second.data(), v);
  }
  assert(file.good());
}
static void loadNvs(const char* path) {
  std::ifstream file(path, std::ios::binary);
  assert(file);
  uint32_t n;
  file.read((char*)&n, sizeof(n));
  assert(n < 100);
  while (n--) {
    uint32_t k, v;
    file.read((char*)&k, sizeof(k));
    assert(k < 200);
    std::string key(k, ' ');
    file.read(&key[0], k);
    file.read((char*)&v, sizeof(v));
    assert(v < 10000);
    std::vector<uint8_t> bytes(v);
    file.read((char*)bytes.data(), v);
    testNvs::data[key] = bytes;
  }
  assert(file.good());
}
// Snapshot both durable reservations before the simulated driver starts a pump.
template <typename Start>
static void capturePumpReservations(const char* prefix, const char* ledger, Start start) {
  unsigned writes = 0;
  testNvs::afterWrite = [&](const std::string& key) {
    if (writes == 2 || (key != ledger && key != "founder-devices/pump-budget")) return;
    assert(key == (writes ? "founder-devices/pump-budget" : ledger));
    assert(highWrites[founder::OUTPUTS[1].pin] == 0);
    saveNvs((std::string(prefix) + (writes++ ? "-charged" : "-reserved")).c_str());
  };
  start();
  testNvs::afterWrite = {};
  assert(writes == 2 && founderOutputs::applied(1) == 100);
}

static const char* rebootConfig =
    R"({"cmd":"configure_equipment","expected_revision":0,"equipment":[{"id":"dev1","name":"Pumpe neu","profile":"pump","output":"OUT5_1","voltage":5,"max_runtime_ms":1000},{"id":"dev2","name":"Licht neu","profile":"light_0_10v","output":"0_10V_OUT_1","power_output":"OUT12_1","power_voltage":12}],"fan_ports":[{"enabled":true,"name":"Zuluft"},{"enabled":false,"name":"Abluft"}]})";
namespace founderDevices {
static uint32_t secondCo2Sample = UINT32_MAX;
static bool isSecondCo2(SignalRef ref) {
  return secondCo2Sample != UINT32_MAX && ref.source && !strcmp(ref.source, "SCD41@ch2/0x62") &&
         ref.quantity == SIGNAL_CLIMATE_CO2_PPM;
}
static bool isSecondClimate(SignalRef ref) {
  return secondClimateSample != UINT32_MAX && ref.source && !strcmp(ref.source, "SHT4x@ch1/0x44") &&
         (ref.quantity == SIGNAL_CLIMATE_TEMPERATURE_C || ref.quantity == SIGNAL_CLIMATE_HUMIDITY_PCT);
}
bool supportsReference(SignalRef ref) {
  if (!ref.source) return false;
  if (ref.quantity == SIGNAL_CLIMATE_TEMPERATURE_C || ref.quantity == SIGNAL_CLIMATE_HUMIDITY_PCT) {
    return !strncmp(ref.source, "SHT4x@ch", 8) && ref.source[8] >= '0' && ref.source[8] <= '7' &&
           !strcmp(ref.source + 9, "/0x44");
  }
  if (ref.quantity == SIGNAL_CLIMATE_CO2_PPM) {
    return !strcmp(ref.source, "SCD41@ch1/0x62") || !strcmp(ref.source, "SCD41@ch2/0x62") ||
           !strcmp(ref.source, "SCD41@ch7/0x62");
  }
  return ref.quantity == SIGNAL_CLIMATE_PRESSURE_HPA && !strcmp(ref.source, "BME280@ch2/0x76");
}
bool knowsInstance(SignalRef ref) {
  if (isSecondClimate(ref) || isSecondCo2(ref)) {
    return true;
  }
  const auto value = signalRegistry_read(ref.quantity);
  return ref.source && value.valid && !strcmp(value.source, ref.source);
}
SignalSample readInstance(SignalRef ref, uint32_t now) {
  const auto& inputs = founderMqttInputs::bank();
  if (const auto* input = inputs.find(ref)) return inputs.sample(*input, now);
  if (isSecondClimate(ref) || isSecondCo2(ref)) {
    SignalSample sample;
    const bool co2 = ref.quantity == SIGNAL_CLIMATE_CO2_PPM;
    sample.value = co2 ? 720 : ref.quantity == SIGNAL_CLIMATE_TEMPERATURE_C ? 30 : 75;
    sample.sampledAtMs = co2 ? secondCo2Sample : secondClimateSample;
    sample.ageMs = now - sample.sampledAtMs;
    sample.quality = grovaSignal::classify(sample.value, true, sample.ageMs,
                                          founderAutomation::InputMaxAgeMs);
    return sample;
  }
  const auto value = signalRegistry_read(ref.quantity);
  if (!knowsInstance(ref)) {
    return {};
  }
  SignalSample sample;
  sample.value = value.value;
  sample.sampledAtMs = value.updatedAtMs;
  sample.ageMs = now - sample.sampledAtMs;
  sample.quality = grovaSignal::classify(sample.value, true, sample.ageMs,
                                         founderAutomation::InputMaxAgeMs);
  return sample;
}
founderVirtualClimate::Reading readClimate(const char* source, uint32_t now) {
  return founderVirtualClimate::evaluate(readInstance({source, SIGNAL_CLIMATE_TEMPERATURE_C}, now),
                                        readInstance({source, SIGNAL_CLIMATE_HUMIDITY_PCT}, now));
}
void forEachAirVpd(uint32_t now, AirVpdVisitor visitor) {
  const auto temperature = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  const auto climate = readClimate(temperature.source, now);
  if (climate.quality == grovaSignal::Quality::Valid) {
    visitor(temperature.source, climate.values.vpdKpa, climate.ageMs);
  }
}
founderAutomation::Reading readSignal(SignalId id, const char* source) {
  auto v = signalRegistry_read(id);
  if (strcmp(v.source, source)) {
    return {};
  }
  return {v.value, v.valid, uint32_t(signalRegistry_ageMs(id))};
}
}  // namespace founderDevices
static void testConditionTree() {
  using namespace founderAutomation;
  using Result = ConditionResult;
  Config config;
  config.count = 2;
  Decision decision;
  const Reading inputs[] = {{0, true, 0}, {2, true, 0}, {}};
  constexpr Result expectedAnd[3][3] = {
      {Result::False, Result::False, Result::False},
      {Result::False, Result::True, Result::Unknown},
      {Result::False, Result::Unknown, Result::Unknown},
  };
  constexpr Result expectedOr[3][3] = {
      {Result::False, Result::True, Result::Unknown},
      {Result::True, Result::True, Result::True},
      {Result::Unknown, Result::True, Result::Unknown},
  };
  constexpr Result expectedNot[] = {Result::True, Result::False, Result::Unknown};
  JsonDocument group;
  assert(!deserializeJson(group,
      R"({"op":"and","args":[{"op":"gt","rule":0,"value":1},{"op":"gt","rule":1,"value":1}]})"));
  Condition condition;
  for (bool conjunction : {true, false}) {
    group["op"] = conjunction ? "and" : "or";
    assert(parseCondition(group.as<JsonObjectConst>(), config, condition));
    assert(!conditionRequiresCalendar(condition));
    for (unsigned left = 0; left < 3; ++left) {
      decision.rules[0].input = inputs[left];
      for (unsigned right = 0; right < 3; ++right) {
        decision.rules[1].input = inputs[right];
        const Result expected = conjunction ? expectedAnd[left][right] : expectedOr[left][right];
        ConditionTrace trace;
        assert(evaluateCondition(condition, config, decision) == expected);
        assert(evaluateCondition(condition, config, decision, {}, &trace) == expected);
        assert(trace.results[0] == expected);
      }
    }
  }

  const auto parseTree = [&](const char* json) {
    JsonDocument tree;
    assert(!deserializeJson(tree, json));
    return parseCondition(tree.as<JsonObjectConst>(), config, condition);
  };
  assert(parseTree(R"({"op":"or","args":[{"op":"is_valid","rule":0},{"op":"not","args":[{"op":"date_range","start_date":20280101,"end_date":20281231}]}]})"));
  assert(conditionRequiresCalendar(condition));
  assert(!conditionRequiresCalendar(Condition{}));
  assert(parseTree(R"({"op":"not","args":[{"op":"gt","rule":0,"value":1}]})"));
  for (unsigned i = 0; i < 3; ++i) {
    decision.rules[0].input = inputs[i];
    assert(evaluateCondition(condition, config, decision) == expectedNot[i]);
  }

  assert(parseTree(R"({"op":"not","args":[{"op":"not","args":[{"op":"not","args":[{"op":"is_valid","rule":0}]}]}]})"));
  assert(condition.count == 4);
  assert(!parseTree(R"({"op":"not","args":[{"op":"not","args":[{"op":"not","args":[{"op":"not","args":[{"op":"is_valid","rule":0}]}]}]}]})"));
  for (const char* malformed : {
           R"({"op":"and","args":[{"op":"is_valid","rule":0}]})",
           R"({"op":"or","args":[]})",
           R"({"op":"not","args":[{"op":"is_valid","rule":0},{"op":"is_valid","rule":1}]})",
           R"({"op":"not","args":{"op":"is_valid","rule":0}})",
           R"({"op":"not","args":[null]})",
           R"({"op":"not","args":[{"op":"is_valid","rule":2}]})",
       }) {
    assert(!parseTree(malformed));
    assert(condition.count == 0);
  }

  auto children = group["args"].as<JsonArray>();
  const auto leaf = children[0].as<JsonObjectConst>();
  while (children.size() < 14) children.add(leaf);
  assert(parseCondition(group.as<JsonObjectConst>(), config, condition));
  assert(condition.count == 15);
  children.add(leaf);
  assert(!parseCondition(group.as<JsonObjectConst>(), config, condition));
  assert(condition.count == 0);
}

static String readLiveHistory() {
  String output;
  assert(founderHistory::liveJson(output) == 200);
  return output;
}

static void checkStatusEncoding(WebServer& server) {
  const unsigned reserved = testExternalBlocks, previousLimit = testExternalBlockLimit;
  server.arguments["compression"] = "deflate";
  for (const auto* accept : {"", "deflate;q=0", "gzip", "gzip, deflate;q=0", "x-deflate", "deflate2", "*"}) {
    server.requestHeaders["Accept-Encoding"] = accept;
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && !server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  }
  for (const auto* offer : {"DEFLATE", "gzip, deflate", "gzip, \tDeFlAtE  , br"}) {
    server.requestHeaders["Accept-Encoding"] = offer;
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "deflate");
  }
  server.request("/api/status", HTTP_GET);
  assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "deflate");
  assert(server.body.length() == 3 && !memcmp(server.body.c_str(), "a\0b", 3));
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "compressed");
  testDeflateStalled = true;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "codec_error");
  testDeflateStalled = false;
  for (unsigned limit : {0U, 1U}) {
    testExternalBlockLimit = reserved + limit;
    server.request("/api/v1/status", HTTP_GET);
    assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{' && testExternalBlocks == reserved);
    assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == (limit ? "buffer_unavailable" : "workspace_unavailable"));
  }
  testExternalBlockLimit = reserved + 2;
  testEncoderChunkUs = 26000;
  server.request("/api/v1/status", HTTP_GET);
  assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{' && testExternalBlocks == reserved);
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "deadline" &&
         server.responseHeaders.at("X-GROVA-Encode-Us") == "26000");
  testEncoderChunkUs = 0;
  server.arguments.erase("compression");
  server.request("/api/v1/status", HTTP_GET);
  assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  assert(!server.responseHeaders.count("X-GROVA-Status-Encoding"));
  server.requestHeaders.erase("Accept-Encoding");
  assert(testExternalBlocks == reserved);
  testExternalBlockLimit = previousLimit;
}

static void checkStatusHttpTiming(WebServer& server) {
  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  const auto firstStart = esp_timer_get_time();
  server.request("/api/v1/status", HTTP_GET);
  const auto firstBuild = esp_timer_get_time() - firstStart - 1000;
  const auto firstBytes = server.body.length();
  assert(firstBuild > 10 && firstBytes > 0 && server.code == 200);
  assert(server.responseHeaders.at("Cache-Control") == "no-store");
  JsonDocument report;
  assert(!deserializeJson(report, server.body));
  assert(report["status_http_timing"].isUnbound());

  testString::afterConcat = [] { simulatedTimerOffsetUs += 1; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  const auto secondStart = esp_timer_get_time();
  server.request("/api/status", HTTP_GET);
  const auto secondBuild = esp_timer_get_time() - secondStart - 1600;
  const auto secondBytes = server.body.length();
  assert(secondBuild > 0 && secondBuild < firstBuild && server.code == 200);
  assert(secondBytes > firstBytes);
  assert(server.responseHeaders.at("Cache-Control") == "no-store");
  assert(!deserializeJson(report, server.body));
  assert(report["status_http_timing"]["last_status"] == 200);
  assert(report["status_http_timing"]["last_bytes"] == firstBytes);
  assert(report["status_http_timing"]["last_build_us"] == firstBuild);
  assert(report["status_http_timing"]["last_send_us"] == 100);
  assert(report["status_http_timing"]["response_count"] == 1);
  assert(report["status_http_timing"]["unavailable_count"] == 0);

  testString::afterConcat = nullptr;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  founderApp::status();  // Serial or MQTT can generate status between HTTP replies.
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  const auto timing = report["status_http_timing"];
  assert(timing["last_status"] == 200 && timing["last_bytes"] == secondBytes);
  assert(timing["last_build_us"] == secondBuild && timing["last_send_us"] == 700);
  assert(timing["max_build_us"] == firstBuild && timing["max_send_us"] == 700);
  assert(timing["max_bytes"] == secondBytes);
  assert(timing["response_count"] == 2 && timing["unavailable_count"] == 0);
  assert(report["history_http_timing"].isUnbound());
  simulatedTimerOffsetUs = originalOffset;
  std::cout << "Status HTTP timing passed: both aliases, previous response, timer wrap, phases and peaks\n";
}

static void checkStatusWriteFailures(WebServer& server) {
  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    const auto prior = statusJson();
    const auto previousTiming = prior["status_http_timing"];
    // Exercise the first buffered write and a failure after two complete chunks.
    testString::appendLimit = !strcmp(path, "/api/v1/status") ? 0 : 128;
    server.request(path, HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    const auto errorBytes = server.body.length();
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    const auto timing = recovered["status_http_timing"];
    assert(timing["last_status"] == 503 && timing["last_bytes"] == errorBytes);
    assert(timing["response_count"] == previousTiming["response_count"].as<uint32_t>() + 1);
    assert(timing["unavailable_count"] == previousTiming["unavailable_count"].as<uint32_t>() + 1);
    assert(timing["max_bytes"].as<unsigned>() > errorBytes);
    assert(recovered["cube_id"].is<const char*>());
  }
  std::cout << "Status root write failure: 503 on both aliases, valid recovery and error timing\n";

  String outputs;
  assert(founderOutputs::appendJson(outputs));
  for (size_t limit = 0; limit < outputs.length(); ++limit) {
    String partial;
    testString::appendLimit = limit;
    assert(!founderOutputs::appendJson(partial));
  }
  testString::appendLimit = testString::NoLimit;

  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char Field[] = " ,\"voltage_setpoint\":";
      return size == sizeof(Field) - 1 && !memcmp(data, Field, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["outputs"].size() == 5);
    assert(recovered["status_http_timing"]["last_status"] == 503);
  }
  std::cout << "Status outputs write failure: every byte limit, 503 on both aliases and valid recovery\n";

  for (const auto* path : {"/api/v1/status", "/api/status", "/api/v1/signals"}) {
    const bool signals = !strcmp(path, "/api/v1/signals");
    testString::rejectConcat = [](const char* data, size_t size) {
      return size == strlen(founderDevices::signalCatalog) &&
             !memcmp(data, founderDevices::signalCatalog, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503);
    assert(server.body == (signals ? R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})"
                                   : R"({"error":"STATUS_MEMORY"})"));
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["devices"].is<JsonArray>() && recovered["virtual_sensors"].is<JsonObject>());
  }
  std::cout << "Device section write failure: 503 and recovery on status and signals routes\n";

  String telemetry;
  assert(founderVirtualSensors::telemetry(telemetry));
  String unchanged("previous");
  testString::appendLimit = telemetry.length() - 1;
  assert(!founderVirtualSensors::telemetry(unchanged) && unchanged == "previous");
  testString::appendLimit = testString::NoLimit;
  testString::rejectConcat = [](const char* data, size_t size) {
    constexpr char Prefix[] = "{\"version\":1,";
    return size >= sizeof(Prefix) - 1 && !memcmp(data, Prefix, sizeof(Prefix) - 1);
  };
  server.request("/api/v1/signals", HTTP_GET);
  testString::rejectConcat = nullptr;
  assert(server.code == 503 && server.body == R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})");
  server.request("/api/v1/signals", HTTP_GET);
  JsonDocument compact, recoveredSignals;
  assert(!deserializeJson(compact, telemetry));
  assert(server.code == 200 && !deserializeJson(recoveredSignals, server.body));
  assert(compact.as<JsonVariantConst>() == recoveredSignals["virtual_sensors"].as<JsonVariantConst>());
  std::cout << "Compact signal write failure: final flush and HTTP failure, recovery matches telemetry\n";

  struct DeniedAllocator : ArduinoJson::Allocator {
    void* allocate(size_t) override { return nullptr; }
    void deallocate(void*) override {}
    void* reallocate(void*, size_t) override { return nullptr; }
  } allocator;
  JsonDocument overflow(&allocator);
  overflow["field"] = true;
  assert(overflow.overflowed());
  String equipment;
  const auto epoch = founderClock::calendar().epoch;
  assert(!founderJson::appendObject(equipment, overflow, founderJson::ObjectLayout::Members));
  assert(equipment.length() == 0 && founderEquipment::appendJson(equipment, epoch));
  for (const size_t limit : {size_t(0), size_t(64), equipment.length() - 1}) {
    String partial;
    testString::appendLimit = limit;
    assert(!founderEquipment::appendJson(partial, epoch));
  }
  testString::appendLimit = testString::NoLimit;
  static const char* rejectedEquipmentField;
  for (const auto* field : {"\"equipment_settings_ok\":", "\"device_catalog\":", "\"equipment\":"}) {
    rejectedEquipmentField = field;
    for (const auto* path : {"/api/v1/status", "/api/status"}) {
      testString::rejectConcat = [](const char* data, size_t size) {
        const size_t prefix = strlen(rejectedEquipmentField);
        return size >= prefix && !memcmp(data, rejectedEquipmentField, prefix);
      };
      server.request(path, HTTP_GET);
      testString::rejectConcat = nullptr;
      assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
      assert(server.responseHeaders.at("Cache-Control") == "no-store");
      server.request(path, HTTP_GET);
      JsonDocument recovered;
      assert(server.code == 200 && !deserializeJson(recovered, server.body));
      assert(recovered["fan_ports"].size() == 2 && recovered["equipment"].is<JsonArray>());
      assert(recovered["device_catalog"].is<JsonArray>() && recovered["output_capabilities"].size() == 5);
    }
  }
  std::cout << "Equipment status failure: overflow, all groups, final write and HTTP recovery\n";

  String events;
  assert(founderEvents::snapshot(events));
  String failed;
  testString::appendLimit = events.length() - 1;
  assert(!founderEvents::snapshot(failed));
  testString::appendLimit = testString::NoLimit;
  assert(failed.length() == 0);

  for (const auto* path : {"/api/v1/status", "/api/status", "/api/v1/events"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char FirstField[] = "\"event_log\":";
      const size_t opening = size && data[0] == '{' ? 1 : 0;
      return size >= opening + sizeof(FirstField) - 1 &&
             !memcmp(data + opening, FirstField, sizeof(FirstField) - 1);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503);
    assert(server.body == (!strcmp(path, "/api/v1/events") ? R"({"message":"Event log unavailable","error":"EVENTS_UNAVAILABLE"})"
                                                          : R"({"error":"STATUS_MEMORY"})"));
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["event_log"]["events"].is<JsonArray>());
  }
  std::cout << "Event log write failure: final flush, 503 and recovery on events and status routes\n";

  const String complete = founderApp::status();
  assert(complete.length() && complete[complete.length() - 1] == '}');
  testString::appendLimit = complete.length() - 1;
  assert(founderApp::status().length() == 0);
  testString::appendLimit = testString::NoLimit;
  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char Field[] = "\"fan_control\":{}";
      return size == sizeof(Field) - 1 && !memcmp(data, Field, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["fan_control"].is<JsonObject>());
  }
  std::cout << "Fan status failure: final delimiter and both status aliases recover\n";
}

static void checkPageProtection(const WebServer& server) {
  const auto& headers = server.responseHeaders;
  assert(headers.at("Content-Security-Policy") == "frame-ancestors 'self'");
  assert(headers.at("X-Frame-Options") == "SAMEORIGIN");
  assert(headers.at("X-Content-Type-Options") == "nosniff");
  assert(headers.at("Referrer-Policy") == "no-referrer");
}

static void checkWifiHttpInput() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto saved = testNvs::data;
  const std::string station = "Host: grova.local\r\nOrigin: http://grova.local\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string ap = "Host: 192.168.4.1\r\nOrigin: http://192.168.4.1\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string key = "x-grova-setup-key: fixture-setup-key\r\n";
  const std::string local = "X-GROVA-Setup-Request: 1\r\n";
  const std::string mime = "Content-Type: application/x-www-form-urlencoded;charset=UTF-8\r\n";
  const std::string form = "ssid=Gr%C3%BCn+%2B+A%26B&password=fixture%2Bword%3D%25%23";
  const auto wire = [](const std::string& methodPath, const std::string& headers, const std::string& body) {
    return methodPath + " HTTP/1.1\r\n" + headers + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  };
  const auto transfer = [&](const std::string& request, int expected, size_t chunk = 13) {
    testSocket::sent.clear();
    for (size_t offset = 0; offset < request.size(); offset += chunk) {
      assert(testSocket::sent.empty() && testSocket::input[1].empty());
      if (!offset) testWeb::nextClient = 1;
      testSocket::input[1] = request.substr(offset, chunk);
      founderWeb::loop();
    }
    assert(testSocket::sent.find("HTTP/1.1 " + std::to_string(expected)) == 0);
    for (const char* value : {"fixture-setup-key", "fixture+word", "fixture%2Bword"})
      assert(testSocket::sent.find(value) == std::string::npos);
  };
  // Station clients need the OLED key even after a successful submission.
  transfer(wire("POST /api/v1/wifi", station + mime + key, form), 202, 1);
  assert(trials == 1 && trialSsid == "Grün + A&B" && trialPassword == "fixture+word=%#");
  transfer(wire("POST /api/v1/wifi", station + mime, form), 403);
  assert(testSocket::sent.find("WIFI_SETUP_KEY") != std::string::npos);
  transfer(wire("POST /api/v1/wifi", "Host: grova.local\r\nOrigin: http://other\r\n" + mime + key, form), 403);
  transfer(wire("POST /api/v1/wifi?password=ignored", station + mime + key, form), 400, 1024);
  transfer(wire("POST /api/v1/wifi", station + mime + key, form + "&%73sid=other"), 400);
  transfer(wire("POST /api/v1/wifi", station + mime + key, form + "%00"), 400);
  transfer(wire("POST /api/v1/wifi/direct", station + key, ""), 403);
  assert(trials == 1 && !directRequests);

  const std::string address = "POST /api/v1/wifi/address";
  const std::string literal = "Host: 192.168.1.97\r\nOrigin: http://192.168.1.97\r\n";
  const std::string change = "action=try&device=GROVA-CCDDEEFF1234&ip=192.168.1.31&mask=255.255.255.0&gateway=192.168.1.1&dns=192.168.1.1";
  WiFi.link = WL_CONNECTED;
  transfer(wire(address, station + mime + key, change), 403);
  transfer(wire(address, literal + mime, change), 403);
  transfer(wire(address, literal + mime + key + "Sec-Fetch-Site: cross-site\r\n", change), 403);
  transfer(wire(address, literal + mime + key, change + "&%69p=192.168.1.31"), 400);
  transfer(wire(address, literal + mime + key, change + "&ssid=other"), 400);
  transfer(wire(address + "?action=confirm", literal + mime + key, change), 400, 1024);
  transfer(wire(address, literal + mime + key, change + "%00"), 400);
  assert(!stationAddressAttempts);
  transfer(wire(address, literal + mime + key, change), 202, 1);
  assert(stationAddressAttempts == 1);
  WiFi.link = 0;
  // On the setup AP the custom header takes the place of the OLED key.
  setup = setupPortalActive = true;
  stationConnected = false;
  server.localAddress = 2;
  transfer(wire("GET /", ap, ""), 200);
  assert(server.usedSendP);
  checkPageProtection(server);
  transfer(wire("GET /wifi", ap, ""), 200);
  checkPageProtection(server);
  transfer(wire("GET /api/v1/wifi", ap, ""), 200);
  JsonDocument state;
  assert(!deserializeJson(state, server.body) && state["requires_key"] == false && state["direct_available"] == true);
  transfer(wire(address, ap + local + mime, change), 403);
  assert(stationAddressAttempts == 1);
  transfer(wire("POST /api/v1/wifi/scan", ap + local, ""), 202);
  WiFi.scan = 1;
  transfer(wire("GET /api/v1/wifi/scan", ap + local, ""), 200);
  assert(!deserializeJson(state, server.body) && state["networks"][0]["ssid"] == WiFi.SSID(0));
  transfer(wire("GET /api/v1/wifi/scan", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/scan", "Host: 192.168.4.1\r\nSec-Fetch-Site: cross-site\r\n" + local, ""), 403);
  assert(scans == 1);
  transfer(wire("POST /api/v1/wifi", ap + mime + key, form), 403);
  transfer(wire("POST /api/v1/wifi", ap + mime + local, "ssid=Open+network&password="), 202);
  assert(trials == 2 && trialSsid == "Open network" && trialPassword.empty());
  transfer(wire("GET /api/v1/status", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/direct", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/direct", ap + local, ""), 200);
  assert(directRequests == 1);

  setup = false;
  directWifi = true;
  transfer(wire("GET /api/v1/status", station, ""), 403);
  transfer(wire("GET /api/v1/status", ap, ""), 200);
  assert(!deserializeJson(state, server.body) && state["wifi_direct"] == true);
  // A direct client that stops reading the setup page cannot keep the loop.
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  const auto before = nowMs;
  testSocket::input[1] = wire("GET /wifi", ap, "");
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(nowMs == before + 250);
  testSocket::onSend = nullptr;
  transfer(wire("GET /api/v1/wifi", ap, ""), 200);
  assert(restMode_isEnabled() && testNvs::data == saved);
  std::cout << "Wi-Fi HTTP ingress: station key, AP header, form, scan, direct mode and stalled page passed\n";
}

static bool setupRoute(const std::string& path) {
  return path == "/wifi" || path == "/api/v1/wifi" ||
         path == "/api/v1/wifi/direct" || path == "/api/v1/wifi/scan" || path == "/api/v1/wifi/address";
}

static std::vector<std::string> operationalPosts(const WebServer& server) {
  std::vector<std::string> posts;
  for (const auto& entry : server.routes) {
    if (entry.first.second == HTTP_POST && !setupRoute(entry.first.first)) posts.push_back(entry.first.first);
  }
  assert(posts.size() >= 9);
  return posts;
}

static void checkConcurrentOrigins(WebServer& server) {
  const std::string body = R"({"cmd":"set_rest_mode","enabled":false})";
  const std::string local = "Host: grova.local\r\nOrigin: http://grova.local\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string frame = "Content-Type: application/json\r\nContent-Length: " +
                            std::to_string(body.size()) + "\r\n\r\n" + body;
  const auto saved = testNvs::data;
  const auto writes = outputDriverWrites;
  unsigned checked = 0;
  for (const auto& route : operationalPosts(server)) {
    const std::string head = "POST " + route + " HTTP/1.1\r\nHost: grova.local\r\n";
    for (const auto* headers : {"Origin: http://other.local\r\n", "Sec-Fetch-Site: cross-site\r\n",
                                "Origin: null\r\nSec-Fetch-Site: same-origin\r\n"}) {
      const auto request = head + headers + frame;
      for (const auto split : {head.size() + 1, request.size() - 1}) {
        testSocket::sent.clear();
        testSocket::secondSent.clear();
        testSocket::input[1] = request.substr(0, split);
        testWeb::nextClient = 1;
        founderWeb::loop();
        assert(testSocket::input[1].empty() && testSocket::sent.empty());
        testSocket::input[2] = "GET /api/v1/events HTTP/1.1\r\n" + local + "\r\n";
        testWeb::nextClient = 2;
        founderWeb::loop();
        assert(testSocket::secondSent.find("HTTP/1.1 200") == 0 && testSocket::sent.empty());
        testSocket::input[1] = request.substr(split);
        founderWeb::loop();
        assert(testSocket::sent.find("HTTP/1.1 403") == 0);
        assert(testSocket::sent.find("REQUEST_ORIGIN") != std::string::npos);
        assert(!server.indexedArgumentReads && testNvs::data == saved);
        assert(outputDriverWrites == writes && restMode_isEnabled());
        ++checked;
      }
    }
  }
  // A later local command gets its own headers, independent of the last refusal.
  testSocket::sent.clear();
  testSocket::input[1] = "POST /api/v1/control HTTP/1.1\r\n" + local + frame;
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(testSocket::sent.find("HTTP/1.1 200") == 0 && !restMode_isEnabled());
  std::cout << "Founder browser origins: " << checked << " interleaved POST refusals and local recovery passed\n";
}

static void checkJsonMediaTypes(WebServer& server) {
  server.setRequestBody("{}");
  for (const auto& route : operationalPosts(server)) {
    const auto* path = route.c_str();
    server.requestHeaders.clear();
    server.request(path, HTTP_POST);
    assert(server.code == 415);
    for (const auto* value : {"application/jsonp", "text/plain", "application/json text",
                              "application/json, application/json", "application /json", "application/jso"}) {
      server.requestHeaders["Content-Type"] = value;
      server.request(path, HTTP_POST);
      assert(server.code == 415);
    }
    for (const auto* value : {"application/json", "APPLICATION/JSON", "application/json; charset=utf-8",
                              " \tApplication/Json \t; charset=UTF-8", "application/json \t"}) {
      server.requestHeaders["Content-Type"] = value;
      server.request(path, HTTP_POST);
      assert(server.code == 400);
    }
  }
  server.arguments.clear();
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Founder JSON media types passed on all operational POST handlers\n";
}

static void checkJsonBodyFraming(WebServer& server) {
  server.requestHeaders["Content-Type"] = "application/json";
  constexpr char FramingError[] = R"({"ok":false,"message":"Invalid JSON body length","error":"REQUEST_BODY_LENGTH"})";
  for (const auto& route : operationalPosts(server)) {
    const auto* path = route.c_str();
    server.arguments = {{"plain", "{}"}};
    server.setRequestBody("");
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.setRequestBody("{}");
    server.declaredBodyLength = 3;
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.declaredBodyLength = 1;
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.arguments = {{"plain", ""}};
    server.setRequestBody("{}");
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body != FramingError);
  }
  server.arguments.clear();
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Founder JSON body framing passed on all operational POST handlers\n";
}

static void checkControlAcknowledgments(WebServer& server) {
  assert(statusJson()["control_http_timing"].isUnbound());
  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  testNvs::afterWrite = [](const std::string& key) {
    if (key == "founder-app/targets") simulatedTimerOffsetUs += 80;
  };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 30; };
  server.requestHeaders["Content-Type"] = "application/json";
  server.setRequestBody(R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":63})");
  testString::appendLimit = 1;
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 200 && server.usedSendP);
  assert(server.body == R"({"ok":true,"message":"Command accepted"})");
  assert(getTargetTemp() == 27 && getTargetHum() == 63);
  const auto firstBytes = server.body.length();
  testNvs::afterWrite = {};
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 44; };

  server.setRequestBody(R"({"cmd":"set_targets","temperature_c":26,"humidity_pct":54})");
  testNvs::failKey = "founder-app/targets";
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 400 && server.usedSendP);
  assert(server.body == R"({"ok":false,"message":"Command rejected","error":"COMMAND_REJECTED"})");
  assert(getTargetTemp() == 27 && getTargetHum() == 63);
  const auto secondBytes = server.body.length();
  testNvs::failKey.clear();
  testString::appendLimit = testString::NoLimit;
  testWeb::afterSend = nullptr;

  const auto fallbackReport = statusJson();
  const auto fallbacks = fallbackReport["control_http_timing"];
  assert(fallbacks["last_status"] == 400 && fallbacks["last_bytes"] == secondBytes);
  assert(fallbacks["response_count"] == 2 && fallbacks["fallback_count"] == 2);
  assert(fallbacks["last_build_us"] == 0 && fallbacks["max_build_us"] == 80);
  assert(fallbacks["last_send_us"] == 44 && fallbacks["max_send_us"] == 44);
  assert(fallbacks["max_bytes"] == std::max(firstBytes, secondBytes));

  server.request("/api/v1/control", HTTP_POST);
  JsonDocument ack;
  assert(server.code == 200 && !server.usedSendP && !deserializeJson(ack, server.body));
  assert(ack["ok"] == true && getTargetTemp() == 26 && getTargetHum() == 54);
  server.requestHeaders["Content-Type"] = "text/plain";
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 415);
  const auto finalReport = statusJson();
  const auto timing = finalReport["control_http_timing"];
  assert(timing["last_status"] == 200 && timing["response_count"] == 3 && timing["fallback_count"] == 2);
  assert(timing["max_build_us"] == 80 && timing["max_send_us"] == 44);
  simulatedTimerOffsetUs = originalOffset;
  std::cout << "Founder control acknowledgments preserve committed and rejected outcomes under memory pressure\n";

  server.requestHeaders["Content-Type"] = "application/json";
  std::string command = R"({"cmd":"set_targets","temperature_c":28,"humidity_pct":60,"cmd_id":"body-limit"})";
  command.resize(founderEquipment::BackupMaxBytes, ' ');
  const auto before = testNvs::data;
  server.setRequestBody((command + " ").c_str());
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 400 && server.usedSendP && server.indexedArgumentReads == 0);
  assert(server.body == R"({"ok":false,"message":"Invalid command JSON","error":"REQUEST_BODY_TOO_LARGE"})");
  assert(testNvs::data == before && getTargetTemp() == 26 && getTargetHum() == 54);
  assert(statusJson()["control_http_timing"]["response_count"] == 3);

  server.setRequestBody(command.c_str());
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 200 && server.indexedArgumentReads == 1);
  assert(getTargetTemp() == 28 && getTargetHum() == 60);
  assert(statusJson()["control_http_timing"]["response_count"] == 4);
  std::cout << "Control body limit passed: exact capacity and 400 before the application copy\n";
}

static void checkPreviewHttpTiming(WebServer& server) {
  assert(statusJson()["preview_http_timing"].isUnbound());
  server.request("/api/v1/automation/preview", HTTP_GET);
  assert(server.code == 400 && server.responseHeaders.at("Cache-Control") == "no-store");
  JsonDocument error;
  assert(!deserializeJson(error, server.body) && error["error"] == "EQUIPMENT_SLOT");
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 415 && server.responseHeaders.at("Cache-Control") == "no-store");
  assert(!deserializeJson(error, server.body) && error["error"] == "JSON_MEDIA_TYPE");
  server.requestHeaders["Content-Type"] = "application/json";
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 400 && statusJson()["preview_http_timing"].isUnbound());

  const auto originalOffset = simulatedTimerOffsetUs;
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  server.arguments = {{"slot", "0"}};
  server.request("/api/v1/automation/preview", HTTP_GET);
  assert(server.code == 404);
  server.arguments.clear();
  server.setRequestBody("{}");
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 400);
  server.request("/api/v1/profiles/import/preview", HTTP_POST);
  assert(server.code == 400);

  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 910;
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  const auto start = esp_timer_get_time();
  server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
  const auto build = esp_timer_get_time() - start - 1000;
  const auto bytes = server.body.length();
  assert(server.code == 400 && build > 10);

  testString::afterConcat = nullptr;
  testString::appendLimit = 0;
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
  assert(server.code == 503 && server.usedSendP);
  assert(server.body == R"({"message":"Profile binding preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})");
  const auto fallbackBytes = server.body.length();
  testString::appendLimit = testString::NoLimit;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  simulatedTimerOffsetUs = originalOffset;
  server.requestHeaders.clear();
  server.setRequestBody("");

  const auto report = statusJson();
  const auto timings = report["preview_http_timing"];
  assert(timings.size() == 4);
  for (const auto* key : {"automation_saved", "automation_draft", "profile_import"}) {
    const auto timing = timings[key];
    assert(timing["last_status"] == (!strcmp(key, "automation_saved") ? 404 : 400));
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    assert(timing["last_send_us"] == 100 && timing["max_send_us"] == 100);
  }
  const auto bindings = timings["profile_bindings"];
  assert(bindings["last_status"] == 503 && bindings["last_bytes"] == fallbackBytes);
  assert(bindings["last_build_us"] == 0 && bindings["last_send_us"] == 700);
  assert(bindings["max_bytes"] == std::max(bytes, fallbackBytes));
  assert(bindings["max_build_us"] == build && bindings["max_send_us"] == 700);
  assert(bindings["response_count"] == 2 && bindings["unavailable_count"] == 1);
  std::cout << "Preview HTTP timing passed: four routes, preflight, timer wrap, phases and failure peaks\n";
}

static void checkPreviewBodyLimits(WebServer& server) {
  const struct {
    const char* path;
    const char* timingKey;
    size_t limit;
    const char* error;
  } routes[] = {
    {"/api/v1/history/pid", "pid", founderHistory::MaxPidRequestBytes,
     R"({"error":"PID_SIZE"})"},
    {"/api/v1/history/climate-score", "climate_score", founderHistory::MaxClimateScoreRequestBytes,
     R"({"error":"CLIMATE_SCORE_SIZE"})"},
    {"/api/v1/history/recipe", "history_recipe", founderHistory::MaxRecipeRequestBytes,
     R"({"error":"RECIPE_SIZE"})"},
    {"/api/v1/automation/preview", "automation_draft", founderAutomation::ConfigMaxBytes,
     R"({"message":"Draft exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/profiles/bindings/preview", "profile_bindings", founderProfile::MaxProfileBytes,
     R"({"message":"Profile exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/sensors/redundancy/preview", "sensor_redundancy", 1024,
     R"({"message":"Sensor policy exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/configuration/restore/preview", "restore", founderEquipment::BackupMaxBytes,
     R"({"message":"Restore preview exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/profiles/import/preview", "profile_import", founderProfile::MaxImportBytes,
     R"({"message":"Profile request exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
  };
  server.requestHeaders["Content-Type"] = "application/json";
  for (const auto& route : routes) {
    const auto before = statusJson();
    const auto count = before["preview_http_timing"][route.timingKey]["response_count"].as<unsigned>();
    const auto body = "{}" + std::string(route.limit - 2, ' ');
    server.setRequestBody((body + " ").c_str());
    server.request(route.path, HTTP_POST);
    assert(server.code == 413 && server.usedSendP && server.body == route.error);
    assert(server.responseHeaders.at("Cache-Control") == "no-store" && server.indexedArgumentReads == 0);
    assert(statusJson()["preview_http_timing"][route.timingKey]["response_count"].as<unsigned>() == count);

    server.setRequestBody(body.c_str());
    server.request(route.path, HTTP_POST);
    assert(server.code == 400 && server.indexedArgumentReads == 1);
    assert(statusJson()["preview_http_timing"][route.timingKey]["response_count"] == count + 1);
  }
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Preview body limits passed: exact capacity and 413 before the application copy\n";
}

static void checkSnapshotHttpTiming(WebServer& server) {
  const auto beforeSetup = statusJson();
  assert(beforeSetup["http_route_counts_omit_zero"] == true);
  assert(beforeSetup["snapshot_http_timing"].isUnbound());
  const auto stored = testNvs::data;
  const auto writes = testNvs::writeAttempts;
  const auto driverWrites = outputDriverWrites;
  unsigned reads = 0, posts = 0;
  setupPortalActive = true;
  server.localAddress = 2;
  server.requestHeaders["Content-Type"] = "application/json";
  server.requestHeaders["Host"] = "grova.local";
  server.requestHeaders["Origin"] = "http://grova.local";
  server.requestHeaders["X-GROVA-Local-Request"] = "1";
  for (const auto& entry : server.routes) {
    const auto& [path, method] = entry.first;
    if (setupRoute(path) || (path == "/" && method == HTTP_GET)) continue;
    if (method == HTTP_POST) ++posts;
    if (method == HTTP_GET) ++reads;
    server.setRequestBody(method == HTTP_POST ? R"({"cmd":"set_rest_mode","enabled":false})" : "");
    server.request(path.c_str(), method);
    assert(server.code == 403 && server.responseHeaders.at("Cache-Control") == "no-store");
    JsonDocument error;
    assert(!deserializeJson(error, server.body) && error["error"] == "SETUP_INTERFACE");
    assert(error["message"] == (path == "/api/v1/control" ? "Setup network: controls disabled" : "Setup network"));
    assert(error.size() <= 3 && server.indexedArgumentReads == 0);
    assert(testNvs::writeAttempts == writes && testNvs::data == stored);
    assert(outputDriverWrites == driverWrites && restMode_isEnabled());
  }
  assert(reads >= 16 && posts >= 9);
  std::cout << "Setup isolation: " << reads << " GET and " << posts << " POST handlers denied before dispatch\n";
  server.requestHeaders.clear();
  server.setRequestBody("");
  setupPortalActive = false;
  server.localAddress = 1;
  const auto afterSetup = statusJson();
  for (const char* key : {"status_http_timing", "history_http_timing", "snapshot_http_timing",
                         "preview_http_timing"}) {
    assert(beforeSetup[key].isUnbound() && afterSetup[key].isUnbound());
  }

  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 910;
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  const char* routes[] = {"/api/v1/events", "/api/v1/signals", "/api/v1/configuration",
                          "/api/v1/virtual-sensors/configuration"};
  const char* keys[] = {"events", "signals", "equipment_configuration", "virtual_sensor_configuration"};
  uint32_t eventBuild = 0, eventBytes = 0;
  for (unsigned i = 0; i < 4; ++i) {
    const auto start = esp_timer_get_time();
    server.request(routes[i], HTTP_GET);
    const auto build = esp_timer_get_time() - start - 1000;
    if (server.code != 200 || build <= 10) {
      std::cerr << routes[i] << " returned " << server.code << " after " << build << " build us\n";
    }
    assert(server.code == 200 && server.body.length() && build > 10);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    testString::afterConcat = nullptr;
    const auto report = statusJson();
    const auto timing = report["snapshot_http_timing"][keys[i]];
    assert(report["snapshot_http_timing"].size() == i + 1);
    assert(timing["last_status"] == 200 && timing["last_bytes"] == server.body.length());
    assert(timing["last_build_us"] == build && timing["last_send_us"] == 100);
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    if (i == 0) {
      eventBuild = build;
      eventBytes = server.body.length();
    }
    testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  }
  testString::afterConcat = nullptr;
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  testString::appendLimit = 0;
  server.request(routes[0], HTTP_GET);
  testString::appendLimit = testString::NoLimit;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  simulatedTimerOffsetUs = originalOffset;
  assert(server.code == 503 && server.usedSendP && server.body == R"({"message":"Event log unavailable","error":"EVENTS_UNAVAILABLE"})");
  const auto recovered = statusJson();
  const auto events = recovered["snapshot_http_timing"]["events"];
  assert(events["last_status"] == 503 && events["last_bytes"] == server.body.length());
  assert(events["last_build_us"] == 0 && events["last_send_us"] == 700);
  assert(events["max_build_us"] == eventBuild && events["max_send_us"] == 700);
  assert(events["max_bytes"] == std::max<size_t>(eventBytes, server.body.length()));
  assert(events["response_count"] == 2 && events["unavailable_count"] == 1);
  assert(recovered["snapshot_http_timing"]["signals"]["max_send_us"] == 100);
  std::cout << "Snapshot HTTP timing passed: four independent routes, wrap, preflight and failure\n";
}

static void checkHistoryHttpTiming() {
  founderWeb::begin();
  assert(testWeb::started);
  auto& server = *testWeb::started;
  checkPreviewHttpTiming(server);
  checkPreviewBodyLimits(server);
  checkJsonMediaTypes(server);
  checkJsonBodyFraming(server);
  checkStatusHttpTiming(server);
  checkStatusWriteFailures(server);
  checkStatusEncoding(server);
  JsonDocument report;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  assert(report["history_http_timing"].isUnbound());

  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  uint32_t liveBuild = 0, liveBytes = 0;
  const char* const routes[] = {
      "/api/v1/history", "/api/v1/history/daily", "/api/v1/history/weekly",
      "/api/v1/history/monthly", "/api/v1/history/summary"};
  const char* const keys[] = {"live", "daily", "weekly", "monthly", "summary"};
  server.arguments = {{"source", "FAN1"}, {"signal", "actuation.percent"}, {"minutes", "5"}};
  for (unsigned i = 0; i < 5; ++i) {
    testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
    testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
    testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
    const auto started = esp_timer_get_time();
    server.request(routes[i], HTTP_GET);
    const auto build = esp_timer_get_time() - started - 1600;
    const auto bytes = server.body.length();
    assert(build > 0 && server.code == 200 && bytes);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    testString::afterConcat = nullptr;
    testWeb::afterHeader = testWeb::afterSend = nullptr;

    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(report, server.body));
    const auto timing = report["history_http_timing"][keys[i]];
    assert(timing["last_status"] == 200 && timing["last_bytes"] == bytes);
    assert(timing["last_build_us"] == build && timing["last_send_us"] == 700);
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    assert(timing["max_build_us"] == build && timing["max_send_us"] == 700 && timing["max_bytes"] == bytes);
    if (i == 0) {
      liveBuild = build;
      liveBytes = bytes;
    }
  }

  testString::reserveLimit = 64;
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  server.request("/api/v1/history", HTTP_GET);
  assert(server.code == 503 && server.usedSendP && server.body == R"({"error":"HISTORY_MEMORY"})");
  const auto errorBytes = server.body.length();
  testString::reserveLimit = testString::NoLimit;
  testWeb::afterSend = nullptr;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  const auto live = report["history_http_timing"]["live"];
  assert(live["last_status"] == 503 && live["last_bytes"] == errorBytes);
  assert(live["response_count"] == 2 && live["unavailable_count"] == 1);
  assert(report["history_http_timing"]["daily"]["response_count"] == 1);
  assert(report["history_http_timing"]["daily"]["unavailable_count"] == 0);
  assert(live["last_build_us"] == 0 && live["last_send_us"] == 100);
  assert(live["max_build_us"] == liveBuild && live["max_send_us"] == 700 && live["max_bytes"] == liveBytes);
  assert(report["history_http_timing"].size() == 5);
  for (const auto* path : {"/api/v1/history", "/api/v1/history/summary"}) {
    testString::appendLimit = 64;
    server.request(path, HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.usedSendP && server.body == R"({"error":"HISTORY_MEMORY"})");
    server.request(path, HTTP_GET);
    assert(server.code == 200 && !server.usedSendP && !deserializeJson(report, server.body));
  }
  assert(report["capture"].isUnbound());
  server.arguments["identity"] = "1";
  server.request("/api/v1/history/summary", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  assert(report["capture"]["cube_id"] == founderApp::deviceId());
  assert(report["capture"]["boot_session_id"] == founderApp::bootSession());
  server.arguments.erase("identity");
  simulatedTimerOffsetUs = originalOffset;
  std::cout << "History HTTP timing passed: production routes, timer wrap, phases, bytes and error peaks\n";
}

static void checkBackupHttpWriteFailures(WebServer& server) {
  for (const auto* path : {"/api/v1/configuration", "/api/v1/virtual-sensors/configuration"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char prefix[] = "{\"revision\":";
      return size >= sizeof(prefix) - 1 && !memcmp(data, prefix, sizeof(prefix) - 1);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    JsonDocument backup;
    assert(server.code == 200 && !deserializeJson(backup, server.body));
    const String complete = server.body;
    testString::appendLimit = complete.length() - 1;
    server.request(path, HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.usedSendP);
    assert(server.body == R"({"ok":false,"message":"Configuration unavailable","error":"CONFIGURATION_UNAVAILABLE"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    assert(server.code == 200 && server.body == complete.c_str());
  }

  JsonDocument bounded;
  bounded["value"] = "test";
  String response;
  const size_t length = measureJson(bounded);
  testString::largestReserve = 0;
  assert(!founderJson::writeBoundedObject(response, bounded, length - 1));
  assert(testString::largestReserve == 0);
  assert(founderJson::writeBoundedObject(response, bounded, length) && response.length() == length);
  std::cout << "Backup writes: 503 on both routes, complete recovery and size checked before reserve\n";
}

// Only the synthetic room receives the proposed fan command. Each replay
// can see the measurements through the current step, never the next one.
static void checkTemperatureFeedback() {
  const auto stored = testNvs::data;
  const auto writes = outputDriverWrites;
  founderAutomation::Config config{};
  config.count = 1;
  config.fallbackPercent = 17;
  auto& rule = config.rules[0];
  strcpy(rule.source, "SHT4x@ch0/0x44");
  rule.signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  rule.target = 22;
  rule.band = 5;
  rule.delaySeconds = 0;
  rule.hysteresis = 0;
  assert(founderAutomation::valid(config, true, false, 0));
  const auto simulate = [&](bool enabled, bool dropout) {
    founderHistory::begin();
    double temperature = 22, fan = 0;
    unsigned increased = 0, rollback = 0;
    double peak = temperature, tailError = 0;
    for (unsigned step = 0; step < 120; ++step) {
      const bool missing = dropout && step == 31;
      founderDevices::replaySensorSkew = missing ? -1 : 0;
      founderDevices::replayTemperature = temperature;
      nowMs += 30000;
      founderHistory::loop();
      JsonDocument report;
      founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 60, {}, 0, enabled);
      assert(!report.overflowed() && report["frames"].size() == step + 1);
      const auto frame = report["frames"][step];
      assert(frame["demand_percent"].is<unsigned>());
      const unsigned ordinary = frame["demand_percent"];
      auto trial = report["temperature_preview"].as<JsonObjectConst>();
      assert(trial.isNull() == !enabled);
      const auto proposed = trial["percent"][step];
      assert(proposed.isNull() || proposed.is<unsigned>());
      const unsigned demand = proposed.isNull() ? ordinary : proposed.as<unsigned>();
      assert(demand >= ordinary && demand <= ordinary + 5 && demand <= 100);
      if (!ordinary) assert(!demand);
      if (demand > ordinary) ++increased;
      if (!rollback && !trial["rollback_index"].isNull()) rollback = step;
      if (rollback) {
        assert(trial["rollback_index"] == rollback && proposed.isNull());
        assert(trial["reason"] == (dropout ? "input_quality" : "prior_error"));
      }
      if (missing) assert(ordinary == config.fallbackPercent && demand == ordinary && rollback == step);
      // 30 s sample period, first-order fan lag and thermal response.
      // At full demand the fan lowers the unloaded equilibrium by 5 C.
      const double unloaded = step < 60 ? 26 : 28;
      fan += (demand - fan) / 3;
      temperature += (unloaded - temperature - 5 * fan / 100) / 40;
      assert(std::isfinite(temperature));
      peak = std::max(peak, temperature);
      if (step >= 110) tailError = std::max(tailError, fabs(temperature - 25));
    }
    std::cout << "Temperature feedback: preview=" << enabled << " dropout=" << dropout
              << " increased=" << increased << " rollback=" << rollback << " peak=" << peak
              << " final ten max error=" << tailError << std::endl;
    assert((increased > 0) == enabled);
    assert((rollback > 0) == enabled);
    assert(peak <= 25.25 && tailError < 0.15);
  };
  simulate(false, false);
  simulate(true, false);
  simulate(true, true);
  assert(testNvs::data == stored && outputDriverWrites == writes && restMode_isEnabled());
}

static void publishNamedClimate() {
  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
  signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
  signalRegistry_publish(SIGNAL_CLIMATE_CO2_PPM, 535, "SCD41@ch1/0x62");
  signalRegistry_publish(SIGNAL_CLIMATE_PRESSURE_HPA, 900, "BME280@ch2/0x76");
  founderDevices::secondClimateSample = founderDevices::secondCo2Sample = nowMs;
}

static void configureNamedClimate() {
  publishNamedClimate();
  assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Reference",
    "temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch1/0x44"})"));
  assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Measured inputs",
    "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44",
    "comparison_reference_id":1,
    "margin":{"surface_temperature_source":"SHT4x@ch0/0x44","surface_signal":"climate.temperature_c",
              "dew_point_source_id":1,"dew_point_signal":"climate.dew_point_c"},
    "co2_comparison":{"source":"SCD41@ch1/0x62","reference_source":"SCD41@ch2/0x62"},
    "drying_potential":{"pressure_mode":"measured","pressure_source":"BME280@ch2/0x76",
                        "reference_pressure_source":"BME280@ch2/0x76"},
    "leaf_vpd":{"mode":"measured","temperature_source":"SHT4x@ch1/0x44","temperature_signal":"climate.temperature_c"}})"));
  assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"name":"Estimated inputs",
    "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44",
    "comparison_reference_id":1,"drying_potential":{"pressure_mode":"standard"},
    "leaf_vpd":{"mode":"estimated","offset_k":-2}})"));
}

static void checkLedPwm(const char* scenario, const char* snapshot) {
  using namespace testLed;
  const auto advance = [](unsigned ms) {
    nowMs += ms;
    founderApp::loop();
  };
  const auto off = [] {
    for (unsigned port : {0U, 2U}) {
      assert(!founderOutputs::applied(port) && !founderOutputs::ledTarget(port));
      assert(!attached[4 + port / 2] && gpio[4 + port] == LOW && !highWrites[4 + port]);
    }
  };
  if (!strcmp(scenario, "load")) {
    const auto j = statusJson();
    assert(j["equipment"].size() == 2 && j["equipment"][0]["profile"] == "light_pwm_12v");
    assert(j["equipment"][1]["requested_percent"] == 0);
    assert(founderApp::setRest(false));
    advance(5000);
    off();
    assert(!setups);
    return;
  }
  const auto configure = [](const char* output, unsigned voltage, const char* extra = "") {
    std::string body = R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","name":"LED","profile":"light_pwm_12v","output":")";
    body += output;
    body += R"(","voltage":)" + std::to_string(voltage) + extra + "}]}";
    return run(body.c_str());
  };
  assert(!configure("OUT12_1", 12));  // No qualified revision by default.
  founder::LedPwmHz = 1000;  // Synthetic timer input only.
  founder::LedPwmQualifiedMask = 1;
  assert(!configure("OUT12_2", 12));
  founder::LedPwmQualifiedMask = 5;
  assert(!configure("OUT5_1", 5) && !configure("FAN1", 12) && !configure("0_10V_OUT_2", 12));
  assert(!configure("OUT12_1", 5));
  assert(!configure("OUT12_1", 12, R"(,"power_output":"OUT5_1","power_voltage":5)"));
  assert(!configure("OUT12_1", 12, R"(,"mode":"automatic")"));
  assert(!configure("OUT12_2", 12, R"(,"plan":{"enabled":true,"slots":[{"start_minute":1,"end_minute":100,"percent":100}]})"));
  assert(!configure("OUT12_2", 12, R"(},{"id":"dev2","profile":"pump","output":"OUT12_2","name":"Pump","voltage":12)"));
  assert(run(R"({"cmd":"configure_equipment","equipment":[
    {"id":"dev1","profile":"light_pwm_12v","name":"LED A","output":"OUT12_1","voltage":12,"mode":"manual"},
    {"id":"dev2","profile":"light_pwm_12v","name":"LED B","output":"OUT12_2","voltage":12}]})"));
  const auto j = statusJson();
  assert(j["output_capabilities"][0]["led_pwm_12v"] == true && j["output_capabilities"][2]["led_pwm_12v"] == true);
  assert(j["output_capabilities"][1]["led_pwm_12v"].isUnbound());
  const auto set = [](unsigned id, const char* value) {
    std::string body = R"({"cmd":"set_device","id":"dev)" + std::to_string(id) +
        R"(","boot_session_id":")" + founderApp::bootSession() +
        R"(","expected_revision":)" + std::to_string(founderEquipment::localRevision()) +
        R"(,"percent":)" + value + "}";
    return run(body.c_str());
  };
  assert(!set(1, "50") && !founderOutputs::startTest(0, 100, 100));
  assert(founderApp::setRest(false));
  assert(!run(R"({"cmd":"set_device","id":"dev1","percent":50})"));
  assert(!run(R"({"cmd":"set_device","id":"dev1","state":true})"));
  assert(!founderEquipment::setLocalLevel(0, 100) && !founderOutputs::set("OUT12_1", 100));
  assert(!founderOutputs::setDevice(1, 0, 100) && !founderOutputs::pulseDevice(0, 0, 50));
  for (auto value : {"-1", "101", "0.5", "true", "\"50\""}) assert(!set(1, value));
  off();
  if (!strcmp(scenario, "fault")) {
    for (auto fault : {Timer, Attach, Write, Update, Stop}) {
      founderOutputs::preinit();
      founderOutputs::begin();
      founderEquipment::begin();
      assert(founderApp::setRest(false));
      if (fault == Timer || fault == Attach) {
        failure = fault;
        assert(!set(1, "50"));
      } else {
        assert(set(1, "100"));
        failure = fault;
        if (fault == Stop) assert(!set(1, "0"));
        else advance(40);
      }
      failure = None;
      assert(founderOutputs::ledFault(0) && founderApp::hasFault() && !set(1, "50"));
      assert(statusJson()["equipment"][0]["reason"] == "OUTPUT_INIT");
      advance(2000);
      off();
    }
    return;
  }
  for (unsigned id : {1U, 2U}) {
    const unsigned ch = 3 + id, port = (id - 1) * 2;
    assert(set(id, "50"));
    advance(1000);
    assert(duty[ch] == 512 && founderOutputs::applied(port) == 50);
    assert(set(id, "100"));
    advance(1000);
    assert(duty[ch] == 1024 && statusJson()["outputs"][port]["percent"] == 100);
    assert(set(id, "50"));
    advance(200);
    assert(duty[ch] < 1024 && duty[ch] > 512);
    assert(set(id, "0") && !duty[ch]);
    advance(2000);
    off();
  }
  assert(setups == 1);
  const auto startBoth = [&] {
    assert(set(1, "50") && set(2, "100"));
    advance(100);
    assert(duty[4] && duty[4] < 512 && duty[5] && duty[5] < 1024);
  };
  nowMs = UINT32_MAX - 50;
  startBoth();
  assert(founderApp::setRest(true));
  off();
  assert(founderApp::setRest(false));
  advance(2000);
  off();
  startBoth();
  wifiStorageOk = false;
  advance(100);
  assert(!set(2, "100"));
  wifiStorageOk = true;
  advance(2000);
  off();
  startBoth();
  testing = true;
  advance(100);
  testing = false;
  advance(1000);
  off();
  startBoth();
  saveNvs(snapshot);  // Re-open in a fresh process during a fade.
  assert(founderApp::prepareOtaTransfer());
  off();
  assert(!founderApp::setRest(false) && !set(2, "50"));
  advance(2000);
  off();
}

#ifdef GROVA_PAIRED_ACCESS
#include "paired_access_cases.h"
#ifdef __linux__
#include "https_loopback.h"
#endif
#endif

int main(int argc, char** argv) {
  const char* mode = argc > 1 ? argv[1] : "";
  if (!strcmp(mode, "--led-pwm") && !strcmp(argv[2], "load")) {
    founder::LedPwmHz = 1000;
    founder::LedPwmQualifiedMask = 5;
    loadNvs(argv[3]);
  }
  if (!strcmp(mode, "--dashboard-transfer")) {
    assert(argc == 4 || argc == 5);
    founderWeb::begin();
    auto& server = *testWeb::started;
    std::string page;
    const auto fetch = [&](const char* offer) {
      testSocket::sent.clear();
      testSocket::attempts = 0;
      server.requestHeaders["Accept-Encoding"] = offer;
      server.request("/", HTTP_GET);
      assert(server.code == 200 && testSocket::attempts == 0);
      const auto length = std::stoul(server.responseHeaders.at("Content-Length").c_str());
      checkPageProtection(server);
      assert(server.responseHeaders.at("Vary") == "Accept-Encoding");
      assert(server.responseHeaders.at("Content-Type") == "text/html; charset=utf-8");
      for (unsigned i = 0; i < 256; ++i) {
        const auto attempts = testSocket::attempts;
        const auto sent = testSocket::sent.size();
        founderWeb::loop();
        if (testSocket::attempts == attempts) break;
        assert(testSocket::attempts == attempts + 1 && testSocket::sent.size() - sent <= 16 * 1024);
      }
      const auto end = testSocket::sent.find("\r\n\r\n");
      assert(end != std::string::npos);
      page = testSocket::sent.substr(end + 4);
      assert(page.size() == length);
    };
    for (const char* offer : {"", "br", "*", "gzip;q=0", "x-gzip2", "gzip, br;q=0.5"}) {
      fetch(offer);
      assert(!server.responseHeaders.count("Content-Encoding") && page.find("<!doctype html>") != std::string::npos);
    }
    const auto identity = page;
    assert(std::ofstream(argv[2], std::ios::binary).write(page.data(), page.size()));
    for (const char* offer : {"gzip", "br, GZip, deflate"}) {
      fetch(offer);
      assert(server.responseHeaders.at("Content-Encoding") == "gzip" && page.size() < identity.size());
    }
    const auto gzip = page;
    assert(std::ofstream(argv[3], std::ios::binary).write(page.data(), page.size()));
    if (argc == 5) {
      const auto end = testSocket::sent.find("\r\n\r\n");
      assert(end != std::string::npos);
      assert(std::ofstream(argv[4], std::ios::binary).write(testSocket::sent.data(), end + 4));
    }
    testSocket::onSend = [](size_t length) {
      simulatedTimerOffsetUs += 37;
      if (testSocket::attempts % 4 == 1) {
        errno = EAGAIN;
        return -1;
      }
      return int(std::min(length, size_t(4096)));
    };
    fetch("gzip");
    assert(page == gzip);
    fetch("identity");
    assert(page == identity);
    testSocket::onSend = nullptr;
    nowMs = UINT32_MAX - 100;
    const uint32_t started = nowMs;
    server.request("/", HTTP_GET);
    founderWeb::loop();
    server.clientSocket = 2;
    server.requestHeaders["Accept-Encoding"] = "gzip";
    server.request("/", HTTP_GET);
    assert(server.code == 200);
    assert(statusJson()["dashboard_http_timing"]["active"] == 2);
    server.clientSocket = 1;
    server.request("/", HTTP_GET);
    assert(server.code == 503 && server.responseHeaders.at("Retry-After") == "1");
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200);
    testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    // Two alternating sockets, one header step and one step per 16 KiB of payload.
    constexpr size_t chunk = 16 * 1024;
    const size_t rounds = 1 + (gzip.size() + chunk - 1) / chunk;
    for (size_t i = 0; i < 2 * rounds; ++i) {
      const auto before = testSocket::attempts;
      founderWeb::loop();
      assert(testSocket::attempts == before + 1);
    }
    const auto split = testSocket::secondSent.find("\r\n\r\n");
    assert(split != std::string::npos && testSocket::secondSent.substr(split + 4) == gzip);
    nowMs = started + 4999U;
    const auto attempts = testSocket::attempts;
    founderWeb::loop();
    assert(testSocket::attempts == attempts + 1 && uint32_t(nowMs) - started == 4999);
    nowMs = started + 5000U;
    founderWeb::loop();
    assert(testSocket::attempts == attempts + 1);
    testSocket::onSend = [](size_t) { errno = EPIPE; return -1; };
    server.request("/", HTTP_GET);
    assert(server.code == 200);
    founderWeb::loop();
    testSocket::onSend = nullptr;
    fetch("gzip");
    assert(page == gzip);
    // Fragment the header separately from the body. An interrupt must not
    // duplicate its first bytes or advance the payload offset.
    const std::string complete = testSocket::sent;
    testSocket::onSend = [](size_t length) {
      if (testSocket::attempts == 1) return 3;
      if (testSocket::attempts == 2) { errno = EINTR; return -1; }
      return int(length);
    };
    fetch("gzip");
    assert(testSocket::sent == complete);

    // A closed peer after a partial body frees the slot without a retry
    // or a spurious completion. The next client gets a fresh header.
    testSocket::sent.clear();
    testSocket::attempts = 0;
    testSocket::onSend = [](size_t length) {
      if (testSocket::attempts == 1) return int(length);
      return testSocket::attempts == 2 ? 7 : 0;
    };
    server.requestHeaders["Accept-Encoding"] = "gzip";
    server.request("/", HTTP_GET);
    for (unsigned i = 0; i < 4; ++i) founderWeb::loop();
    assert(testSocket::attempts == 3);
    assert(testSocket::sent == complete.substr(0, complete.find("\r\n\r\n") + 4 + 7));
    assert(statusJson()["dashboard_http_timing"]["active"] == 0);
    testSocket::onSend = nullptr;
    fetch("gzip");
    assert(testSocket::sent == complete);
    const auto report = statusJson();
    const auto timing = report["dashboard_http_timing"];
    assert(timing["active"] == 0 && timing["completed"] == 14);
    assert(timing["timeouts"] == 1 && timing["busy"] == 1 && timing["errors"] == 2);
    assert(timing["max_step_us"] == 37 && timing["max_elapsed_ms"] == 5000);
    const auto mqtt = founderApp::status(founderApp::StatusView::Mqtt);
    assert(mqtt.length() && !strstr(mqtt.c_str(), "dashboard_http_timing"));
    setupPortalActive = true;
    server.localAddress = 2;
    server.request("/", HTTP_GET);
    assert(server.code == 200 && server.usedSendP && !server.responseHeaders.count("Content-Encoding"));
    return 0;
  }
  if (!strcmp(mode, "--weekly-temperature-reference")) {
    founderHistory::begin();
    constexpr uint32_t epoch = 1800000017, start = UINT32_MAX - 45000;
    const char* source = "reference-probe";
    const auto read = [&]() {
      String bytes;
      assert(founderHistory::weeklyJson(source, "climate.temperature_c", bytes) == 200);
      JsonDocument report;
      assert(!deserializeJson(report, bytes));
      return report;
    };
    for (unsigned day = 0; day <= 7; ++day) {
      for (unsigned n = 0; n < 60; ++n) {
        const unsigned seconds = day * 86400 + n * 30;
        nowMs = uint32_t(start + seconds * 1000U);
        testEpoch = epoch + seconds + (day == 3 ? 120 : 0);
        const bool valid = n < (day == 1 ? 48U : day == 2 ? 47U : 60U);
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, valid ? float((day + 1) * 10) : NAN, source);
        founderHistory::loop();
        if (n) continue;
        auto report = read();
        const auto ref = report["temperature_reference"];
        assert(ref["days_expected"] == 6 && ref["days_required"] == 3 && ref["samples_required_per_day"] == 48);
        assert(ref["interval_start_epoch_s"] == testEpoch);
        if (day == 4) assert(ref["reason"] == "insufficient_days" && ref["qualified_days"] == 2 && ref["reference_c"].isNull());
        if (day == 5) assert(ref["reason"] == "available" && ref["qualified_days"] == 3 && ref["coverage_score"] == .5 &&
                             fabs(ref["reference_c"].as<double>() - 80.0 / 3) < .00001);
        if (day == 7) assert(ref["qualified_days"] == 4 && ref["reference_c"] == 50);
      }
    }
    clockReady = false;
    assert(read()["temperature_reference"]["reason"] == "clock_unavailable");
    clockReady = true;
    testEpoch += 300;
    assert(read()["temperature_reference"]["reference_c"].isNull());
    founderHistory::begin();
    String bytes;
    assert(founderHistory::weeklyJson(source, "climate.temperature_c", bytes) == 404);
    std::cout << "Weekly temperature reference: coverage threshold, clock jumps, source reset, ring eviction and uptime wrap passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-fragmentation")) {
    // Each allocation is limited by the largest contiguous block. Failure
    // of a larger tier must not prevent a later small allocation.
    testExternalMaxBlock = 256 * 1024;
    founderHistory::begin();
    JsonDocument storage;
    founderHistory::appendStorageFootprint(storage.to<JsonObject>());
    assert(storage["daily_bytes"].as<unsigned>() && storage["sample_ages_bytes"].as<unsigned>());
    assert(storage["weekly_bytes"] == 0 && storage["monthly_bytes"] == 0);
    assert(testExternalBlocks == 2 && testExternalAttempts == 4);
    const auto daily = storage["daily_bytes"].as<unsigned>();
    const auto ages = storage["sample_ages_bytes"].as<unsigned>();
    String json;
    assert(founderHistory::liveJson(json) == 200);
    assert(founderHistory::dailyJson("", "", json) == 200);
    assert(founderHistory::weeklyJson("absent", "climate.temperature_c", json) == 503);
    assert(founderHistory::monthlyJson("absent", "climate.temperature_c", json) == 503);
    testExternalMaxBlock = 320 * 1024;
    founderHistory::begin();
    founderHistory::appendStorageFootprint(storage.to<JsonObject>());
    assert(storage["weekly_bytes"].as<unsigned>() && storage["monthly_bytes"] == 0);
    assert(testExternalBlocks == 3 && testExternalAttempts == 6);
    testExternalMaxBlock = 600 * 1024;
    founderHistory::begin();
    founderHistory::appendStorageFootprint(storage.to<JsonObject>());
    assert(storage["monthly_bytes"].as<unsigned>() && storage["daily_bytes"] == daily &&
           storage["sample_ages_bytes"] == ages);
    assert(testExternalBlocks == 4 && testExternalAttempts == 7);
    founderHistory::begin();
    assert(testExternalBlocks == 4 && testExternalAttempts == 7);
    std::cout << "History contiguous limits: 256, 320 and 600 KiB, tier isolation and reinitialization passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-allocation-failures")) {
    for (unsigned limit = 0; limit <= 4; ++limit) {
      testExternalBlockLimit = limit;
      founderHistory::begin();
      JsonDocument report;
      founderHistory::appendStorageFootprint(report.to<JsonObject>());
      unsigned expectedCount = 0;
      for (const char* key : {"daily_bytes", "weekly_bytes", "monthly_bytes", "sample_ages_bytes"}) {
        assert((report[key].as<unsigned>() > 0) == (expectedCount < limit));
        ++expectedCount;
      }
      assert(testExternalBlocks == limit);
      String body;
      assert(founderHistory::liveJson(body) == 200);
      unsigned tierIndex = 0;
      for (auto json : {founderHistory::dailyJson, founderHistory::weeklyJson, founderHistory::monthlyJson}) {
        const bool available = limit > tierIndex++;
        assert(json("", "", body) == 200);
        JsonDocument catalog;
        assert(!deserializeJson(catalog, body) && catalog["available"] == available);
        assert(json("missing", "climate.temperature_c", body) == (available ? 404 : 503));
      }
      founderHistory::begin();
      assert(testExternalBlocks == limit);
    }
    std::cout << "History allocation: live RAM and each available tier survive simulated PSRAM exhaustion\n";
    return 0;
  }
  const auto ventSensor =
      R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Vent","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})";
  const bool registryIntent = !strcmp(mode, "--bound-sensor-repair-intent");
  const bool registryPauseFault = !strcmp(mode, "--bound-sensor-repair-pause");
  const bool registryRepair = registryPauseFault || registryIntent || !strcmp(mode, "--bound-sensor-repair-rest");
  const bool sensorSave = !strcmp(mode, "--bound-sensor-save");
  const bool failRevocationIntent = !strcmp(mode, "--bound-sensor-fail-intent");
  const bool failRevocationRest = !strcmp(mode, "--bound-sensor-fail-rest");
  const bool revocationFault = failRevocationIntent || failRevocationRest;
  const bool revokedBoot = !strcmp(mode, "--bound-sensor-revoked");
  const bool sensorChanged = revocationFault || !strcmp(mode, "--bound-sensor-changed");
  const bool sensorLegacy = !strcmp(mode, "--bound-sensor-legacy");
  const bool restoreCut = !strcmp(mode, "--bound-sensor-restore");
  const bool restoreBoot = !strcmp(mode, "--bound-sensor-restored");
  const bool scopeProbe = !strcmp(mode, "--bound-sensor-probe");
  const bool sensorLoad = scopeProbe || restoreCut || restoreBoot || registryRepair || revokedBoot || sensorChanged || sensorLegacy || !strcmp(mode, "--bound-sensor-load");
  const bool changedZone = !strcmp(mode, "--plan-changed-zone-load");
  const bool legacyTimezone = !strcmp(mode, "--plan-legacy-timezone-load");
  const bool legacyFingerprint = !strcmp(mode, "--plan-legacy-fingerprint-load");
  const bool presenceTest = !strcmp(mode, "--journal-presence");
  const bool eventJournal = !strcmp(mode, "--event-journal-load");
  const bool invalidJournal = !strcmp(mode, "--plan-invalid-journal");
  const bool reversedTime = !strcmp(mode, "--auto-budget-reversed-time");
  const bool missingCooldown = reversedTime || !strcmp(mode, "--auto-budget-missing-time");
  const bool startedControl = !strcmp(mode, "--auto-budget-started");
  const bool delayedClock = startedControl || !strcmp(mode, "--auto-budget-delayed-clock");
  const bool sensorBudgetBoot = missingCooldown || delayedClock || !strcmp(mode, "--auto-budget-load");
  const bool historySave = !strcmp(mode, "--budget-history-save");
  const bool historyLoad = !strcmp(mode, "--budget-history-load");
  const bool manualBudgetBoot = !strcmp(mode, "--manual-budget-load");
  const bool planBudgetBoot = !strcmp(mode, "--plan-budget-load");
  const bool budgetIntent = !strcmp(mode, "--plan-budget-repair-intent");
  const bool budgetRepair = budgetIntent || !strcmp(mode, "--plan-budget-repair-rest");
  const bool writeClock = !strcmp(mode, "--plan-manual-rtc");
  const bool pendingClock = writeClock || !strcmp(mode, "--plan-manual-clock");
  const bool brownoutBoth = !strcmp(mode, "--plan-brownout-both");
  const bool brownoutProbe = brownoutBoth || !strcmp(mode, "--plan-brownout-probe");
  const bool brownoutRead = brownoutProbe || !strcmp(mode, "--plan-brownout-read");
  const bool watchdogStorage = !strcmp(mode, "--plan-watchdog-storage");
  const bool pendingOtaRead = !strcmp(mode, "--plan-ota-rest-read");
  const bool storageBoot = !strcmp(mode, "--storage-boot");
  const bool storageRecovered = !strcmp(mode, "--storage-recovered");
  const unsigned missingStores = storageBoot ? std::stoul(argv[3]) : 0;
  const bool blockedRest = brownoutRead || watchdogStorage || pendingOtaRead;
  const bool pendingSettings = !strcmp(mode, "--plan-paused-settings");
  const bool pendingInputs = !strcmp(mode, "--plan-mqtt-input-restore");
  const bool fanRepair = !strcmp(mode, "--plan-fan-repair");
  if (fanRepair) policyHealthy[1] = false;
  const bool setupPause = !strcmp(mode, "--plan-setup-pause");
  const bool rtcRepairFault = !strcmp(mode, "--plan-rtc-repair-fault");
  const bool rtcRepair = rtcRepairFault || !strcmp(mode, "--plan-rtc-repair");
  if (rtcRepair) timeStorageOk = false;
  const bool interruptedSave = !strcmp(mode, "--plan-interrupted-load");
  const bool bothProbes = !strcmp(mode, "--plan-repair-both-probes");
  const bool intentProbe = !strcmp(mode, "--plan-repair-intent-probe");
  const bool restProbe = bothProbes || !strcmp(mode, "--plan-repair-rest-probe");
  const bool unreadableIntent = intentProbe || !strcmp(mode, "--plan-repair-intent-read");
  const bool unreadableRest = !strcmp(mode, "--plan-repair-rest-read");
  const bool unreadableGate = unreadableIntent || unreadableRest || restProbe;
  const bool legacyRepair = !strcmp(mode, "--plan-repair-legacy");
  const bool missingConfig = legacyRepair || !strcmp(mode, "--plan-repair-missing");
  const bool repairWriteFault = !strcmp(mode, "--plan-repair-write-fault");
  const bool damagedMapping = !strcmp(mode, "--plan-repair-mapping");
  const bool repairConfig = damagedMapping || unreadableGate || missingConfig || repairWriteFault ||
                            !strcmp(mode, "--plan-repair-config");
  const bool movedPump = !strcmp(mode, "--plan-remapped-load");
  const bool activeCut = !strcmp(mode, "--plan-active-cut-load");
  const bool pausedCut = activeCut || !strcmp(mode, "--plan-cut-load");
  const bool completedSave = !strcmp(mode, "--plan-completed-load");
  const bool baselineLoad = !strcmp(mode, "--plan-baseline-load");
  const bool changedPlan = !strcmp(mode, "--plan-changed-content-load");
  const bool truncatedIntent = !strcmp(mode, "--plan-truncated-intent-load");
  const bool flippedIntent = !strcmp(mode, "--plan-flipped-intent-load");
  const bool legacyRevision = !strcmp(mode, "--plan-legacy-revision-load");
  const bool otaBootTest = strncmp(mode, "--ota-boot-", 11) == 0;
  const bool otaReturnTest = !strcmp(mode, "--ota-return");
  if (otaReturnTest) {
    assert(argc == 4);
    loadNvs(argv[2]);
    runningState = ESP_OTA_IMG_VALID;
    runningStateResult = ESP_OK;
    otherPartition = &fakeOta1;
    if (!strcmp(argv[3], "reverse")) std::swap(runningPartition, otherPartition);
    otherImageByte = 0x72;
  }
  if (!strcmp(mode, "--history-retention-load") || !strcmp(mode, "--phase-load") ||
      !strcmp(mode, "--usage-meter-load") || !strcmp(mode, "--zone-load") ||
      !strcmp(mode, "--auto-remap-load") || !strcmp(mode, "--auto-reuse-load")) {
    assert(argc == 3);
    loadNvs(argv[2]);
  }
  if (!strcmp(mode, "--auto-reuse-damaged")) {
    assert(argc == 4);
    loadNvs(argv[2]);
    auto& data = testNvs::data.at("founder-devices/plan-ledger");
    constexpr size_t prefix = 6 + 5 * 17 + 1;
    uint32_t words[prefix + 7];
    assert(data.size() == sizeof(words));
    memcpy(words, data.data(), sizeof(words));
    assert(words[0] == 3 && words[prefix + 2] && words[prefix + 3]);
    const std::string fault = argv[3];
    if (fault == "checksum") data.back() ^= 1;
    else if (fault == "truncated") data.resize(prefix * sizeof(uint32_t));
    else {
      assert(fault == "token" || fault == "time");
      words[prefix + (fault == "token" ? 2 : 3)] = 0;
      words[prefix + 6] = founderStorage::bytesChecksum(words, sizeof(words) - sizeof(uint32_t));
      memcpy(data.data(), words, sizeof(words));
    }
  }
  if (argc > 2 &&
      (!strcmp(argv[1], "--reboot-load") || !strcmp(argv[1], "--plan-load") ||
       !strcmp(argv[1], "--plan-paused-load") || !strcmp(argv[1], "--plan-no-intent-load") ||
       !strcmp(mode, "--plan-revision-load") || !strcmp(mode, "--plan-torn-revision-load") ||
       historyLoad || eventJournal || presenceTest || invalidJournal || sensorBudgetBoot || manualBudgetBoot || planBudgetBoot ||
       sensorLoad || repairConfig || pendingClock || pendingSettings || pendingInputs || storageBoot || storageRecovered || blockedRest ||
       movedPump || budgetRepair || fanRepair || setupPause || rtcRepair || interruptedSave || pausedCut || completedSave ||
       baselineLoad || changedPlan || changedZone || legacyTimezone || legacyFingerprint || truncatedIntent || flippedIntent || legacyRevision || !strcmp(mode, "--plan-calendar-restart-load") ||
       !strcmp(mode, "--plan-legacy-intent-load") || !strcmp(argv[1], "--plan-corrupt-intent-load") ||
       !strcmp(argv[1], "--plan-release-fail-load") || !strcmp(argv[1], "--plan-history-load") ||
       !strcmp(argv[1], "--plan-reserved-load") || !strcmp(argv[1], "--fan-load") ||
       !strcmp(mode, "--reset-series-load") || !strcmp(mode, "--auto-reset-load") || !strcmp(argv[1], "--auto-load") || !strcmp(argv[1], "--backup-load"))) {
    loadNvs(argv[2]);
    if (scopeProbe) testNvs::missKeyOnce = !strcmp(argv[3], "configuration")
        ? "founder-devices/configuration" : "founder-app/virtual-sensors";
    if (historyLoad) {
      const std::string fault = argv[3];
      const std::string marker = "founder-devices/budget-used";
      assert(testNvs::data.at(marker).size() == 8);
      if (fault == "probe") testNvs::missKeyOnce = "founder-devices/pump-budget";
      else if (fault == "missing") testNvs::data.erase("founder-devices/pump-budget");
      else if (fault == "marker-read") testNvs::failReadKey = marker;
      else if (fault == "marker-probe") testNvs::missKeyOnce = marker;
      else if (fault == "legacy" || fault == "save" || fault == "ack") {
        testNvs::data.erase(marker);
        if (fault == "save") testNvs::failKey = marker;
        if (fault == "ack") testNvs::failCommitKey = marker;
      } else if (fault != "intact") {
        testNvs::data.at(marker).at(std::stoul(fault)) ^= 1;
      }
    }
    if ((pausedCut || blockedRest) && argc == 5) {
      auto& gate = testNvs::data.at("vgrow-rest/enabled");
      assert(gate.size() == 1 && gate[0] <= 1);
      const bool close = !strcmp(argv[4], "close-rest");
      assert((close || !strcmp(argv[4], "open-rest")) && gate[0] == (close ? 0 : 1));
      gate[0] = close ? 1 : 0;
    }
  }
  const bool manualPresenceTest = presenceTest && !strcmp(argv[3], "manual");
  const std::string journalKey = manualPresenceTest ? "founder-devices/events" : "founder-devices/plan-ledger";
  const std::string presenceKey = manualPresenceTest ? "founder-devices/events-used" : "founder-devices/plan-used";
  std::vector<uint8_t> markerBefore;
  if (presenceTest) {
    assert(argc == 5 && (manualPresenceTest || !strcmp(argv[3], "scheduled")));
    assert(testNvs::data.at(presenceKey).size() == 8 && testNvs::data.count(journalKey));
    const std::string fault = argv[4];
    if (fault == "missing") testNvs::data.erase(journalKey);
    else if (fault == "probe") testNvs::missKeyOnce = presenceKey;
    else if (fault == "read") testNvs::failReadKey = presenceKey;
    else if (fault == "short") testNvs::data.at(presenceKey).pop_back();
    else if (fault == "legacy" || fault == "failed-save" || fault == "unconfirmed") {
      testNvs::data.erase(presenceKey);
      if (fault == "failed-save") testNvs::failKey = presenceKey;
      if (fault == "unconfirmed") testNvs::failCommitKey = presenceKey;
    } else {
      testNvs::data.at(presenceKey).at(std::stoul(fault)) ^= 1;
    }
    if (testNvs::data.count(presenceKey)) markerBefore = testNvs::data.at(presenceKey);
  }
  std::vector<uint8_t> savedEvents;
  if (eventJournal) {
    assert(argc == 4);
    auto& bytes = testNvs::data.at("founder-devices/events");
    // Schema 1 stores a two-word header and 16 pairs of 48-byte ID and slot.
    constexpr size_t first = 8, stride = 49, last = first + 16 * stride;
    assert(bytes.size() == last + sizeof(uint32_t));
    const std::string fault = argv[3];
    if (fault == "probe") {
      testNvs::missKeyOnce = "founder-devices/events";
    } else if (fault != "wrapped") {
      assert(bytes[4] == 2 && bytes[first] == 'a' && bytes[first + stride] == 'b');
      if (fault == "cursor") bytes[4] = 0;
      else if (fault == "gap") memset(bytes.data() + first, 0, stride);
      else if (fault == "shortened") bytes[first + 1] = 0;
      else if (fault == "control") bytes[first] = 1;
      else if (fault == "duplicate" || fault == "other-slot") {
        memcpy(bytes.data() + first + stride, bytes.data() + first, stride);
        if (fault == "other-slot") bytes[first + stride + 48] = 1;
      } else {
        assert(fault == "partial");
      }
      const auto checksum = founderStorage::bytesChecksum(bytes.data(), last);
      memcpy(bytes.data() + last, &checksum, sizeof(checksum));
    }
    savedEvents = bytes;
  }
  std::vector<uint8_t> damagedJournal;
  if (missingCooldown) {
    auto& bytes = testNvs::data.at("founder-devices/plan-ledger");
    constexpr size_t first = 6, checksum = first + 5 * 17;
    uint32_t words[checksum + 1];
    assert(bytes.size() == sizeof(words));
    memcpy(words, bytes.data(), sizeof(words));
    assert(words[0] == 2 && words[first + 5] == testEpoch);
    if (reversedTime) {
      assert(words[first + 1] == 2 && words[first + 4] == testEpoch);
      --words[first + 5];  // End of cooldown accounting now precedes command start.
    } else {
      assert(words[first + 1] == 1);
      words[first + 5] = 0;
    }
    words[checksum] = founderStorage::bytesChecksum(words, checksum * sizeof(uint32_t));
    memcpy(bytes.data(), words, sizeof(words));
    damagedJournal = bytes;
  }
  if (missingCooldown || delayedClock) clockReady = false;  // No replacement timestamp during boot recovery.
  if (invalidJournal) {
    assert(argc == 4);
    auto& bytes = testNvs::data.at("founder-devices/plan-ledger");
    const std::string fault = argv[3];
    if (fault == "probe") {
      testNvs::missKeyOnce = "founder-devices/plan-ledger";
    } else if (fault == "legacy-day") {
      uint32_t legacy[] = {1, 0, founderSchedule::token(2025365, 480), 0, 0, 0, 0};
      legacy[6] = founderStorage::bytesChecksum(legacy, 6 * sizeof(uint32_t));
      bytes.resize(sizeof(legacy));
      memcpy(bytes.data(), legacy, sizeof(legacy));
    } else {
      // Schema 2: five tokens followed by five 68-byte run records and the checksum.
      constexpr size_t token = 2, record = 6 + 17;  // Pump in the second equipment slot.
      constexpr size_t checksum = 6 + 5 * 17;
      uint32_t words[checksum + 1];
      assert(bytes.size() == sizeof(words));
      memcpy(words, bytes.data(), sizeof(words));
      assert(words[0] == 2 && words[token] == founderSchedule::token(getDateKey(), 480));
      assert(words[record] == words[token] && words[record + 1] == 2 && words[record + 2] == 500);
      if (fault == "empty-with-run") {
        // Erased state and both tokens, but the stored command still describes a run.
        words[token] = words[record] = words[record + 1] = 0;
      } else if (fault == "empty-with-time") {
        const auto time = words[record + 5];
        memset(words + record, 0, 17 * sizeof(uint32_t));
        words[token] = 0;
        words[record + 5] = time;
      } else if (fault == "legacy-with-run") {
        words[record + 1] = 7;  // A migrated v1 token has no run details.
      } else if (fault == "zero-token") words[token] = words[record] = 0;
      else if (fault == "bad-day") words[token] = words[record] = founderSchedule::token(2025365, 480);
      else if (fault == "bad-century") words[token] = words[record] = founderSchedule::token(2100365, 480);
      else if (fault == "zero-duration") words[record + 2] = 0;
      else if (fault == "missing-start") words[record + 4] = 0;
      else if (fault == "analog-port") words[record + 6] = 3;
      else if (fault == "started-elapsed") words[record + 3] = 1;
      else if (fault == "unknown-elapsed") {
        words[record + 1] = 4;
        words[record + 3] = 1;
      } else if (fault == "interrupted-no-start") {
        words[record + 1] = 8;
        words[record + 4] = 0;
      } else if (fault == "reserved-start") words[record + 1] = 1;
      else if (fault == "failed-start") words[record + 1] = 5;
      else if (fault == "skipped-start") words[record + 1] = 6;
      else assert(false);
      words[checksum] = founderStorage::bytesChecksum(words, checksum * sizeof(uint32_t));
      memcpy(bytes.data(), words, sizeof(words));
    }
    damagedJournal = bytes;
  }
  if (budgetRepair) {
    testNvs::data["founder-devices/pump-budget"] = {1, 2, 3};
    testNvs::failReadKey = budgetIntent ? "founder-app/operation" : "vgrow-rest/enabled";
  }
  if (intentProbe || restProbe) testNvs::missKeyOnce = intentProbe ? "founder-app/operation" : "vgrow-rest/enabled";
  else if (unreadableGate) testNvs::failReadKey = unreadableIntent ? "founder-app/operation" : "vgrow-rest/enabled";
  if (missingConfig) testNvs::data.erase("founder-devices/configuration");
  else if (damagedMapping) {
    auto& bytes = testNvs::data.at("founder-devices/configuration");
    std::string record(bytes.begin(), bytes.end());
    const auto index = record.find("OUT12_1");
    assert(index != std::string::npos);
    record[index + 6] = '2';
    JsonDocument valid;
    assert(!deserializeJson(valid, record) && valid["equipment"][0]["output"] == "OUT12_2");
    bytes.assign(record.begin(), record.end());
  } else if (repairConfig) testNvs::data.at("founder-devices/configuration").pop_back();
  std::vector<uint8_t> originalRegistry;
  if (registryRepair) {
    originalRegistry = testNvs::data.at("founder-app/virtual-sensors");
    testNvs::data.erase("founder-app/virtual-sensors");
    if (!registryPauseFault) testNvs::failReadKey = registryIntent ? "founder-app/operation" : "vgrow-rest/enabled";
  }
  if (sensorChanged) {
    auto& blob = testNvs::data.at("founder-app/virtual-sensors");
    if (revocationFault) originalRegistry = blob;
    const std::string before = "SHT4x@ch0/0x44";
    const auto field = std::search(blob.begin(), blob.end(), before.begin(), before.end());
    assert(field != blob.end());
    field[8] = '1';  // Change only the temperature input, retaining source identity and revision.
  }
  if (sensorLegacy) {
    auto& intent = testNvs::data.at("founder-app/operation");
    const uint32_t marker[] = {0x47525633U, ~0x47525633U};
    intent.resize(8 * sizeof(uint32_t));
    memcpy(intent.data(), marker, sizeof(marker));
  }
  if (changedZone) testTimezoneIndex = 1;
  std::vector<uint8_t> baselineBytes;
  if (baselineLoad) {
    assert(argc == 5);
    auto& bytes = testNvs::data.at("founder-devices/configuration");
    JsonDocument stored;
    assert(!deserializeJson(stored, bytes.data(), bytes.size()));
    // For invalid baselines also exercise semantic checks on the legacy format.
    assert(stored["_fnv1"].is<const char*>());
    if (strcmp(argv[3], "intact")) stored.remove("_fnv1");
    auto plan = stored["equipment"][1]["plan"];
    assert(plan["since_token"] == founderSchedule::token(getDateKey(), 490));
    if (!strcmp(argv[3], "zero")) plan["since_token"] = 0;
    else if (!strcmp(argv[3], "bad-day")) plan["since_token"] = founderSchedule::token(2025365, 480);
    else assert(!strcmp(argv[3], "intact"));
    std::string encoded;
    serializeJson(stored, encoded);
    bytes.assign(encoded.begin(), encoded.end());
    baselineBytes = bytes;
  }
  if (changedPlan) {
    auto& bytes = testNvs::data.at("founder-devices/configuration");
    JsonDocument stored;
    assert(!deserializeJson(stored, bytes.data(), bytes.size()));
    // Keep exercising release fingerprint mismatch on a valid legacy record.
    stored.remove("_fnv1");
    auto slot = stored["equipment"][0]["plan"]["slots"][0];
    assert(slot["end_minute"] == 540);
    slot["end_minute"] = 541;
    std::string replaced;
    serializeJson(stored, replaced);
    bytes.assign(replaced.begin(), replaced.end());
  }
  if (!strcmp(mode, "--plan-revision-load") || !strcmp(mode, "--plan-torn-revision-load") ||
      legacyRepair || truncatedIntent || flippedIntent || legacyRevision || legacyTimezone || legacyFingerprint || !strcmp(mode, "--plan-legacy-intent-load")) {
    auto& intent = testNvs::data.at("founder-app/operation");
    assert(intent.size() == 10 * sizeof(uint32_t));
    if (legacyTimezone) {
      const uint32_t marker[] = {0x47525633U, ~0x47525633U};
      memcpy(intent.data(), marker, sizeof(marker));
      intent.resize(8 * sizeof(uint32_t));
    } else if (legacyFingerprint) {
      const uint32_t oldMarker[] = {0x47525632U, ~0x47525632U};
      memcpy(intent.data(), oldMarker, sizeof(oldMarker));
      intent.resize(6 * sizeof(uint32_t));
    } else if (legacyRepair || legacyRevision || !strcmp(mode, "--plan-legacy-intent-load")) {
      const uint32_t legacy[] = {0x47525631U, ~0x47525631U};
      memcpy(intent.data(), legacy, sizeof(legacy));
      intent.resize((legacyRevision ? 4 : 2) * sizeof(uint32_t));
    } else if (truncatedIntent) {
      assert(argc == 4);
      intent.resize(std::stoul(argv[3]));
    } else if (flippedIntent) {
      assert(argc == 4);
      intent.at(std::stoul(argv[3])) ^= 1;
    } else {
      intent[8] ^= 1;
      if (!strcmp(mode, "--plan-revision-load")) intent[12] ^= 1;
    }
  }
  if (argc > 1 && !strcmp(argv[1], "--plan-no-intent-load")) {
    testNvs::data.erase("founder-app/operation");
  }
  if (argc > 1 && !strcmp(argv[1], "--plan-corrupt-intent-load")) {
    testNvs::data["founder-app/operation"] = {1, 2, 3};
  }
  if (argc > 1 && !strcmp(argv[1], "--storage-failure")) {
    testNvs::failBegin = "founder-devices";
  }
  if (argc > 1 && !strcmp(argv[1], "--empty-config")) {
    testNvs::data["founder-devices/configuration"] = {};
  }
  if (argc > 1 && !strcmp(argv[1], "--empty-ledger")) {
    testNvs::data["founder-devices/events"] = {};
  }
  const bool concurrentFaults = !strcmp(mode, "--concurrent-faults");
  if (concurrentFaults || !strcmp(mode, "--driver-failure")) {
    failOutputInit = true;
  }
  if (concurrentFaults || !strcmp(mode, "--app-storage-failure")) {
    testNvs::failBegin = "founder-app";
  }
  const bool optionalStartup = !strcmp(mode, "--optional-startup");
  if (optionalStartup) {
    oledPresent = clockReady = false;
    testNvs::data["founder-app/climate-inputs"] = {1, 0, 0};
    const uint32_t invalidTargets[] = {1, 0x7fc00000, 0x42820000};
    const auto* bytes = reinterpret_cast<const uint8_t*>(invalidTargets);
    testNvs::data["founder-app/targets"].assign(bytes, bytes + sizeof(invalidTargets));
  }
  if (otaBootTest) {
    assert(argc == 3 || argc == 4);
    loadNvs(argv[2]);  // Existing equipment and a durable release.
    runningPartition = &fakeOta1;
    runningState = ESP_OTA_IMG_PENDING_VERIFY;
    runningStateResult = ESP_OK;
    clockReady = false;
    if (!strcmp(mode, "--ota-boot-settings")) testNvs::failBegin = "founder-devices";
    if (!strcmp(mode, "--ota-boot-driver")) failOutputInit = true;
    if (!strcmp(mode, "--ota-boot-image-read")) imageResult = ESP_ERR_NOT_SUPPORTED;
    if (!strcmp(mode, "--ota-boot-image-empty")) imageByte = 0;
    if (!strcmp(mode, "--ota-boot-rest")) testNvs::failKey = "vgrow-rest/enabled";
    if (!strcmp(mode, "--ota-boot-confirm")) confirmResult = ESP_ERR_NOT_SUPPORTED;
    if (!strcmp(mode, "--ota-boot-still-pending")) confirmedState = ESP_OTA_IMG_PENDING_VERIFY;
    if (!strcmp(mode, "--ota-boot-unrecorded")) confirmationReadResult = ESP_ERR_NOT_FOUND;
    if (!strcmp(mode, "--ota-boot-readback")) confirmationReadResult = ESP_ERR_NOT_SUPPORTED;
    if (!strcmp(mode, "--ota-boot-state")) runningStateResult = ESP_ERR_NOT_SUPPORTED;
    if (!strcmp(mode, "--ota-boot-missing")) runningPartition = nullptr;
    if (!strcmp(mode, "--ota-boot-factory")) runningPartition = &fakeFactoryApp;
    if (!strcmp(mode, "--ota-boot-misaligned")) runningPartition = &fakeMisaligned;
    if (!strcmp(mode, "--ota-boot-new")) runningState = ESP_OTA_IMG_NEW;
    if (!strcmp(mode, "--ota-boot-invalid")) runningState = ESP_OTA_IMG_INVALID;
    if (!strcmp(mode, "--ota-boot-aborted")) runningState = ESP_OTA_IMG_ABORTED;
    if (!strcmp(mode, "--ota-boot-unknown")) runningState = static_cast<esp_ota_img_states_t>(42);
  }
  for (const char* reason : {"PANIC", "BROWNOUT", "INTERRUPT_WATCHDOG", "TASK_WATCHDOG", "WATCHDOG",
                             "UNKNOWN", "", "NEW_RESET_CAUSE"}) {
    assert(!founderEvents::resetAllowsScheduleResume(reason));
  }
  assert(!founderEvents::resetAllowsScheduleResume(nullptr));
  assert(founderEvents::resetAllowsScheduleResume("POWER_ON"));
  assert(founderEvents::resetAllowsScheduleResume("SOFTWARE"));
  assert(founderEvents::resetAllowsScheduleResume("EXTERNAL"));
  assert(founderEvents::resetAllowsScheduleResume("DEEP_SLEEP"));
  assert(founderEvents::resetAllowsScheduleResume("SDIO"));
  uint8_t originalRest = 0;
  if (blockedRest) {
    assert(argc == 4 || argc == 5);
    const auto& gate = testNvs::data.at("vgrow-rest/enabled");
    assert(gate.size() == 1 && gate[0] <= 1);
    originalRest = gate[0];
    if (brownoutProbe) testNvs::missKeyOnce = "vgrow-rest/enabled";
    else if (watchdogStorage) testNvs::failBegin = "vgrow-rest";
    else testNvs::failReadKey = "vgrow-rest/enabled";
    if (pendingOtaRead) {
      runningPartition = &fakeOta1;
      runningState = ESP_OTA_IMG_PENDING_VERIFY;
      runningStateResult = ESP_OK;
    }
  }
  if (storageRecovered && argc == 5) {
    auto& value = testNvs::data.at("founder-app/resume-block");
    assert(value.size() == 8);
    const std::string fault = argv[4];
    if (fault == "probe") testNvs::missKeyOnce = "founder-app/resume-block";
    else if (fault == "read") testNvs::failReadKey = "founder-app/resume-block";
    else if (fault == "short") value.pop_back();
    else value.at(std::stoul(fault)) ^= 1;
  }
  if (storageBoot) {
    assert(argc == 5 && missingStores && missingStores < 64);
    if (missingStores & 1) testNvs::failReadKey = "vgrow-rest/enabled";
    if (missingStores & 4) testNvs::failBegin = "founder-devices";
    timeStorageOk = !(missingStores & 8);
    policyHealthy[1] = !(missingStores & 16);
    wifiStorageOk = !(missingStores & 32);
  }
  founderApp::bootSafetyBegin(brownoutRead ? "BROWNOUT" : watchdogStorage ? "TASK_WATCHDOG" : "POWER_ON");
  if (missingStores & 2) testNvs::failReadKey = "founder-app/operation";
  if (bothProbes || brownoutBoth) {
    assert(testNvs::missKeyOnce.empty());
    testNvs::missKeyOnce = "founder-app/operation";
  }
  founderApp::settingsBegin();
  founderOutputs::begin();
  founderEquipment::begin();
  signalRegistry_begin();
#ifdef GROVA_PAIRED_ACCESS
#ifdef __linux__
  if (!strcmp(mode, "--paired-browser")) return runPairedBrowser();
#endif
  if (!strcmp(mode, "--paired-access")) {
    assert(argc == 4);
    founderApp::finishBootAcceptance();
    checkPairedAccess(argv[2], argv[3]);
    return 0;
  }
#endif
  if (otaReturnTest) {
    const std::string fault = argv[3];
    founderApp::finishBootAcceptance();
    assert(!founderApp::hasFault() && founderApp::prepareOtaTransfer());
    const auto paused = testNvs::data;
    const auto boot = [](const char* reason) {
      founderApp::bootSafetyBegin(reason);
      founderApp::settingsBegin();
      founderOutputs::begin();
      founderEquipment::begin();
    };
    if (fault == "record") {
      founderOta::RecoveryPair entry{}, received{};
      founderOta::RetainedRecovery retained{};
      retained.save(entry, founderOta::Staged);
      assert(retained.take(received, "SOFTWARE"));
      assert(!retained.take(received, "SOFTWARE"));
      for (auto& byte : retained.data) {
        retained.save(entry, founderOta::Staged);
        byte ^= 1;
        assert(!retained.take(received, "SOFTWARE"));
      }
      entry.publisher[0] = 'a';
      retained.save(entry, founderOta::Staged);
      assert(!retained.take(received, "SOFTWARE"));
      return 0;
    }
    bootPartition = otherPartition;
    otherState = ESP_OTA_IMG_NEW;
    if (fault == "unverified-source") runningState = ESP_OTA_IMG_UNDEFINED;
    if (fault == "unselected") bootPartition = runningPartition;
    if (fault == "same-image") otherImageByte = imageByte;
    if (fault == "not-new") otherState = ESP_OTA_IMG_VALID;
    if (fault == "preflight-empty") otherImageByte = 0;
    founderApp::rememberOtaTransfer();
    assert(testNvs::data == paused);
    if (fault == "aborted" || fault == "wrong-state") {
      // The bootloader returned before the candidate reached setup().
      bootPartition = runningPartition;
      otherState = fault == "aborted" ? ESP_OTA_IMG_ABORTED : ESP_OTA_IMG_NEW;
      boot("SOFTWARE");
      founderApp::finishBootAcceptance();
      assert(!rollbackCalls && restMode_isEnabled() && testNvs::data == paused);
      const bool verified = fault == "aborted";
      assert(statusJson()["ota_rollback"] == (verified ? "returned" : "unavailable"));
      assert(founderApp::setRest(false) == verified);
      return 0;
    }
    // Simulate the SDK selecting the completed application on a warm restart.
    std::swap(runningPartition, otherPartition);
    std::swap(imageByte, otherImageByte);
    bootPartition = runningPartition;
    otherState = ESP_OTA_IMG_VALID;
    runningState = ESP_OTA_IMG_PENDING_VERIFY;
    if (fault == "preflight-empty") imageByte = 0x72;
    if (fault == "candidate-changed") ++imageByte;
    if (fault == "source-changed") ++otherImageByte;
    if (fault == "source-empty") otherImageByte = 0;
    if (fault == "source-read") otherImageResult = ESP_ERR_NOT_SUPPORTED;
    if (fault == "source-invalid") otherState = ESP_OTA_IMG_INVALID;
    if (fault == "missing") otherPartition = nullptr;
    auto overlap = fakeOta0;
    overlap.size += 4096;
    if (fault == "overlap") otherPartition = &overlap;
    if (fault == "wrong-boot") bootPartition = otherPartition;
    if (fault == "extra-slot") slotCount = 3;
    if (fault == "no-state") runningStateResult = ESP_ERR_NOT_FOUND;
    if (fault == "sdk-refused") canRollback = false;
    if (fault == "sdk-returned") failRollback = true;
    if (fault == "lost-pause") testNvs::failReadKey = "vgrow-rest/enabled";
    if (fault == "settings") testNvs::failBegin = "founder-devices";
    if (fault == "confirm") confirmResult = ESP_ERR_NOT_SUPPORTED;
    if (fault == "uncertain") confirmationReadResult = ESP_ERR_NOT_SUPPORTED;
    failOutputInit = fault != "accepted" && fault != "confirm" && fault != "uncertain" && fault != "settings";
    boot(fault == "power" ? "POWER_ON" : "SOFTWARE");
    bool restarted = false;
    try {
      founderApp::finishBootAcceptance();
    } catch (const SimulatedRollback&) {
      restarted = true;
    }
    if (fault == "accepted") {
      assert(!restarted && !rollbackCalls && confirmCalls == 1);
      assert(!founderApp::bootAcceptanceBlocksOperation() && restMode_isEnabled());
      assert(statusJson()["ota_rollback"].isUnbound());
      return 0;
    }
    assert(founderOutputs::inhibited() && restMode_isEnabled() && !founderApp::setRest(false));
    for (unsigned i = 0; i < 5; ++i) assert(!founderOutputs::applied(i));
    assert(!fanUnderTest);
    const bool expected = fault == "driver" || fault == "reverse" || fault == "settings" ||
                          fault == "confirm" || fault == "bad-return";
    assert(restarted == expected);
    founderApp::finishBootAcceptance();
    assert(rollbackCalls == unsigned(expected || failRollback));
    if (!expected) {
      const auto report = statusJson();
      assert(report["ota_rollback"] == (failRollback ? "request_failed" : "unavailable"));
      assert(report["warning"] == "OTA_BOOT");
      assert(!founderApp::prepareOtaTransfer());
      return 0;
    }
    assert(testNvs::data == paused);
    std::swap(runningPartition, otherPartition);
    std::swap(imageByte, otherImageByte);
    bootPartition = runningPartition;
    runningState = ESP_OTA_IMG_VALID;
    otherState = ESP_OTA_IMG_INVALID;
    failOutputInit = false;
    testNvs::failBegin.clear();
    if (fault == "bad-return") ++imageByte;
    boot("SOFTWARE");
    founderApp::finishBootAcceptance();
    const auto restored = statusJson();
    assert(restMode_isEnabled() && !restored["schedule_run_enabled"].as<bool>());
    assert(!restored["schedule_resume_pending"].as<bool>());
    assert(rollbackCalls == 1 && testNvs::data == paused);
    if (fault == "bad-return") {
      assert(restored["ota_rollback"] == "unavailable");
      assert(founderOutputs::inhibited() && !founderApp::setRest(false));
    } else {
      assert(restored["firmware_ota"]["running_slot"] == (fault == "reverse" ? "ota_1" : "ota_0"));
      assert(restored["ota_rollback"] == "returned" && restored["healthy"] == true);
      assert(founderApp::setRest(false));
    }
    return 0;
  }
  if (storageRecovered) {
    const bool blocked = (std::stoul(argv[3]) & 3) == 3;
    founderApp::finishBootAcceptance();
    nowMs = 600000;
    minuteOfDay = 481;
    founderApp::loop();
    const auto restored = statusJson();
    assert(restMode_isEnabled() && restored["schedule_resume_pending"] == false);
    assert(restored["schedule_run_enabled"] == false && restored["pause_save_failed"] == blocked);
    for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
    testNvs::failReadKey.clear();
    if (blocked) {
      assert(!founderApp::setRest(false));
      testNvs::failKey = "founder-app/resume-block";
      assert(!run(R"({"cmd":"set_rest_mode","enabled":true})") && !founderApp::setRest(false));
      testNvs::failKey.clear();
      assert(run(R"({"cmd":"stop_all"})") && statusJson()["pause_save_failed"] == false);
      founderApp::bootSafetyBegin("POWER_ON");
      founderApp::settingsBegin();
      founderOutputs::begin();
      founderEquipment::begin();
      founderApp::finishBootAcceptance();
      founderApp::loop();
      assert(restMode_isEnabled() && !highWrites[founder::OUTPUTS[1].pin]);
    }
    assert(founderApp::setRest(false));
    return 0;
  }
  if (storageBoot) {
    founderApp::finishBootAcceptance();
    nowMs = 600000;
    minuteOfDay = 481;
    founderApp::loop();
    assert(restMode_isEnabled() && !founderApp::setRest(false));
    for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
    const auto status = statusJson();
    const char* stores[] = {"pause", "application", "equipment", "clock", "fan", "wifi"};
    for (unsigned i = 0; i < 6; ++i) {
      if (missingStores & (1U << i)) assert(status["settings_checks"][stores[i]] == false);
    }
    if (missingStores & 1) assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{0});
    if (missingStores & 2) assert(testNvs::data.at("founder-app/operation").size() == 40);
    assert(bool(testNvs::data.count("founder-app/resume-block")) == ((missingStores & 3) == 3));
    saveNvs(argv[4]);
    return 0;
  }
  if (presenceTest) {
    const std::string fault = argv[4];
    const auto pin = founder::OUTPUTS[1].pin;
    nowMs = 600000;
    minuteOfDay = 480;
    if (fault == "legacy") {
      assert(founderEquipment::settingsReady() && testNvs::data.at(presenceKey).size() == 8);
      const auto writes = testNvs::writeAttempts;
      founderEquipment::begin();
      assert(founderEquipment::settingsReady() && writes == testNvs::writeAttempts);
      if (manualPresenceTest) {
        assert(founderApp::setRest(false));
        assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"alpha"})"));
      } else {
        founderApp::loop();
        assert(!restMode_isEnabled());
      }
    } else {
      founderApp::finishBootAcceptance();
      founderApp::loop();
      assert(restMode_isEnabled() && !founderEquipment::settingsReady() && !founderApp::setRest(false));
      const auto diagnostic = statusJson();
      assert(diagnostic["equipment_storage_checks"][manualPresenceTest ? "manual_events" : "scheduled_runs"] == false);
      if (fault == "missing") assert(!testNvs::data.count(journalKey));
      if (fault == "failed-save") assert(!testNvs::data.count(presenceKey));
      if (!markerBefore.empty()) assert(testNvs::data.at(presenceKey) == markerBefore);
    }
    assert(!highWrites[pin] && founderOutputs::applied(1) == 0);
    return 0;
  }
  if (blockedRest) {
    founderApp::finishBootAcceptance();
    assert(!confirmCalls && !restMode_settingsReady());
    nowMs = 600000;
    minuteOfDay = 481;
    founderApp::loop();
    assert(restMode_isEnabled() && !statusJson()["schedule_resume_pending"].as<bool>());
    assert(!founderApp::setRest(false));
    for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
    assert(statusJson()["pause_save_failed"] == true);
    assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
    // The next process can read the original Rest byte again.
    assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{originalRest});
    saveNvs(argv[3]);
    return 0;
  }
  if (sensorLoad) {
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, sensorChanged ? "SHT4x@ch1/0x44" : "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    assert(restMode_isEnabled() && manualFans[0] == 0);
    if (scopeProbe) {
      assert(argc == 5 && testNvs::missKeyOnce.empty());
      const bool equipment = !strcmp(argv[3], "configuration");
      const auto before = testNvs::data;
      founderApp::finishBootAcceptance();
      founderApp::loop();
      assert(restMode_isEnabled() && !positiveFanWrites);
      String output;
      assert(!(equipment ? founderEquipment::backup(output) : founderVirtualSensors::backup(output)));
      const auto status = statusJson();
      assert((equipment ? status["settings_checks"]["equipment"] : status["virtual_sensors"]["settings_ok"]) == false);
      for (auto key : {"founder-devices/configuration", "founder-app/virtual-sensors"})
        assert(testNvs::data.at(key) == before.at(key));
      saveNvs(argv[4]);
      return 0;
    }
    if (registryRepair) {
      testNvs::failWrites = registryPauseFault;
      founderApp::finishBootAcceptance();
      testNvs::failWrites = false;
      testNvs::failReadKey.clear();
      const auto writes = testNvs::writeAttempts;
      assert(!run(ventSensor) && testNvs::writeAttempts == writes);
      assert(run(R"({"cmd":"stop_all"})"));
      assert(run(ventSensor));
      assert(testNvs::data.at("founder-app/virtual-sensors") == originalRegistry);
      assert(restMode_isEnabled() && !positiveFanWrites);
      saveNvs(argv[3]);
      return 0;
    }
    const auto snapshot = statusJson();
    const auto registry = snapshot["virtual_sensors"];
    const std::string fault = restoreBoot || restoreCut ? argv[4] : "";
    const bool commitFault = fault == "commit" || fault == "commit-read" || fault == "commit-length";
    const bool landed = commitFault || fault == "readback";
    const bool restoredVirtual = restoreBoot && landed && !strcmp(argv[3], "virtual");
    assert(registry["settings_ok"] == true && registry["revision"] == (restoredVirtual ? 2 : 1));
    assert(registry["items"][0]["temperature_source"] ==
           (sensorChanged ? "SHT4x@ch1/0x44" : "SHT4x@ch0/0x44"));
    if (restoreCut || restoreBoot) {
      const bool equipment = !strcmp(argv[3], "equipment");
      assert(equipment || !strcmp(argv[3], "virtual"));
      founderApp::loop();
      if (restoreBoot) {
        assert(founderEquipment::settingsReady() && founderEquipment::localRevision() == (equipment && landed ? 2 : 1));
        assert(restMode_isEnabled() && !positiveFanWrites && !statusJson()["schedule_resume_pending"].as<bool>());
        assert(founderApp::setRest(false));
        founderApp::loop();
        assert(manualFans[0] > 60);
        return 0;
      }
      assert(argc == 6 && manualFans[0] > 60);
      String backup, body;
      assert(equipment ? founderEquipment::backup(backup) : founderVirtualSensors::backup(backup));
      JsonDocument file, request;
      assert(!deserializeJson(file, backup));
      request["cmd"] = equipment ? "restore_equipment" : "restore_virtual_sensors";
      request["expected_revision"] = 1;
      request["backup"].set(file.as<JsonObjectConst>());
      serializeJson(request, body);
      const std::string target = equipment ? "founder-devices/configuration" : "founder-app/virtual-sensors";
      const auto positives = positiveFanWrites;
      const auto before = testNvs::data.at(target);
      if (!landed) testNvs::failKey = !strcmp(argv[4], "rest") ? "vgrow-rest/enabled" : "founder-app/operation";
      testNvs::afterWrite = [&](const std::string& key) {
        if (key != target) return;
        assert(restMode_isEnabled() && manualFans[0] == 0);
        assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
        assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
        if (commitFault) testNvs::failCommitKey = target;
        if (fault == "commit-length") testNvs::failLengthKey = target;
        if (!commitFault || fault == "commit-read") testNvs::failReadKey = target;
      };
      assert(!run(body.c_str()));
      testNvs::afterWrite = {};
      assert(restMode_isEnabled() && positiveFanWrites == positives);
      assert((testNvs::data.at(target) != before) == landed);
      if (commitFault) assert(testNvs::failCommitKey == target);
      else assert(landed ? testNvs::failReadKey == target : testNvs::failReadKey.empty());
      saveNvs(argv[5]);  // No further command before the restart snapshot.
      if (landed) assert(!founderApp::setRest(false));
      return 0;
    }
    if (revocationFault) testNvs::failKey = failRevocationIntent ? "founder-app/operation" : "vgrow-rest/enabled";
    founderApp::loop();
    if (revocationFault) {
      assert(argc == 4 && restMode_isEnabled() && manualFans[0] == 0);
      Preferences rest;
      assert(rest.begin("vgrow-rest", true) && rest.getBool("enabled", false) == failRevocationIntent);
      const auto& intent = testNvs::data.at("founder-app/operation");
      assert(intent.size() == (failRevocationIntent ? 10 : 2) * sizeof(uint32_t));
      // Remove the initial mismatch. Only the surviving Pause write can now block resume.
      testNvs::data["founder-app/virtual-sensors"] = originalRegistry;
      saveNvs(argv[3]);
      return 0;
    }
    if (revokedBoot) {
      assert(restMode_isEnabled() && manualFans[0] == 0 && !positiveFanWrites);
      assert(!statusJson()["schedule_resume_pending"].as<bool>());
      assert(founderApp::setRest(false));
      founderApp::loop();
    }
    if (sensorChanged || sensorLegacy) {
      assert(restMode_isEnabled() && manualFans[0] == 0);
      assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
      founderApp::loop();
      assert(restMode_isEnabled() && manualFans[0] == 0);
      assert(founderApp::setRest(false));
      founderApp::loop();
    }
    assert(!restMode_isEnabled() && manualFans[0] > 60);
    return 0;
  }
  if (!strcmp(mode, "--event-readback") || !strcmp(mode, "--budget-readback")) {
    const bool event = !strcmp(mode, "--event-readback");
    JsonDocument config;
    assert(!deserializeJson(config, rebootConfig));
    config["equipment"][0]["max_daily_runtime_ms"] = 1000;
    String body;
    serializeJson(config, body);
    assert(run(body.c_str()) && founderApp::setRest(false));
    nowMs = 600000;
    const auto pin = founder::OUTPUTS[1].pin;
    const auto before = highWrites[pin];
    const auto key = event ? (argc == 3 ? "founder-devices/events-used" : "founder-devices/events")
                           : "founder-devices/pump-budget";
    testNvs::afterWrite = [&](const std::string& written) {
      if (written != key) return;
      if (event) testNvs::data.at(written).back() ^= 1;
      else testNvs::failReadKey = written;
    };
    const char* pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"readback"})";
    assert(!run(pulse));
    testNvs::afterWrite = {};
    testNvs::failReadKey.clear();
    assert(testNvs::data.count(key));
    if (event) assert(!founderEquipment::settingsReady());
    else assert(founderEquipment::pumpBudgetRepairNeeded());
    const auto failed = statusJson();
    const auto record = failed["pump_records"][event ? "manual_events" : "pump_budget"];
    assert(!record.isUnbound() && record.isNull());
    assert(!run(pulse));
    assert(highWrites[pin] == before && founderOutputs::applied(1) == 0);
    return 0;
  }
  if (eventJournal || !strcmp(mode, "--event-journal-save")) {
    const auto pulse = [](const std::string& id) {
      const std::string cmd = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":")" + id + R"("})";
      return run(cmd.c_str());
    };
    const auto stop = [] { assert(run(R"({"cmd":"stop_device","id":"dev1"})")); };
    nowMs = 600000;
    if (!eventJournal) {
      assert(argc == 4 && run(rebootConfig) && founderApp::setRest(false));
      for (const auto* id : {"alpha", "beta"}) {
        assert(pulse(id));
        stop();
      }
      saveNvs(argv[2]);
      for (unsigned i = 0; i < 16; ++i) {
        assert(pulse("event-" + std::to_string(i)));
        stop();
      }
      saveNvs(argv[3]);
      return 0;
    }
    const std::string state = argv[3];
    if (state == "wrapped" || state == "partial" || state == "other-slot") {
      assert(founderApp::setRest(false));
      if (state == "wrapped") {
        for (unsigned i = 0; i < 16; ++i) assert(!pulse("event-" + std::to_string(i)));
      } else {
        assert(!pulse("alpha"));
        if (state == "partial") assert(!pulse("beta"));
      }
      assert(highWrites[founder::OUTPUTS[1].pin] == 0 && pulse("fresh"));
    } else {
      const bool released = founderApp::setRest(false);
      assert(!pulse(state == "duplicate" ? "beta" : "alpha"));
      assert(!released);
      assert(highWrites[founder::OUTPUTS[1].pin] == 0);
      assert(restMode_isEnabled() && !founderEquipment::settingsReady());
      const auto fault = statusJson();
      assert(fault["equipment_storage_checks"]["manual_events"] == false);
      assert(fault["equipment_storage_checks"]["scheduled_runs"] == true);
      assert(testNvs::data.at("founder-devices/events") == savedEvents);
    }
    return 0;
  }
  if (missingCooldown) {
    nowMs = 600000;
    ++minuteOfDay;
    testEpoch += 59;
    clockReady = true;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
    founderApp::loop();
    assert(highWrites[founder::OUTPUTS[1].pin] == 0);
    assert(restMode_isEnabled() && !founderEquipment::settingsReady() && !founderApp::setRest(false));
    assert(testNvs::data.at("founder-devices/plan-ledger") == damagedJournal);
    return 0;
  }
  if (sensorBudgetBoot) {
    clockReady = true;
    assert(argc == 4 && founderEquipment::settingsReady());
    const unsigned reserved = std::stoul(argv[3]);
    const auto pin = founder::OUTPUTS[1].pin;
    nowMs = 600000;
    const auto demand = [] {
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
      founderApp::loop();
    };
    demand();
    assert(!restMode_isEnabled() && statusJson()["equipment"][0]["last_run"]["state"] == "INTERRUPTED_UNKNOWN");
    // A different local minute alone must not bypass the persisted 60-second cooldown.
    ++minuteOfDay;
    testEpoch += 59;
    nowMs += 59000;
    demand();
    assert(highWrites[pin] == 0);
    if (!startedControl) assert(statusJson()["equipment"][0]["runtime_budget_reserved_ms"] == reserved);
    ++testEpoch;
    nowMs += 1000;
    demand();
    if (startedControl) {
      assert(founderOutputs::remainingMs(1) == 500);
      return 0;
    }
    assert(statusJson()["equipment"][0]["runtime_budget_reserved_ms"] == 500);
    if (reserved) {
      assert(highWrites[pin] == 0 && founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][0]["automation_status"]["execution_block"] == "PUMP_DAILY_LIMIT");
    } else {
      assert(founderOutputs::remainingMs(1) == 500);
    }
    return 0;
  }
  if (manualBudgetBoot || planBudgetBoot) {
    assert(argc == 4 && founderEquipment::settingsReady());
    const unsigned reserved = std::stoul(argv[3]);
    const unsigned slot = planBudgetBoot ? 1 : 0;
    const auto pumpPin = founder::OUTPUTS[1].pin;
    nowMs = 600000;
    if (manualBudgetBoot) assert(founderApp::setRest(false));
    founderApp::loop();
    assert(!restMode_isEnabled());
    const auto snapshot = statusJson();
    assert(snapshot["equipment"][slot]["runtime_budget_reserved_ms"] == reserved);
    if (planBudgetBoot) {
      assert(snapshot["equipment"][slot]["last_run"]["state"] == "INTERRUPTED_UNKNOWN");
      founderApp::loop();
    } else {
      // This duration still fits even after charging 600 ms. Only the event ID blocks it.
      assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":400,"event_id":"one"})"));
    }
    assert(highWrites[pumpPin] == 0 && founderOutputs::applied(1) == 0);
    assert(statusJson()["equipment"][slot]["runtime_budget_reserved_ms"] == reserved);
    if (planBudgetBoot) {
      minuteOfDay = 481;
      founderApp::loop();
    } else {
      assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":400,"event_id":"fresh"})"));
    }
    assert(founderOutputs::applied(1) == 100);
    assert(statusJson()["equipment"][slot]["runtime_budget_reserved_ms"] ==
           reserved + (planBudgetBoot ? 500 : 400));
    return 0;
  }
  const bool initialBudgetFault = !strcmp(mode, "--initial-budget-marker");
  if (historySave || historyLoad || initialBudgetFault || !strcmp(mode, "--pump-budget")) {
    JsonDocument config;
    assert(!deserializeJson(config, rebootConfig));
    auto pump = config["equipment"][0];
    const auto save = [&] {
      String body;
      serializeJson(config, body);
      return run(body.c_str());
    };
    if (historyLoad) {
      assert(restMode_isEnabled() && founderEquipment::localRevision() == 2);
      const std::string fault = argv[3], key = "founder-devices/pump-budget";
      config["expected_revision"] = 2;
      pump["max_daily_runtime_ms"] = 1000;
      const bool blocked = fault != "intact" && fault != "legacy";
      assert(founderEquipment::settingsReady() && founderEquipment::pumpBudgetRepairNeeded() == blocked);
      const auto before = testNvs::data;
      if (blocked) {
        assert(!save() && testNvs::data == before);
        const char* repair = R"({"cmd":"repair_pump_budget","expected_revision":2})";
        if (fault == "marker-read" || fault == "save" || isdigit(fault[0])) {
          assert(!run(repair) && testNvs::data == before);
          if (isdigit(fault[0])) return 0;
          testNvs::failReadKey.clear();
          testNvs::failKey.clear();
        }
        testNvs::failCommitKey.clear();
        assert(run(repair) && !founderEquipment::pumpBudgetRepairNeeded());
      }
      assert(testNvs::data.at("founder-devices/budget-used").size() == 8);
      const auto used = testNvs::data.at(key);
      if (fault == "missing") {
        uint32_t words[8];
        assert(used.size() == sizeof(words));
        memcpy(words, used.data(), sizeof(words));
        for (unsigned port = 0; port < 3; ++port) {
          assert(words[1 + port * 2] == testEpoch / 86400 && words[2 + port * 2] == 86400000);
        }
      } else {
        assert(used == before.at(key));
      }
      assert(save() && founderApp::setRest(false));
      nowMs = 600000;
      assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":1,"event_id":"re-enabled"})"));
      assert(!highWrites[founder::OUTPUTS[1].pin]);
      assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"] == 0);
      assert(testNvs::data.at("founder-devices/pump-budget") == used);
      checkPumpRecord("pump_budget", "pump-budget", 1);
      checkPumpRecord("manual_events", "events", 1);
      return 0;
    }
    for (const char* invalid : {"null", "false", "0", "-1", "0.5", "86400001"}) {
      JsonDocument limit;
      assert(!deserializeJson(limit, invalid));
      pump["max_daily_runtime_ms"].set(limit.as<JsonVariantConst>());
      assert(!save() && founderEquipment::localRevision() == 0);
    }
    pump["max_daily_runtime_ms"] = 1000;
    if (initialBudgetFault) {
      const std::string marker = "founder-devices/budget-used";
      testNvs::failKey = marker;
      assert(!save() && founderEquipment::pumpBudgetRepairNeeded());
      assert(restMode_isEnabled() && founderEquipment::localRevision() == 0);
      assert(!testNvs::data.count("founder-devices/configuration") && !testNvs::data.count(marker));
      const auto empty = testNvs::data.at("founder-devices/pump-budget");
      testNvs::failKey.clear();
      assert(run(R"({"cmd":"repair_pump_budget","expected_revision":0})"));
      assert(save() && restMode_isEnabled() && founderEquipment::localRevision() == 1);
      assert(testNvs::data.at("founder-devices/pump-budget") == empty);
      assert(testNvs::data.at(marker).size() == 8 && !highWrites[founder::OUTPUTS[1].pin]);
      return 0;
    }
    assert(save());
    String backup;
    JsonDocument saved;
    assert(founderEquipment::backup(backup) && !deserializeJson(saved, backup));
    assert(saved["configuration"]["schema"] == 7 &&
           saved["configuration"]["equipment"][0]["max_daily_runtime_ms"] == 1000);
    assert(founderApp::setRest(false));
    nowMs = 600000;
    const auto pulse = [](const char* event, unsigned runtime) {
      JsonDocument command;
      command["cmd"] = "run_device";
      command["id"] = "dev1";
      command["runtime_ms"] = runtime;
      command["event_id"] = event;
      String body;
      serializeJson(command, body);
      return run(body.c_str());
    };
    const auto stop = [] { assert(run(R"({"cmd":"stop_device","id":"dev1"})")); };
    clockReady = false;
    assert(!pulse("no-clock", 600));
    clockReady = true;
    if (argc == 3 && !historySave) {
      capturePumpReservations(argv[2], "founder-devices/events", [&] { assert(pulse("one", 600)); });
    } else {
      assert(pulse("one", 600));
    }
    assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"] == 400);
    stop();  // Ending early cannot refund the reservation.
    assert(!pulse("one", 400) && !pulse("too-large", 401));
    assert(pulse("two", 400));
    stop();
    if (historySave) {
      assert(founderApp::setRest(true));
      checkPumpRecord("manual_events", "events", 1);
      checkPumpRecord("pump_budget", "pump-budget", 1);
      pump.remove("max_daily_runtime_ms");
      config["expected_revision"] = 1;
      assert(save());
      saveNvs(argv[2]);
      return 0;
    }
    const auto exhausted = testNvs::data;
    // A charged switch port cannot have only one half of its reservation.
    for (const unsigned field : {3U, 4U}) {
      auto& bytes = testNvs::data.at("founder-devices/pump-budget");
      uint32_t words[8];
      assert(bytes.size() == sizeof(words));
      memcpy(words, bytes.data(), sizeof(words));
      assert(words[3] == testEpoch / 86400 && words[4] == 1000);
      words[field] = 0;
      words[7] = founderStorage::bytesChecksum(words, 7 * sizeof(uint32_t));
      memcpy(bytes.data(), words, sizeof(words));
      const auto damaged = testNvs::data;
      const auto highBefore = highWrites[founder::OUTPUTS[1].pin];
      founderEquipment::begin();
      assert(!pulse("partial-budget", 1));
      assert(founderEquipment::pumpBudgetRepairNeeded() && testNvs::data == damaged);
      assert(highWrites[founder::OUTPUTS[1].pin] == highBefore);
      testNvs::data = exhausted;
    }
    founderEquipment::begin();
    assert(!pulse("exhausted", 1) && testNvs::data == exhausted);
    assert(founderOutputs::applied(1) == 0);
    testEpoch -= 86400;
    assert(!pulse("earlier-day", 1));
    assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"].isUnbound());
    testEpoch += 2 * 86400;
    testNvs::failKey = "founder-devices/pump-budget";
    assert(!pulse("write-failure", 1000) && founderOutputs::applied(1) == 0);
    testNvs::failKey = "";
    const auto repair = [&](bool remote = false, int revisionOffset = 0) {
      JsonDocument request;
      request["cmd"] = "repair_pump_budget";
      request["expected_revision"] = unsigned(founderEquipment::localRevision() + revisionOffset);
      String text;
      serializeJson(request, text);
      return run(text.c_str(), remote);
    };
    const auto damagedBudget = statusJson();
    assert(damagedBudget["pump_budget_repair_needed"] == true && !repair());
    assert(damagedBudget["settings_checks"]["equipment"] == true);
    assert(damagedBudget["equipment_storage_checks"]["pump_budget"] == false);
    assert(founderApp::setRest(true));
    const auto readable = testNvs::data;
    testNvs::failReadKey = "founder-devices/pump-budget";
    assert(!repair() && testNvs::data == readable);
    testNvs::failReadKey = "";
    assert(repair() && testNvs::data == readable);
    assert(statusJson()["pump_budget_repair_needed"].isUnbound());
    assert(statusJson()["equipment_storage_checks"].isUnbound());
    assert(founderApp::setRest(false));
    founderEquipment::begin();
    assert(!pulse("write-failure", 1000));  // The manual event is already consumed.
    assert(pulse("new-day", 1000));
    stop();
    testNvs::data["founder-devices/pump-budget"] = {1, 2, 3};
    founderEquipment::begin();
    assert(!pulse("corrupt", 1) && founderOutputs::applied(1) == 0);
    testNvs::data.erase("founder-devices/pump-budget");
    founderEquipment::begin();
    assert(!pulse("missing", 1) && founderOutputs::applied(1) == 0);
    assert(founderApp::setRest(true));
    const auto missing = testNvs::data;
    for (const auto size : {4U, 17U, 31U, 32U, 48U}) {
      auto& newer = testNvs::data["founder-devices/pump-budget"];
      newer.assign(size, 0);
      newer[0] = 2;
      const auto future = testNvs::data;
      founderEquipment::begin();
      assert(!repair() && testNvs::data == future);
    }
    testNvs::data["founder-devices/pump-budget"].clear();
    const auto unknownLength = testNvs::data;
    founderEquipment::begin();
    assert(!repair() && testNvs::data == unknownLength);
    for (const auto size : {1U, 3U, 4U, 31U}) {
      auto& shortRecord = testNvs::data["founder-devices/pump-budget"];
      shortRecord.assign(size, 0);
      shortRecord[0] = 1;
      const auto unreadable = testNvs::data;
      testNvs::failReadKey = "founder-devices/pump-budget";
      founderEquipment::begin();
      assert(!repair() && testNvs::data == unreadable);
      testNvs::failReadKey = "";
      assert(repair() && restMode_isEnabled() && founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"] == 0);
    }
    testNvs::data = missing;
    founderEquipment::begin();
    const auto beforeRepair = testNvs::data;
    assert(!repair(true) && !repair(false, 1));
    const auto savedEpoch = testEpoch;
    testEpoch = 0;
    assert(!repair());
    testEpoch = savedEpoch;
    testNvs::failKey = "founder-devices/pump-budget";
    assert(!repair() && testNvs::data == beforeRepair);
    testNvs::failKey = "";
    assert(repair() && restMode_isEnabled() && founderOutputs::applied(1) == 0);
    auto repairedState = testNvs::data;
    const auto repairedRecord = repairedState.at("founder-devices/pump-budget");
    repairedState.erase("founder-devices/pump-budget");
    assert(repairedState == beforeRepair && repairedRecord.size() == 8 * sizeof(uint32_t));
    uint32_t words[8];
    memcpy(words, repairedRecord.data(), sizeof(words));
    for (unsigned n = 0; n < 3; ++n) {
      assert(words[1 + n * 2] == testEpoch / 86400 && words[2 + n * 2] == 86400000);
    }
    for (unsigned fault = 0; fault < 12; ++fault) {
      const unsigned field = 1 + fault % 6;
      const uint32_t tomorrow = testEpoch / 86400 + 1;
      uint32_t invalid[8];
      memcpy(invalid, words, sizeof(invalid));
      // Keep a valid future reservation on a different physical port.
      const unsigned other = 1 + 2 * (((field - 1) / 2 + 1) % 3);
      invalid[other] = tomorrow;
      invalid[field] = fault >= 6 ? 0 : (field % 2 ? UINT32_MAX / 86400 + 1 : 86400001);
      invalid[7] = founderStorage::bytesChecksum(invalid, 7 * sizeof(uint32_t));
      auto& record = testNvs::data["founder-devices/pump-budget"];
      memcpy(record.data(), invalid, sizeof(invalid));
      const auto before = record;
      founderEquipment::begin();
      assert(founderEquipment::pumpBudgetRepairNeeded() && record == before);
      assert(repair() && restMode_isEnabled() && founderOutputs::applied(1) == 0);
      uint32_t recovered[8];
      memcpy(recovered, record.data(), sizeof(recovered));
      for (unsigned day = 1; day < 7; day += 2) {
        assert(recovered[day] == (day == other ? tomorrow : testEpoch / 86400));
        assert(recovered[day + 1] == 86400000);
      }
      founderEquipment::begin();
      assert(!founderEquipment::pumpBudgetRepairNeeded());
    }
    testNvs::data["founder-devices/pump-budget"] = repairedRecord;
    founderEquipment::begin();
    assert(repair() && testNvs::data.at("founder-devices/pump-budget") == repairedRecord);
    testNvs::data["founder-devices/pump-budget"].back() ^= 1;
    founderEquipment::begin();
    assert(founderEquipment::pumpBudgetRepairNeeded() && repair());
    assert(testNvs::data.at("founder-devices/pump-budget") == repairedRecord);
    assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"] == 0);
    assert(founderApp::setRest(false));
    assert(!pulse("repaired-today", 1));
    testEpoch += 86400;
    assert(pulse("repaired-tomorrow", 1));
    stop();
    std::cout << "Daily pump reservations survive stop and reload, clock rollback and storage failures\n";
    return 0;
  }
  if (!strcmp(mode, "--rapid-restarts")) {
    // The host retains the same RTC word between simulated boot entry calls.
    const uint32_t release[2] = {0x47525631U, ~0x47525631U};
    Preferences operation;
    assert(operation.begin("founder-app", false));
    assert(operation.putBytes("operation", release, sizeof(release)) == sizeof(release));
    assert(restMode_setEnabled(false, true));
    const auto reboot = [](const char* reason) {
      founderApp::bootSafetyBegin(reason);
      founderApp::settingsBegin();
      return statusJson();
    };
    const auto second = reboot("SOFTWARE");
    assert(second["rapid_restart_pause"] == false && second["schedule_resume_pending"] == true);
    nowMs = UINT32_MAX - 30000;
    founderApp::loop();
    nowMs += 59999;
    founderApp::loop();
    const auto third = reboot("SOFTWARE");
    assert(third["rapid_restart_pause"] == true && third["schedule_resume_pending"] == false);
    assert(restMode_isEnabled());
    for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
    Preferences persisted;
    assert(persisted.begin("vgrow-rest", true) && persisted.getBool("enabled", false));
    const auto beforeStable = testNvs::data;
    nowMs = UINT32_MAX - 30000;
    founderApp::loop();
    nowMs += 60000;
    founderApp::loop();
    assert(testNvs::data == beforeStable);
    const auto settled = reboot("SOFTWARE");
    assert(settled["rapid_restart_pause"] == false && settled["schedule_resume_pending"] == false);
    assert(reboot("SOFTWARE")["rapid_restart_pause"] == false);
    assert(reboot("SOFTWARE")["rapid_restart_pause"] == true);
    assert(reboot("POWER_ON")["rapid_restart_pause"] == false);
    std::cout << "Rapid software restarts revoke saved release; stable control and cold boot reset the count\n";
    return 0;
  }
  if (!strcmp(mode, "--history-recipe-capacity")) {
    founderHistory::begin();
    founderDevices::historyCapacityFixture = true;
    for (unsigned i = 0; i < 120; ++i) {
      founderHistory::loop();
      nowMs += 30000;
    }
    // The binary tree has 31 nodes. Its named reference brings the plan to 32.
    std::string tree = R"({"source":"history-probe-56-00000000000000000000","signal":"climate.temperature_c"})";
    for (unsigned i = 0; i < 4; ++i) tree = R"({"op":"mean","args":[)" + tree + "," + tree + "]}";
    std::string request = R"({"schema":1,"definitions":{"tree":)" + tree +
                          R"(,"result":{"ref":"tree"}},"result":"result"})";
    request.resize(founderHistory::MaxRecipeRequestBytes, ' ');
    const String body(request.c_str());
    String reply;
    const auto preview = [&]() {
      return founderHistory::recipeJson(body, reply, founderApp::deviceId(), founderApp::bootSession());
    };
    assert(preview() == 200 && reply.length() < 8192);
    JsonDocument report;
    assert(!deserializeJson(report, reply) && report["values"].size() == 120 && report["uptimes_ms"].size() == 120);
    for (const auto v : report["values"].as<JsonArrayConst>()) assert(v.as<double>() < -3.4e38);
    const auto bytes = reply.length();
    testString::appendLimit = bytes - 1;
    assert(preview() == 503 && reply == founderHistory::HistoryMemoryError);
    testString::appendLimit = testString::NoLimit;
    assert(preview() == 200 && reply.length() == bytes);
    std::cout << "Founder recipe capacity: 32 nodes, 120 captures, " << bytes << " response bytes; OOM recovery passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-recipe") || !strcmp(mode, "--history-recipe-climate")) {
    const bool climate = !strcmp(mode, "--history-recipe-climate");
    if (climate) configureNamedClimate();
    founderHistory::begin();
    founderWeb::begin();
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    if (climate) {
      for (unsigned n = 0; n < 5; ++n) {
        if (n && n != 3) publishNamedClimate();  // Leave one expired sample before recovery.
        founderVirtualSensors::loop();
        founderHistory::loop();
        nowMs += 30000;
      }
    } else {
      // Place the five readings across the end of the physical history ring.
      for (unsigned n = 0; n < founderHistory::Capacity - 2; ++n) {
        founderHistory::loop();
        nowMs += 30000;
      }
      for (auto temperature : {24.0f, 0.0f, 21.0f, 19.0f, 25.0f}) {
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, temperature, "climate-probe");
        founderHistory::loop();
        nowMs += 30000;
      }
      founderHistory::loop();
    }
    String history;
    assert(founderHistory::liveJson(history, founderApp::deviceId(), founderApp::bootSession()) == 200);
    std::cout << history.c_str() << '\n';
    std::string line;
    while (std::getline(std::cin, line)) {
      server.setRequestBody(line.c_str());
      server.request("/api/v1/history/recipe", HTTP_POST);
      assert(server.responseHeaders.at("Cache-Control") == "no-store");
      std::cout << server.code << ' ' << server.body.c_str() << '\n';
    }
    assert(stored == testNvs::data && writes == outputDriverWrites);
    return 0;
  }
  if (!strcmp(mode, "--temperature-feedback")) {
    checkTemperatureFeedback();
    return 0;
  }
  if (!strcmp(mode, "--temperature-preview") || !strcmp(mode, "--temperature-isolation")) {
    founderHistory::begin();
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    const auto stored = testNvs::data;
    const unsigned writes = outputDriverWrites;
    JsonDocument draft, result;
    assert(!deserializeJson(draft, R"({"slot":5,"replay_minutes":60,"configuration":{"expected_revision":0,"equipment":[],"fan_ports":[{"enabled":true,"name":"Vent","mode":"automatic","automation":{"fallback_percent":17,"rules":[{"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","target":22,"direction":"lower","band":5,"delay_s":0,"hysteresis":0}]}},{"enabled":false,"name":"Free"}]}})"));
    const auto compare = [&](int code = 200) {
      String body;
      serializeJson(draft, body);
      server.setRequestBody(body);
      server.request("/api/v1/automation/preview", HTTP_POST);
      assert(server.code == code && server.responseHeaders.at("Cache-Control") == "no-store");
      assert(!deserializeJson(result, server.body));
      if (code == 200) assert(result["simulation"] == true && !result["history_replay"].isNull());
      return result["history_replay"]["temperature_preview"].as<JsonObjectConst>();
    };
    const auto capture = [](float value, int skew = 0) {
      founderDevices::replaySensorSkew = skew;
      founderDevices::replayTemperature = value;
      nowMs += 30000;
      founderHistory::loop();
    };
    draft["temperature_preview"] = true;
    assert(compare()["reason"] == "no_history");
    nowMs = UINT32_MAX - 300000;
    for (unsigned i = 0; i < 19; ++i) capture(22 + i / 16.f);
    assert(compare()["reason"] == "warmup");
    capture(22 + 19 / 16.f);
    draft.remove("temperature_preview");
    assert(compare().isNull());
    const JsonDocument ordinary = result;
    draft["temperature_preview"] = true;
    auto proposed = compare();
    assert(proposed["ahead_s"] == 300 && proposed["rollback_index"].isNull());
    assert(proposed["reason"].isUnbound());
    assert(proposed["percent"].size() == 20 && proposed["percent"][18].isNull());
    assert(result["history_replay"]["frames"] == ordinary["history_replay"]["frames"]);
    assert(result["history_replay"]["frames"][19]["demand_percent"] == 24 && proposed["percent"][19] == 29);
    if (!strcmp(mode, "--temperature-isolation")) {
      // Apply only the ordinary fan rule to the host driver. Keep the same
      // history and current sample so the comparison differs from demand.
      JsonDocument config;
      config.set(draft["configuration"].as<JsonObjectConst>());
      config["cmd"] = "configure_equipment";
      config["start_plans"] = true;
      String body;
      serializeJson(config, body);
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, founderDevices::replayTemperature, "SHT4x@ch0/0x44");
      assert(run(body.c_str()));
      founderApp::loop();
      assert(!restMode_isEnabled() && manualFans[0] == 24);
      draft["configuration"]["expected_revision"] = statusJson()["equipment_revision"];
      const auto activeSettings = testNvs::data;
      const auto activeWrites = outputDriverWrites;
      for (bool enabled : {true, false, true}) {
        draft["temperature_preview"] = enabled;
        const auto preview = compare();
        assert(enabled ? preview["percent"][19] == 29 : preview.isNull());
        assert(result["history_replay"]["frames"][19]["demand_percent"] == 24);
        assert(outputDriverWrites == activeWrites && manualFans[0] == 24);
        assert(testNvs::data == activeSettings && !restMode_isEnabled());
      }
      nowMs += 1000;
      founderApp::loop();
      assert(manualFans[0] == 24);
      nowMs += 9000;
      founderApp::loop();
      assert(manualFans[0] == 17 && testNvs::data == activeSettings);
      std::cout << "Temperature replay isolated from ordinary host demand, settings and stale fallback\n";
      return 0;
    }
    auto rule = draft["configuration"]["fan_ports"][0]["automation"]["rules"][0].as<JsonObject>();
    rule["maximum"] = 23.5;
    rule["above_percent"] = 100;
    assert(compare()["percent"][19] == 24);  // a projected limit cannot activate the override
    rule["delay_s"] = 60;
    rule["above_percent"] = 0;
    // The five-minute prediction crosses the limit before the live reading does.
    assert(compare()["percent"][19] == 24);
    rule["maximum"] = 23.125;
    assert(compare()["percent"][19] == 24);  // measured crossing still in the delay
    rule["delay_s"] = 0;
    rule["maximum"] = 23;
    assert(compare()["percent"][19] == 0);
    rule.remove("maximum");
    rule.remove("above_percent");
    rule["target"] = 23.5;
    assert(compare()["percent"][19] == 0);  // no new start
    rule["target"] = 22;
    capture(24, -1);
    for (unsigned i = 0; i < 25; ++i) capture(22 + i / 16.f);
    proposed = compare();
    assert(proposed["percent"][19] == 29 && proposed["rollback_index"] == 20);
    assert(proposed["reason"] == "input_quality");  // Later good readings cannot replace the first cause.
    assert(result["history_replay"]["frames"][20]["demand_percent"] == 17);
    assert(proposed["percent"][20].isNull() && proposed["percent"][45].isNull());
    draft["replay_minutes"] = 5;
    proposed = compare();
    assert(proposed["rollback_index"].isNull() && proposed["percent"][10] == 35);
    // A change that exceeds the prior estimate's error tolerance rolls back
    // even when all raw observations remain available.
    capture(18);
    proposed = compare();
    assert(proposed["rollback_index"] == 10 && proposed["percent"][10].isNull());
    assert(proposed["reason"] == "prior_error");
    for (unsigned i = 0; i < 22; ++i) capture(19 + i / 2.f);
    proposed = compare();
    for (auto value : proposed["percent"].as<JsonArrayConst>()) assert(value.isNull());
    assert(proposed["reason"] == "prior_fit");
    draft["replay_minutes"] = 60;
    for (unsigned i = 0; i < 125; ++i) capture(23);
    proposed = compare();
    assert(proposed["percent"].size() == 120 && proposed["rollback_index"].isNull());
    for (unsigned i = 0; i < 120; ++i) {
      assert(result["history_replay"]["frames"][i]["demand_percent"] == 20);
      if (i < 19) assert(proposed["percent"][i].isNull());
      else assert(proposed["percent"][i] == 20);
    }
    rule["source"] = "SHT4x@ch1/0x44";
    capture(23, 10000);
    proposed = compare();
    assert(proposed["rollback_index"] == 119 && proposed["percent"][119].isNull());
    assert(proposed["reason"] == "input_quality");
    rule["source"] = "SHT4x@ch0/0x44";
    nowMs += 6000;
    capture(23);
    proposed = compare();
    assert(proposed["rollback_index"] == 119 && proposed["reason"] == "spacing");
    rule["source"] = "SHT4x@ch2/0x44";
    assert(compare()["reason"] == "no_source");
    // Consistently old samples can be 30 s apart but miss the prediction
    // target. The fit is anchored at the capture, not its sensor timestamp.
    rule["source"] = "SHT4x@ch1/0x44";
    draft["replay_minutes"] = 5;
    for (unsigned i = 0; i < 32; ++i) capture(23, 5000);
    proposed = compare();
    assert(proposed["rollback_index"].isNull() && proposed["percent"][10] == 0);
    capture(23, 5001);
    proposed = compare();
    assert(proposed["rollback_index"] == 10 && proposed["percent"][10].isNull());
    assert(proposed["reason"] == "horizon");
    rule["source"] = "SHT4x@ch0/0x44";
    draft["temperature_preview"] = false;
    assert(compare().isNull());
    draft["temperature_preview"] = 1;
    compare(400);
    draft["temperature_preview"] = true;
    rule["signal"] = "climate.humidity_pct";
    compare(400);
    rule["signal"] = "climate.temperature_c";
    draft.remove("replay_minutes");
    compare(400);
    assert(testNvs::data == stored && outputDriverWrites == writes && restMode_isEnabled());
    std::cout << "Temperature replay: explicit opt-in, forecast validation, limits and latched rollback passed\n";
    return 0;
  }
  if (!strcmp(mode, "--pid-preview")) {
    constexpr char Request[] = R"({"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","minutes":60,"direction":"raise","target":25,"kp":2,"ki":0.1,"kd":0,"filter_s":10,"initial_percent":30,"min_percent":0,"max_percent":100,"rate_pct_s":1})";
    founderHistory::begin();
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto stored = testNvs::data;
    const unsigned writes = outputDriverWrites;
    checkPreviewBodyLimits(server);
    server.requestHeaders["Content-Type"] = "application/json";
    JsonDocument report, request;
    assert(!deserializeJson(request, Request));
    const auto preview = [&](int expected = 200) {
      String body;
      serializeJson(request, body);
      server.setRequestBody(body);
      server.request("/api/v1/history/pid", HTTP_POST);
      assert(server.code == expected && server.responseHeaders.at("Cache-Control") == "no-store");
      assert(!deserializeJson(report, server.body));
    };
    preview(404);
    const auto capture = [](float value, int age = 0, uint32_t interval = 30000) {
      founderDevices::replaySensorSkew = age;
      founderDevices::replayTemperature = value;
      nowMs += interval;
      founderHistory::loop();
    };
    nowMs = UINT32_MAX - 45000;
    capture(25);
    capture(24, 30000);  // second channel repeats the previous measurement
    capture(23, -1);
    capture(22, 30001);
    capture(21);
    preview();
    assert(report["simulation"] == true && report["cube_id"] == founderApp::deviceId() &&
           report["boot_session_id"] == founderApp::bootSession());
    assert(report["uptimes_ms"].size() == 5 && report["gaps"] == 1 && report["tracked"] == 2);
    const auto values = report["percent"].as<JsonArrayConst>();
    assert(values.size() == 5 && values[0] == 30 && fabs(values[1].as<double>() - 35) < 1e-5 &&
           values[2].isNull() && values[3] == 30 && fabs(values[4].as<double>() - 44) < 1e-5);
    request["source"] = "SHT4x@ch1/0x44";
    preview();
    assert(report["gaps"] == 3 && report["tracked"] == 2 && report["percent"][4] == 30);
    capture(20, 0, 45001);
    capture(20);
    preview();
    assert(report["gaps"] == 4 && report["percent"][5].isNull() && report["percent"][6] == 30);
    request["minutes"] = 1;
    preview();
    assert(report["percent"].size() == 2 && report["gaps"] == 0);
    request["minutes"] = 61;
    preview(400);
    request["minutes"] = 1;
    request["output"] = "FAN1";
    preview(400);
    request.remove("output");
    request["source"] = "FAN1";
    request["signal"] = "actuation.percent";
    preview(404);
    request["kp"] = "2";
    preview(400);
    request["kp"] = 2;
    request["initial_percent"] = 101;
    preview(400);
    assert(testNvs::data == stored && outputDriverWrites == writes);
    return 0;
  }
  if (!strcmp(mode, "--climate-score")) {
    constexpr char Path[] = "/api/v1/history/climate-score";
    constexpr char Request[] = R"({"window_min":1,"components":[{"source":"climate-probe","signal":"climate.temperature_c","lower":24,"upper":24,"weight":3},{"source":"climate-probe","signal":"climate.humidity_pct","lower":50,"upper":60,"weight":1}]})";
    founderHistory::begin();
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    const auto stored = testNvs::data;
    const unsigned writes = outputDriverWrites;
    JsonDocument report;
    const auto score = [&](const String& body, int expected = 200) {
      server.setRequestBody(body);
      server.request(Path, HTTP_POST);
      assert(server.code == expected && server.responseHeaders.at("Cache-Control") == "no-store");
      assert(!deserializeJson(report, server.body));
    };
    const auto capture = [](float humidity) {
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 24, "climate-probe");
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, humidity, "climate-probe");
      founderHistory::loop();
    };
    capture(40);
    score(Request);
    assert(report["score_percent"].isNull());
    assert(report["components"][0]["reason"] == "INSUFFICIENT_COVERAGE");
    nowMs += 45000;
    capture(60);
    score(Request);
    assert(report["minimum_coverage_percent"] == 75 && report["score_percent"] == 87.5);
    assert(report["components"][0]["coverage_percent"] == 75 &&
           report["components"][0]["inside_s"] == 45 && report["components"][0]["points"] == 75);
    assert(report["components"][1]["inside_s"] == 22.5 && report["components"][1]["points"] == 12.5);

    JsonDocument request;
    assert(!deserializeJson(request, Request));
    const auto editedScore = [&](int expected = 200) {
      String encoded;
      serializeJson(request, encoded);
      score(encoded, expected);
    };
    request["window_min"] = 5;
    editedScore();
    assert(report["score_percent"].isNull() && report["components"][0]["coverage_percent"] == 15 &&
           report["components"][0]["reason"] == "INSUFFICIENT_COVERAGE");
    request["window_min"] = 1;
    request["components"][1]["source"] = "not-recorded";
    editedScore();
    assert(report["score_percent"].isNull() && report["components"][1]["reason"] == "SERIES_MISSING");
    request["components"][1]["source"] = "climate-probe";
    request["components"][1]["weight"] = 0;
    editedScore(400);
    request["components"][1]["weight"] = 1;
    request["components"][1]["signal"] = "climate.temperature_c";
    editedScore(400);
    request["components"][1]["signal"] = "actuation.percent";
    editedScore(400);
    request["components"][1]["signal"] = "climate.humidity_pct";
    request["components"][1]["lower"] = 61;
    editedScore(400);
    score(std::string(founderHistory::MaxClimateScoreRequestBytes + 1, ' ').c_str(), 413);
    nowMs += 60000;
    score(Request);
    assert(report["current"] == false && report["score_percent"].isNull() &&
           report["components"][0]["reason"] == "STALE");
    assert(restMode_isEnabled() && testNvs::data == stored && outputDriverWrites == writes);
    std::cout << "Founder climate score weights, coverage boundary, missing data, invalid inputs and read-only preview passed\n";
    return 0;
  }
  if (!strcmp(mode, "--virtual-signal-capture-time")) {
    constexpr char TemperatureSource[] = "SHT4x@ch0/0x44";
    const auto sampledAt = uint32_t(nowMs);
    signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 24, TemperatureSource, sampledAt);
    founderDevices::secondClimateSample = sampledAt;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Climate","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44"})"));
    const auto capture = sampledAt + founderAutomation::InputMaxAgeMs - 1;
    nowMs = capture;
    millisStep = 1;
    auto status = statusJson();
    millisStep = 0;
    assert(status["signals"][0]["quality"] == "OK" &&
           status["virtual_sensors"]["items"][0]["quality"] == "OK" &&
           status["virtual_sensors"]["items"][0]["air_vpd_kpa"].is<float>());
    nowMs = capture + 1;
    status = statusJson();
    assert(status["signals"][0]["quality"] == "STALE" &&
           status["virtual_sensors"]["items"][0]["quality"] == "STALE" &&
           status["virtual_sensors"]["items"][0]["air_vpd_kpa"].isNull());
    std::cout << "Founder named climate and physical status share the freshness boundary\n";
    return 0;
  }
  if (!strcmp(mode, "--status-signal-age")) {
    constexpr char Source[] = "SHT4x@ch0/0x44";
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 25, Source);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 60, Source);
    nowMs += founderAutomation::InputMaxAgeMs - 1;
    auto status = statusJson();
    assert(status["signals"][0]["valid"] == true && status["signals"][0]["value"] == 25);
    assert(status["environment"]["temperature_c"] == 25 && status["temp_c"] == 25);
    assert(status["virtual_climate"]["quality"] == "OK");
    ++nowMs;
    status = statusJson();
    assert(status["signals"][0]["valid"] == false && status["signals"][0]["quality"] == "STALE" &&
           status["signals"][0]["value"].isNull() && status["signals"][0]["source"] == Source &&
           status["signals"][0]["age_ms"] == founderAutomation::InputMaxAgeMs);
    assert(status["environment"]["temperature_c"].isNull() && status["temp_c"].isNull());
    assert(status["virtual_climate"]["quality"] == "STALE" &&
           status["virtual_climate"]["air_vpd_kpa"].isNull());
    assert(status["signals"][2]["quality"] == "MISSING" && status["signals"][2]["age_ms"].isNull());
    assert(signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).valid);
    std::cout << "Founder status aliases and climate preview share the physical freshness boundary\n";
    return 0;
  }
  if (!strcmp(mode, "--history-median-condition")) {
    founderHistory::begin();
    founderAutomation::Config config{};
    config.count = 1;
    config.rules[0].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
    strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
    JsonDocument expression;
    assert(!deserializeJson(expression, R"({"op":"gt","rule":0,"median_samples":3,"value":25})"));
    auto parse = [&] { return founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition); };
    assert(parse());
    founderAutomation::Decision decision{};
    auto verdict = [&](float raw, bool valid=true, bool timed=true) {
      decision.evaluatedAt = uint32_t(nowMs);
      decision.rules[0].input = {raw, valid, 0, timed};
      JsonDocument report;
      founderAutomation::ConditionTrace trace;
      trace.evidenceOwner = report.to<JsonObject>();
      founderAutomation::applyConfiguredCondition(config, decision, {}, &trace);
      return report;
    };
    founderDevices::replaySensorSkew = 0;
    nowMs = UINT32_MAX - 65000;
    for (float v : {20.f,20.f,100.f}) {
      nowMs = uint32_t(nowMs + 30000);
      founderDevices::replayTemperature = v;
      founderHistory::loop();
    }
    auto report = verdict(100);
    const auto evidence = report["medians"][0];
    assert(evidence["value"] == 20 && evidence["raw_value"] == 100 && evidence["reason"] == "available");
    assert(decision.conditionResult == founderAutomation::ConditionResult::False);
    const auto spikeAt = uint32_t(nowMs);
    // A raw safety action and the configured missing-input fallback retain precedence.
    decision.winner = 0;
    decision.rules[0].action = 100;
    decision.percent = 100;
    verdict(100);
    assert(decision.percent == 100);
    decision.rules[0].action = -1;
    decision.missingMask = 1;
    decision.percent = 65;
    assert(verdict(0,false)["medians"][0]["reason"] == "left_unavailable" && decision.percent == 65);
    decision.missingMask = 0;
    expression["median_samples"] = 5;
    assert(parse());
    assert(verdict(100)["medians"][0]["reason"] == "window_incomplete");
    for (unsigned i=0; i<2; ++i) {
      nowMs = uint32_t(nowMs + 30000);
      founderHistory::loop();
    }
    assert(verdict(100)["medians"][0]["value"] == 100);
    assert(decision.conditionResult == founderAutomation::ConditionResult::True);
    assert(verdict(100,true,false)["medians"][0]["reason"] == "left_unavailable");
    assert(founderHistory::measuredMedian(config.rules[0].source, "climate.temperature_c", spikeAt, 3).value == 20);
    assert(founderHistory::measuredMedian("missing", "climate.temperature_c", nowMs, 3).available == false);
    nowMs = uint32_t(nowMs + 45001);
    assert(verdict(100)["medians"][0]["reason"] == "too_old");
    founderHistory::loop();
    assert(verdict(100)["medians"][0]["reason"] == "sample_gap");
    JsonDocument canonical;
    founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
    assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
    for (int width : {0, 1, 4, 6}) { expression["median_samples"] = width; assert(!parse()); }
    expression["median_samples"] = 3;
    expression["right_rule"] = 0;
    assert(!parse());
    founderHistory::begin();
    assert(!founderHistory::measuredMedian(config.rules[0].source, "climate.temperature_c", nowMs, 3).available);
    std::cout << "Median rule guard: spike, step, stale input, gaps, wrap, reset and raw safety precedence passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-trend-condition")) {
    founderHistory::begin();
    founderAutomation::Config config{};
    config.count = 1;
    config.rules[0].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
    strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
    JsonDocument expression;
    assert(!deserializeJson(expression, R"({"op":"trend_above","rule":0,"minutes":1,"per_minute":1})"));
    founderAutomation::Decision live{};
    live.rules[0].input = {24, true, 0};
    auto verdict = [&]() {
      assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
      live.evaluatedAt = uint32_t(nowMs);
      JsonDocument report;
      founderAutomation::ConditionTrace trace;
      trace.evidenceOwner = report.to<JsonObject>();
      founderAutomation::applyConfiguredCondition(config, live, {}, &trace);
      return report;
    };
    nowMs = UINT32_MAX - 45000;
    assert(verdict()["trends"][0]["reason"] == "window_incomplete");
    founderDevices::replaySensorSkew = 0;
    for (float value : {18.f, 19.f, 20.f}) {
      founderDevices::replayTemperature = value;
      founderHistory::loop();
      if (value < 20) nowMs = uint32_t(nowMs + 30000);
    }
    auto report = verdict();
    assert(live.conditionResult == founderAutomation::ConditionResult::True);
    assert(report["trends"][0]["samples"] == 3 && report["trends"][0]["per_minute"] == 2);
    assert(report["trends"][0]["first_sample_ms"] == UINT32_MAX - 45000);
    expression["per_minute"] = 2.0000001;
    verdict();
    assert(live.conditionResult == founderAutomation::ConditionResult::False);
    expression["op"] = "trend_below";
    expression["per_minute"] = 3;
    verdict();
    assert(live.conditionResult == founderAutomation::ConditionResult::True);
    JsonDocument canonical;
    founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
    assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
    founderHistory::appendAutomationReplay(report["replay"].to<JsonObject>(), config, true, 5, config.condition);
    const auto frames = report["replay"]["frames"].as<JsonArrayConst>();
    assert(frames.size() == 3 && frames[0]["condition_result"] == "UNKNOWN" && frames[2]["condition_result"] == "TRUE");
    nowMs = uint32_t(nowMs + 45001);
    assert(verdict()["trends"][0]["reason"] == "too_old");
    founderHistory::loop();
    assert(verdict()["trends"][0]["reason"] == "sample_gap");
    nowMs = uint32_t(nowMs + 30000);
    founderDevices::replaySensorSkew = -1;
    founderHistory::loop();
    assert(verdict()["trends"][0]["reason"] == "sample_missing");
    live.rules[0].input.valid = false;
    assert(verdict()["trends"][0]["reason"] == "left_unavailable");
    founderHistory::begin();
    live.rules[0].input.valid = true;
    founderDevices::replaySensorSkew = 0;
    expression["op"] = "trend_below";
    expression["minutes"] = 15;
    expression["per_minute"] = 0;
    for (unsigned i = 0; i <= 30; ++i) {
      nowMs = uint32_t(nowMs + 30000);
      founderDevices::replayTemperature = 25.f - float(i) / 2;
      founderHistory::loop();
    }
    auto falling = verdict();
    assert(falling["trends"][0]["per_minute"] == -1 && falling["trends"][0]["samples"] == 31);
    assert(live.conditionResult == founderAutomation::ConditionResult::True);
    expression["minutes"] = 5;
    auto shorter = verdict();
    assert(shorter["trends"][0]["per_minute"] == -1 && shorter["trends"][0]["samples"] == 11);
    for (unsigned i = 0; i < 11; ++i) {
      nowMs = uint32_t(nowMs + 30000);
      founderDevices::replayTemperature = 0;
      founderHistory::loop();
    }
    expression["per_minute"] = -1e-8;
    assert(verdict()["trends"][0]["per_minute"] == 0);
    assert(live.conditionResult == founderAutomation::ConditionResult::False);
    founderHistory::begin();
    assert(verdict()["trends"][0]["reason"] == "window_incomplete");
    expression["minutes"] = 2;
    assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    founderHistory::begin();
    nowMs = UINT32_MAX - 45000;
    assert(!deserializeJson(expression, R"({"op":"mean_above","rule":0,"minutes":1,"value":26})"));
    for (auto offset : {0U, 30000U, 70000U}) {
      nowMs = uint32_t(UINT32_MAX - 45000 + offset);
      founderDevices::replayTemperature = offset ? 30.f : 0.f;
      founderHistory::loop();
      auto evidence = verdict();
      if (offset < 70000) assert(evidence["window_means"][0]["reason"] == "window_incomplete");
      else {
        assert(live.conditionResult == founderAutomation::ConditionResult::True);
        assert(evidence["window_means"][0]["samples"] == 3);
        assert(fabs(evidence["window_means"][0]["value"].as<double>() - 1600.0 / 60) < .00001);
      }
    }
    expression["op"] = "mean_below";
    expression["value"] = 27;
    verdict();
    assert(live.conditionResult == founderAutomation::ConditionResult::True);
    founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
    assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
    founderHistory::appendAutomationReplay(report["replay"].to<JsonObject>(), config, true, 5, config.condition);
    assert(report["replay"]["frames"][0]["condition_result"] == "UNKNOWN");
    assert(report["replay"]["frames"][2]["condition_result"] == "TRUE");
    expression["value"] = 26;
    verdict();
    assert(live.conditionResult == founderAutomation::ConditionResult::False);
    nowMs = uint32_t(nowMs + 45001);
    assert(verdict()["window_means"][0]["reason"] == "too_old");
    founderHistory::loop();
    assert(verdict()["window_means"][0]["reason"] == "sample_gap");
    expression["minutes"] = 2;
    assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    std::cout << "Measured time means: clipped unequal intervals, warmup, gaps, wrap, replay and round trip passed\n";
    std::cout << "Saved trend predicates: measured rate, replay, thresholds, gaps and wrap passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-replay-policy")) {
    founderHistory::begin();
    founderAutomation::Config config{};
    config.count = founderAutomation::MaxRules;
    config.fallbackPercent = 7;
    auto policy = std::make_shared<founderAutomation::SourcePolicy>();
    policy->count = founderAutomation::MaxPolicySources;
    policy->quorum = 1;
    policy->maxSpread = 5;
    for (unsigned i = 0; i < policy->count; ++i)
      snprintf(policy->sources[i], sizeof(policy->sources[i]), "SHT4x@ch%u/0x44", i);
    for (auto& rule : config.rules) {
      strcpy(rule.source, policy->sources[0]);
      rule.signal = SIGNAL_CLIMATE_TEMPERATURE_C;
      rule.sourcePolicy = policy;
      rule.raise = false;
      rule.target = 18;
      rule.band = 8;
      rule.delaySeconds = 0;
    }
    nowMs = UINT32_MAX - 15000;
    for (float value : {24.f, NAN, 24.f, 24.f}) {
      founderDevices::replayTemperature = value;
      founderDevices::replaySensorSkew = 0;
      founderHistory::loop();
      nowMs = uint32_t(nowMs + 30000);
    }
    founderDevices::replaySensorSkew = -1;
    founderHistory::loop();
    const auto replay = [&] {
      JsonDocument report;
      founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, {}, 6);
      return report;
    };
    auto report = replay();
    auto frames = report["frames"];
    assert(frames.size() == 5 && frames[0]["demand_percent"] == 75 && frames[1]["demand_percent"] == 25);
    assert(frames[2]["demand_percent"] == 75 && frames[1]["missing_mask"] == 0);
    auto sourcePolicy = report["source_policy"];
    assert(sourcePolicy["priority"] == 6 && sourcePolicy["sources"].size() == 8 && sourcePolicy["quorum"] == 1);
    assert(frames[0]["source_selection"][0] == 0 && frames[1]["source_selection"][0] == 1);
    assert(frames[1]["source_selection"][1] == "fallback" && frames[1]["source_selection"][2] == "MISSING");
    assert(frames[2]["source_selection"][1] == "primary" && frames[4]["source_selection"][0].isNull());
    assert(frames[4]["source_selection"][1] == "below_quorum");
    assert(frames[4]["missing_mask"] == 63 && frames[4]["demand_percent"] == 7);
    config.rules[0].signal = SIGNAL_CLIMATE_HUMIDITY_PCT;
    report = replay();
    assert(report["frames"][0]["missing_mask"] == 1 && report["frames"][1]["missing_mask"] == 1);
    std::cout << "Retained replay: six shared eight-source policies, reserve, missing and distinct quantity passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-replay-skew")) {
    founderHistory::begin();
    founderAutomation::Config config{};
    config.count = 2;
    strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
    strcpy(config.rules[1].source, "SHT4x@ch1/0x44");
    for (unsigned i = 0; i < 2; ++i) config.rules[i].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
    JsonDocument expression;
    assert(!deserializeJson(expression, R"({"op":"gt","rule":0,"right_rule":1})"));
    assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    nowMs = UINT32_MAX - 15000;
    for (int skew : {2000, 2001, 0}) {
      founderDevices::replaySensorSkew = skew;
      founderHistory::loop();
      nowMs = uint32_t(nowMs + 30000);
    }
    JsonDocument report;
    founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, config.condition);
    auto frames = report["frames"].as<JsonArrayConst>();
    assert(frames.size() == 3);
    for (unsigned i = 0; i < 3; ++i) {
      const char* expected = i == 1 ? "UNKNOWN" : "TRUE";
      assert(frames[i]["missing_mask"] == 0);
      assert(frames[i]["configured_condition_result"] == expected && frames[i]["condition_result"] == expected);
    }
    expression["lookback_minutes"] = 1;
    assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    JsonDocument canonical;
    founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
    assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
    report.clear();
    founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, config.condition);
    frames = report["frames"].as<JsonArrayConst>();
    for (unsigned i = 0; i < 3; ++i) {
      const char* expected = i == 2 ? "TRUE" : "UNKNOWN";
      assert(frames[i]["configured_condition_result"] == expected && frames[i]["condition_result"] == expected);
    }
    founderAutomation::Decision live{};
    live.evaluatedAt = uint32_t(UINT32_MAX - 15000 + 60000);
    live.rules[0].input = {19, true, 0};
    live.percent = 90;
    founderAutomation::applyConfiguredCondition(config, live, {});
    assert(live.conditionResult == founderAutomation::ConditionResult::False && live.percent == 0);
    live.rules[0].input = {24, true, 0};
    live.percent = 90;
    founderAutomation::applyConfiguredCondition(config, live, {});
    assert(live.conditionResult == founderAutomation::ConditionResult::True && live.percent == 90);
    live.rules[0].input.sampleTimeKnown = false;
    founderAutomation::applyConfiguredCondition(config, live, {});
    assert(live.conditionResult == founderAutomation::ConditionResult::Unknown && live.percent == 0);
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.arguments = {{"source", "SHT4x@ch1/0x44"}, {"signal", "climate.temperature_c"}, {"identity", "1"}, {"sample_ages", "1"}};
    auto selected = [&]() {
      server.request("/api/v1/history", HTTP_GET);
      JsonDocument body;
      assert(!deserializeJson(body, server.body));
      return body;
    };
    auto snapshot = selected();
    assert(server.code == 200 && snapshot["capture"]["cube_id"] == founderApp::deviceId() &&
           snapshot["capture"]["boot_session_id"] == founderApp::bootSession());
    assert(snapshot["samples"].size() == 3 && snapshot["series"].size() == 1);
    auto ages = snapshot["series"][0]["sample_age_ms"].as<JsonArrayConst>();
    assert(ages.size() == 3 && ages[0] == 2000 && ages[1] == 2001 && ages[2] == 0);
    auto timings = statusJson();
    assert(timings["history_http_timing"]["sensor_series"]["response_count"] == 1 &&
           timings["history_http_timing"]["live"].isUnbound());
    server.arguments["identity"] = "0";
    founderDevices::replaySensorSkew = -1;
    founderHistory::loop();
    snapshot = selected();
    assert(snapshot["capture"].isUnbound() && snapshot["series"][0]["values"].size() == 4);
    assert(snapshot["series"][0]["values"][3].isNull() && snapshot["series"][0]["sample_age_ms"][3].isNull());
    server.arguments["source"] = "absent";
    assert(selected()["error"] == "HISTORY_SERIES_NOT_FOUND" && server.code == 404);
    server.arguments = {{"source", "SHT4x@ch1/0x44"}, {"sample_ages", "1"}};
    assert(selected()["error"] == "HISTORY_SERIES_QUERY" && server.code == 400);
    server.arguments.clear();
    auto bulk = selected();
    assert(server.code == 200 && bulk["capture"].isUnbound() && bulk["series"].size() > 1);
    for (auto series : bulk["series"].as<JsonArrayConst>()) assert(series["sample_age_ms"].isUnbound());
    const uint32_t first = UINT32_MAX - 15000;
    assert(!founderHistory::pastReading("SHT4x@ch0/0x44", "climate.temperature_c", first - 1).available);
    auto older = founderHistory::pastReading("SHT4x@ch1/0x44", "climate.temperature_c", first + 28000);
    assert(older.available && older.value == 20 && older.captureUptime == first && older.sampleAge == 2000);
    assert(!founderHistory::pastReading("SHT4x@ch1/0x44", "climate.temperature_c", first + 28001).available);
    assert(!founderHistory::pastReading("SHT4x@ch2/0x44", "climate.temperature_c", first).available);
    assert(!founderHistory::pastReading("SHT4x@ch1/0x44", "climate.humidity_pct", first).available);
    auto evidence = [&](uint32_t now, bool known) {
      live.evaluatedAt = now;
      live.rules[0].input.sampleTimeKnown = known;
      JsonDocument out;
      founderAutomation::ConditionTrace trace;
      trace.evidenceOwner = out.to<JsonObject>();
      founderAutomation::applyConfiguredCondition(config, live, {}, &trace);
      return out;
    };
    auto traced = evidence(first + 60000, true);
    assert(traced["historical_operands"].size() == 1);
    auto item = traced["historical_operands"][0].as<JsonObjectConst>();
    assert(item["reason"] == "available" && item["value"] == 20 && item["target_uptime_ms"] == first &&
           item["capture_uptime_ms"] == first && item["sampled_at_ms"] == first - 2000);
    assert(evidence(first + 88001, true)["historical_operands"][0]["reason"] == "too_old");
    assert(evidence(first, true)["historical_operands"][0]["reason"] == "no_capture");
    assert(evidence(first, false)["historical_operands"][0]["reason"] == "left_unavailable");
    for (int invalid : {0, 60, -1}) {
      expression["lookback_minutes"] = invalid;
      assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    }
    expression.remove("lookback_minutes");
    assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    founderAutomation::Decision unknownTime{};
    unknownTime.rules[0].input = {24, true, 0, false};
    unknownTime.rules[1].input = {20, true, 0};
    assert(founderAutomation::evaluateCondition(config.condition, config, unknownTime) == founderAutomation::ConditionResult::Unknown);
    std::cout << "Founder history replay preserves cross-source age skew across uptime wrap\n";
    return 0;
  }
  if (!strcmp(mode, "--sensor-replacement")) {
    JsonDocument command;
    command["cmd"] = "confirm_sensor_replacement";
    command["source"] = "SHT4x@ch1/0x44";
    command["previous_serial_hex"] = "01234567";
    command["serial_hex"] = founderDevices::currentSerial;
    command["replacements_since_boot"] = 1;
    command["confirm"] = true;
    const auto submit = [&](bool remote = false) {
      String body;
      serializeJson(command, body);
      return run(body.c_str(), remote);
    };
    assert(!submit());
    command["boot_session_id"] = "invalid";
    assert(!submit());
    command["boot_session_id"] = founderApp::bootSession();
    assert(founderApp::setRest(false) && !submit());
    assert(founderApp::setRest(true) && !submit(true));
    command["confirm"] = 1;
    assert(!submit());
    command["confirm"] = true;
    command["extra"] = true;
    assert(!submit());
    command.remove("extra");
    command["replacements_since_boot"] = -1;
    assert(!submit());
    command["replacements_since_boot"] = 1;
    assert(!founderDevices::replacementCalls && submit());
    assert(founderDevices::replacementCalls == 1 && restMode_isEnabled());
    command["serial_hex"] = "00000000";
    assert(!submit() && founderDevices::replacementCalls == 2);
    return 0;
  }
  if (!strcmp(mode, "--sensor-offsets")) {
    using namespace founderOffsets;
    const auto source = "SHT4x@ch1/0x44";
    const auto serial = founderDevices::currentSerial;
    const auto key = "founder-app/sensor-offsets";
    assert(registry().ready && !registry().table.revision && !testNvs::data.count(key));
    JsonDocument command;
    command["cmd"] = "set_sensor_offset";
    command["boot_session_id"] = founderApp::bootSession();
    command["expected_revision"] = 0;
    command["confirm"] = true;
    command["source"] = source;
    command["serial_hex"] = serial;
    command["signal"] = "climate.temperature_c";
    command["offset_milli"] = -1250;
    const auto submit = [&](bool remote = false) {
      String body;
      serializeJson(command, body);
      return run(body.c_str(), remote);
    };
    founderDevices::secondClimateSample = nowMs;
    assert(founderApp::setRest(false));
    assert(!submit());
    assert(founderApp::setRest(true));
    const auto writes = testNvs::writeAttempts;
    assert(!submit(true));
    command["extra"] = 0;
    assert(!submit());
    command.remove("extra");
    command["signal"] = "climate.co2_ppm";
    assert(!submit());
    command["signal"] = "climate.temperature_c";
    command["serial_hex"] = "00000001";
    assert(!submit());
    command["serial_hex"] = serial;
    command["source"] = "mqtt/temperature";
    assert(!submit());
    command["source"] = source;
    command["offset_milli"] = true;
    assert(!submit());
    command["offset_milli"] = 55001;
    assert(!submit());  // observed 30 degrees, corrected value above 85
    command["offset_milli"] = -1250;
    nowMs += founderAutomation::InputMaxAgeMs;
    assert(!submit() && testNvs::writeAttempts == writes);
    founderDevices::secondClimateSample = nowMs;
    assert(submit());
    assert(!submit());  // stale revision
    command["expected_revision"] = 1;
    assert(submit() && testNvs::writeAttempts == writes + 1);
    assert(lookup(source, serial, SIGNAL_CLIMATE_TEMPERATURE_C)->milli == -1250);
    assert(founderDevices::readInstance({source, SIGNAL_CLIMATE_TEMPERATURE_C}).value == 30);
    assert(!lookup(source, serial, SIGNAL_CLIMATE_CO2_PPM));
    command["signal"] = "climate.humidity_pct";
    command["offset_milli"] = 25001;
    assert(!submit());
    command["offset_milli"] = 25000;
    assert(submit());
    Preferences storage;
    assert(storage.begin("founder-app", false));
    founderOffsets::begin(storage, true);
    assert(registry().ready && registry().table.revision == 2);
    assert(statusJson()["local_records"]["sensor_offsets"][0] == 2 &&
           statusJson()["local_records"]["sensor_offsets"][1] == registry().table.checksum);
    assert(lookup(source, serial, SIGNAL_CLIMATE_HUMIDITY_PCT)->milli == 25000);
    assert(lookup(source, serial, SIGNAL_CLIMATE_TEMPERATURE_C)->milli == -1250);
    assert(!lookup(source, "00000001", SIGNAL_CLIMATE_TEMPERATURE_C));
    command["expected_revision"] = 2;
    founderDevices::currentSerial = "00000001";
    assert(!submit());
    command["serial_hex"] = founderDevices::currentSerial;
    assert(!submit());
    command["serial_hex"] = serial;
    command["offset_milli"] = 0;
    assert(submit() && !lookup(source, serial, SIGNAL_CLIMATE_HUMIDITY_PCT));
    founderDevices::currentSerial = serial;
    command["expected_revision"] = 3;
    command["offset_milli"] = 100;
    testNvs::failKey = key;
    assert(!submit() && registry().ready && registry().table.revision == 3);
    testNvs::failKey.clear();
    testNvs::failCommitKey = key;
    assert(!submit() && !registry().ready && !lookup(source, serial, SIGNAL_CLIMATE_TEMPERATURE_C));
    assert(statusJson()["local_records"]["sensor_offsets"].isNull());
    testNvs::failCommitKey.clear();
    founderOffsets::begin(storage, true);
    assert(registry().ready && registry().table.revision == 4);
    const auto valid = testNvs::data.at(key);
    Table full{};
    full.revision = 5;
    for (unsigned i = 0; i < Capacity; ++i) {
      auto& entry = full.entries[i];
      snprintf(entry.source, sizeof(entry.source), "SHT4x@ch%u/0x44", i);
      strcpy(entry.serial, serial);
      entry.channel = Channel::Temperature;
      entry.milli = 2;
    }
    const auto loadTable = [&](Table table) {
      table.checksum = founderStorage::bytesChecksum(&table, offsetof(Table, checksum));
      assert(storage.putBytes("sensor-offsets", &table, sizeof(table)) == sizeof(table));
      founderOffsets::begin(storage, true);
    };
    loadTable(full);
    command["expected_revision"] = full.revision;
    assert(registry().ready && !submit());  // No slot for a ninth offset.
    auto malformed = full;
    malformed.version = 2;
    loadTable(malformed);
    assert(!registry().ready);
    malformed = full;
    malformed.entries[0] = malformed.entries[1];
    loadTable(malformed);
    assert(!registry().ready);
    malformed = full;
    malformed.entries[0].milli = INT32_MIN;
    loadTable(malformed);
    assert(!registry().ready);
    for (unsigned i = 0; i < valid.size(); ++i) {
      testNvs::data[key] = valid;
      testNvs::data[key][i] ^= 1;
      founderOffsets::begin(storage, true);
      assert(!registry().ready && !lookup(source, serial, SIGNAL_CLIMATE_TEMPERATURE_C));
    }
    testNvs::data[key].pop_back();
    founderOffsets::begin(storage, true);
    assert(!registry().ready);
    command.clear();
    command["cmd"] = "reset_sensor_offsets";
    command["boot_session_id"] = founderApp::bootSession();
    command["expected_revision"] = 0;
    command["confirm"] = true;
    assert(submit() && registry().ready && registry().table.revision == 1);
    command["expected_revision"] = 1;
    assert(!submit());
    std::cout << "Display offsets: Pause, serial binding, sample freshness, bounds and storage recovery passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-checkpoint") || !strcmp(mode, "--history-checkpoint-load")) {
    assert(argc == 3);
    using founderHistory::checkpoint::hasWriteReserve;
    using founderHistory::checkpoint::PartitionCheck;
    PartitionCheck layout;
    layout.inspect("app1", 0, 0x11, 0x650000, 0x640000, false);
    layout.inspect("coredump", 1, 3, 0xff0000, 0x10000, false);
    assert(!layout.ready());
    layout.inspect("spiffs", 1, 0x82, 0xc90000, 0x360000, false);
    assert(layout.ready());
    for (int fault = 0; fault < 5; ++fault) {
      PartitionCheck invalid;
      invalid.inspect("spiffs", fault == 0 ? 0 : 1, fault == 1 ? 0x81 : 0x82,
                      fault == 2 ? 0xca0000 : 0xc90000, fault == 3 ? 0x350000 : 0x360000, fault == 4);
      assert(!invalid.ready());
    }
    auto duplicate = layout;
    duplicate.inspect("spiffs", 1, 0x82, 0xc90000, 0x360000, false);
    assert(!duplicate.ready());
    for (uint32_t start : {0xc8ffffU, 0xc90000U, 0xfeffffU}) {
      auto overlap = layout;
      overlap.inspect("other", 1, 0x82, start, UINT32_MAX, false);
      assert(!overlap.ready());
    }
    assert(hasWriteReserve(131072, 65536));
    assert(!hasWriteReserve(131072, 65537) && !hasWriteReserve(65535, 0) && !hasWriteReserve(1, SIZE_MAX));
    struct Volume {
      const char* path;
      bool mounted = true;
      unsigned calls = 0;
      const char* open(char slot, bool) {
        assert(slot == '1');
        ++calls;
        return mounted ? path : nullptr;
      }
    } volume{argv[2]};
    String output;
    const auto execute = [&](const char* input) {
      return founderHistory::checkpoint::command(input, output, volume);
    };
    const char* save = "save 1 SHT4x@ch1/0x44 climate.temperature_c";
    assert(founderApp::setRest(false));
    assert(execute(save) && execute("read 1") && !volume.calls);
    assert(founderApp::setRest(true));
    const auto attempts = testNvs::writeAttempts;
    founderHistory::begin();
    if (!strcmp(mode, "--history-checkpoint-load")) {
      assert(!execute("read 1"));
      JsonDocument doc;
      assert(!deserializeJson(doc, output));
      assert(doc["capture"]["cube_id"] == founderApp::deviceId());
      assert(doc["samples"].size() == 120 && doc["series"].size() == 1);
      auto row = doc["series"][0];
      assert(row["source"] == "SHT4x@ch1/0x44" && row["signal"] == "climate.temperature_c");
      assert(row["values"].size() == 120 && row["values"][119] == 20);
      assert(row["sample_age_ms"][119] == 1200);
      assert(row["values"][64].isNull() && row["sample_age_ms"][64].isNull());
      std::cout << output.c_str() << '\n';
      assert(founderHistory::sensorSeriesJson("SHT4x@ch1/0x44", "climate.temperature_c", "x", "y", output) == 404);
      std::ifstream file(argv[2], std::ios::binary);
      const std::string bytes((std::istreambuf_iterator<char>(file)), {});
      file.close();
      assert(bytes.length() > 5000 && bytes.length() <= 12288 + 12);
      auto reject = [&](const std::string& bad) {
        const auto path = std::string(argv[2]) + ".broken-" + std::to_string(volume.calls);
        volume.path = path.c_str();
        FILE* file = fopen(volume.path, "wbx");
        assert(file && fwrite(bad.data(), 1, bad.size(), file) == bad.size() && fclose(file) == 0);
        assert(execute("read 1") && !output.length());
        volume.path = argv[2];
      };
      for (size_t i : {size_t(0), size_t(4), size_t(8), size_t(100), bytes.size() - 1}) {
        auto corrupt = bytes;
        corrupt[i] ^= 1;
        reject(corrupt);
      }
      reject(bytes.substr(0, 5));
      reject(bytes.substr(0, bytes.length() - 1));
      reject(bytes + "x");
      auto foreign = bytes;
      const size_t id = foreign.find(founderApp::deviceId());
      assert(id != std::string::npos);
      foreign[id] ^= 1;
      const uint32_t updated = founderStorage::bytesChecksum(foreign.data() + 12, foreign.size() - 12);
      memcpy(&foreign[8], &updated, sizeof(updated));
      reject(foreign);
      assert(!execute("read 1"));  // The original survives every damaged copy.
      assert(testNvs::writeAttempts == attempts);
      std::cerr << "Cold checkpoint read retained 120 captures, ages and gaps in " << bytes.size() << " bytes\n";
      return 0;
    }
    assert(execute(save) && !volume.calls);
    for (int i = 0; i < 125; ++i) {
      founderDevices::replaySensorSkew = i == 69 ? -1 : 1200;
      testEpoch += 30;
      nowMs += 30000;
      founderHistory::loop();
    }
    for (const char* bad : {"", "save", "save 1", "save 0 x y", "save 9 x y", "read 0", "read 1 more",
                            "read 10", "save 1 FAN1 actuation.percent", "save 1 x y z", "save 1 x y"}) {
      assert(execute(bad) && !output.length());
    }
    assert(!volume.calls);
    volume.mounted = false;
    assert(execute(save) && volume.calls == 1);
    volume.mounted = true;
    assert(!strcmp(execute(save), "History saved and verified"));
    assert(!execute("read 1"));
    const std::string original = output.c_str();
    testString::reserveLimit = 64;
    assert(execute("read 1") && !output.length());
    assert(execute(save));
    testString::reserveLimit = testString::NoLimit;
    nowMs += 30000;
    founderHistory::loop();
    assert(!strcmp(execute(save), "History slot occupied or write unverified"));
    assert(!execute("read 1") && output.c_str() == original);
    assert(testNvs::writeAttempts == attempts);
    std::cout << "USB history checkpoint: strict slots, Pause, storage and allocation refusal, no NVS writes\n";
    return 0;
  }
  if (!strcmp(mode, "--history-retention") || !strcmp(mode, "--history-retention-load")) {
    const char* key = "founder-app/history-limit";
    const auto check = [&](const char* limit, unsigned active) {
      const auto report = statusJson();
      const auto setting = report["history_retention"];
      assert(setting["limit"] == limit && setting["settings_ok"] == (strcmp(limit, "unverified") != 0));
      assert(setting["daily"] == (active >= 1) && setting["weekly"] == (active >= 2) &&
             setting["monthly"] == (active >= 3));
      assert(testExternalBlocks == 1 + active);
      unsigned index = 0;
      for (auto json : {founderHistory::dailyJson, founderHistory::weeklyJson, founderHistory::monthlyJson}) {
        String body;
        JsonDocument catalog;
        assert(json("", "", body) == 200 && !deserializeJson(catalog, body));
        assert(catalog["available"] == (++index <= active));
        if (index > active) assert(json("FAN1", "actuation.percent", body) == 503);
      }
    };
    if (!strcmp(mode, "--history-retention-load")) {
      check("weekly", 2);
      assert(testExternalAttempts == 3);
      const auto writes = testNvs::writeAttempts;
      for (unsigned i = 0; i < 125; ++i) {
        nowMs += 30000;
        founderHistory::loop();
      }
      assert(testNvs::writeAttempts == writes);
      check("weekly", 2);
      std::cout << "Weekly cap survived cold start. 125 captures made no settings writes\n";
      return 0;
    }
    assert(argc == 3 && !testNvs::data.count(key));
    check("monthly", 3);
    JsonDocument command;
    command["cmd"] = "set_history_retention";
    command["boot_session_id"] = founderApp::bootSession();
    command["confirm"] = true;
    const auto save = [&](const char* expected, const char* limit, bool remote = false) {
      command["expected_limit"] = expected;
      command["limit"] = limit;
      String body;
      serializeJson(command, body);
      return run(body.c_str(), remote);
    };
    assert(founderApp::setRest(false));
    assert(!save("monthly", "daily"));
    assert(founderApp::setRest(true));
    const auto writes = testNvs::writeAttempts;
    assert(!save("monthly", "daily", true));
    assert(!save("weekly", "live"));
    assert(!save("monthly", "yearly"));
    command["confirm"] = 1;
    assert(!save("monthly", "live"));
    command["confirm"] = true;
    command["extra"] = true;
    assert(!save("monthly", "live"));
    command.remove("extra");
    command.remove("boot_session_id");
    assert(!save("monthly", "live"));
    command["boot_session_id"] = founderApp::bootSession();
    assert(save("monthly", "monthly") && testNvs::writeAttempts == writes);
    nowMs += 30000;
    founderHistory::loop();
    String live, after, day, retained;
    assert(founderHistory::liveJson(live) == 200);
    assert(founderHistory::dailyJson("FAN1", "actuation.percent", day) == 200);
    assert(save("monthly", "daily"));
    check("daily", 1);
    assert(founderHistory::dailyJson("FAN1", "actuation.percent", retained) == 200);
    assert(!strcmp(retained.c_str(), day.c_str()));
    assert(save("daily", "live"));
    check("live", 0);
    assert(founderHistory::liveJson(after) == 200 && !strcmp(live.c_str(), after.c_str()));
    testExternalBlockLimit = 2;
    assert(save("live", "monthly"));
    check("monthly", 1);
    testExternalBlockLimit = 4;
    assert(save("monthly", "weekly"));
    check("weekly", 2);
    saveNvs(argv[2]);
    testNvs::failKey = key;
    assert(!save("weekly", "live"));
    check("weekly", 2);
    testNvs::failKey.clear();
    testNvs::failCommitKey = key;
    assert(!save("weekly", "daily"));
    check("unverified", 0);
    testNvs::failCommitKey.clear();
    assert(save("unverified", "weekly"));
    Preferences store;
    assert(store.begin("founder-app", false));
    const auto valid = testNvs::data.at(key);
    const auto reload = [&] {
      const auto attempts = testNvs::writeAttempts;
      founderHistory::loadRetention(store, true);
      founderHistory::begin();
      check("unverified", 0);
      assert(testNvs::writeAttempts == attempts);
    };
    for (unsigned i = 0; i < valid.size(); ++i) {
      testNvs::data[key] = valid;
      testNvs::data[key][i] ^= 1;
      reload();
    }
    testNvs::data[key] = {1, 0xfe, 4, 0xfb};
    reload();
    testNvs::data[key].pop_back();
    reload();
    testNvs::data[key] = valid;
    testNvs::missKeyOnce = key;
    reload();
    testNvs::failReadKey = key;
    reload();
    testNvs::failReadKey.clear();
    assert(!save("monthly", "live") && save("unverified", "daily"));
    check("daily", 1);
    std::cout << "History caps, live continuity, allocation loss, storage faults and repair passed\n";
    return 0;
  }
  if (!strcmp(mode, "--history-capture-timing")) {
    founderHistory::begin();
    assert(statusJson()["history_capture_timing"].isUnbound());
    simulatedTimerOffsetUs = int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
    founderDevices::historyCapacityFixture = true;
    founderDevices::historyCaptureCostUs = 240;
    founderHistory::loop();
    auto status = statusJson();
    assert(status["history_capture_timing"]["capture_count"] == 1);
    assert(status["history_capture_timing"]["last_capture_us"] == 240);
    assert(status["history_capture_timing"]["last_omitted_samples"] == 1 &&
           status["history_capture_timing"]["omitted_samples_total"] == 1);
    founderDevices::historyCapacityFixture = false;
    assert(status["history_capture_timing"]["max_capture_us"] == 240);
    ++nowMs;
    founderDevices::historyCaptureCostUs = 120;
    founderHistory::loop();
    assert(statusJson()["history_capture_timing"]["capture_count"] == 1);
    nowMs += 30000;
    founderHistory::loop();
    status = statusJson();
    assert(status["history_capture_timing"]["capture_count"] == 2);
    assert(status["history_capture_timing"]["last_capture_us"] == 120);
    assert(status["history_capture_timing"]["last_omitted_samples"] == 0 &&
           status["history_capture_timing"]["omitted_samples_total"] == 1);
    assert(status["history_capture_timing"]["max_capture_us"] == 240);
    founderHistory::begin();
    assert(statusJson()["history_capture_timing"].isUnbound());
    std::cout << "Founder history timing records captures independently of HTTP and resets on boot\n";
    return 0;
  }
  if (optionalStartup) {
    const auto original = testNvs::data;
    const auto baseline = statusJson();
    assert(baseline["settings_ok"] == true && baseline["healthy"] == true);
    assert(baseline["oled_present"] == false && baseline["time_synced"] == false);
    assert(baseline["rest_mode"]["enabled"] == true && baseline["outputs_ready"] == true);
    assert(baseline["devices"].size() == 0);
    assert(baseline["optional_settings_checks"]["climate_inputs"] == false);
    assert(baseline["optional_settings_checks"]["targets"] == false);
    assert(baseline["virtual_climate"]["input_mode"] == "auto");
    assert(baseline["targets"]["temperature_c"] == 23 && baseline["targets"]["humidity_pct"] == 65);
    assert(founderApp::setRest(false));
    assert(founderApp::setRest(true));
    assert(testNvs::data["founder-app/climate-inputs"] == original.at("founder-app/climate-inputs"));
    assert(testNvs::data["founder-app/targets"] == original.at("founder-app/targets"));
    testNvs::failKey = "founder-app/climate-inputs";
    assert(!run(R"({"cmd":"set_climate_inputs","mode":"auto"})"));
    assert(statusJson()["optional_settings_checks"]["climate_inputs"] == false);
    testNvs::failKey.clear();
    assert(run(R"({"cmd":"set_climate_inputs","mode":"auto"})"));
    assert(run(R"({"cmd":"set_targets","temperature_c":24,"humidity_pct":60})"));
    const auto repaired = statusJson();
    assert(repaired["optional_settings_checks"]["climate_inputs"] == true);
    assert(repaired["optional_settings_checks"]["targets"] == true);
    assert(repaired["targets"]["temperature_c"] == 24 && repaired["rest_mode"]["enabled"] == true);
    founderApp::settingsBegin();
    const auto reloaded = statusJson();
    assert(reloaded["optional_settings_checks"]["climate_inputs"] == true);
    assert(reloaded["optional_settings_checks"]["targets"] == true);
    assert(reloaded["targets"]["temperature_c"] == 24);
    const char* targetKey = "founder-app/targets";
    const auto checked = testNvs::data.at(targetKey);
    assert(checked.size() == 16 && checked.front() == 2);
    testNvs::missKeyOnce = targetKey;
    founderApp::settingsBegin();
    assert(statusJson()["optional_settings_checks"]["targets"] == false);
    assert(statusJson()["settings_ok"] == true && testNvs::data.at(targetKey) == checked);
    founderApp::settingsBegin();
    assert(statusJson()["optional_settings_checks"]["targets"] == true && getTargetTemp() == 24);
    for (size_t offset = 0; offset < checked.size(); ++offset) {
      auto damaged = checked;
      damaged[offset] ^= 1;
      testNvs::data[targetKey] = damaged;
      founderApp::settingsBegin();
      const auto invalid = statusJson();
      assert(invalid["optional_settings_checks"]["targets"] == false);
      assert(invalid["targets"]["temperature_c"] == 23 && invalid["targets"]["humidity_pct"] == 65);
      assert(testNvs::data.at(targetKey) == damaged);
    }
    auto legacy = checked;
    legacy.resize(12);
    testNvs::data[targetKey] = legacy;  // Truncating a checked record cannot turn it into version 1.
    founderApp::settingsBegin();
    assert(statusJson()["optional_settings_checks"]["targets"] == false);
    legacy[0] = 1;
    testNvs::data[targetKey] = legacy;
    founderApp::settingsBegin();
    const auto migrated = statusJson();
    assert(migrated["optional_settings_checks"]["targets"] == true);
    assert(migrated["targets"]["temperature_c"] == 24 && migrated["targets"]["humidity_pct"] == 60);
    assert(testNvs::data.at(targetKey) == legacy);
    testNvs::failKey = targetKey;
    assert(!run(R"({"cmd":"set_targets","temperature_c":25,"humidity_pct":61})"));
    assert(testNvs::data.at(targetKey) == legacy && statusJson()["targets"]["temperature_c"] == 24);
    testNvs::failKey.clear();
    assert(run(R"({"cmd":"set_targets","temperature_c":24,"humidity_pct":60})"));
    assert(testNvs::data.at(targetKey) == checked);
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == targetKey) testNvs::data.at(key) = checked;
    };
    assert(!run(R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":64})"));
    testNvs::afterWrite = {};
    assert(statusJson()["optional_settings_checks"]["targets"] == false && getTargetTemp() == 24);
    assert(run(R"({"cmd":"set_targets","temperature_c":24,"humidity_pct":60})"));
    assert(statusJson()["optional_settings_checks"]["targets"] == true);
    const std::string reset = std::string(R"({"cmd":"reset_climate_targets","boot_session_id":")") +
        founderApp::bootSession() + R"(","expected_targets":{"temperature_c":24,"humidity_pct":60}})";
    assert(!run(reset.c_str(), true));
    assert(!run(R"({"cmd":"reset_climate_targets","expected_targets":{"temperature_c":24,"humidity_pct":60}})"));
    assert(founderApp::setRest(false) && !run(reset.c_str()) && founderApp::setRest(true));
    const auto beforeReset = testNvs::data;
    testNvs::failKey = targetKey;
    assert(!run(reset.c_str()) && testNvs::data == beforeReset && getTargetTemp() == 24);
    testNvs::failKey.clear();
    assert(run(reset.c_str()) && !run(reset.c_str()));
    auto afterReset = testNvs::data;
    afterReset[targetKey] = beforeReset.at(targetKey);
    assert(afterReset == beforeReset);
    founderApp::settingsBegin();
    assert(getTargetTemp() == 23 && getTargetHum() == 65 && restMode_isEnabled());
    const std::string repair = std::string(R"({"cmd":"repair_fan_policy","fan":2,"boot_session_id":")") +
        founderApp::bootSession() + R"("})";
    assert(!run(repair.c_str()));
    assert(founderApp::setRest(false));
    policyHealthy[1] = false;
    assert(!run(repair.c_str()));
    assert(founderApp::setRest(true));
    const auto failedFan = statusJson();
    assert(failedFan["settings_checks"]["fan"] == false && failedFan["fan_policy_checks"]["FAN1"] == true);
    assert(failedFan["fan_policy_checks"]["FAN2"] == false && !founderApp::setRest(false));
    assert(!run(repair.c_str(), true) && !run(R"({"cmd":"repair_fan_policy","fan":2})"));
    testNvs::failKey = "founder-app/operation";
    assert(!run(repair.c_str()) && !policyHealthy[1]);
    testNvs::failKey.clear();
    failPolicyRepair = true;
    assert(!run(repair.c_str()) && !policyHealthy[1]);
    failPolicyRepair = false;
    assert(run(repair.c_str()) && policyHealthy[1] && restMode_isEnabled() && !run(repair.c_str()));
    assert(!statusJson()["fan_policy_checks"].is<JsonObject>());
    std::cout << "Founder optional startup checks isolate and repair corrupt display preferences\n";
    return 0;
  }
  if (!strcmp(mode, "--manual-time")) {
    const auto stored = testNvs::data;
    const unsigned writes = outputDriverWrites;
    constexpr char request[] = R"({"cmd":"set_manual_time","epoch_s":1796284800})";
    assert(!run(request));
    manualClockAllowed = true;
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":"1796284800"})"));
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":0})"));
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284800,"expires_at_s":1800000030,"cmd_id":"remote-clock"})", true));
    assert(!manualClockSet && testNvs::data == stored && outputDriverWrites == writes);
    assert(run(request));
    const auto status = statusJson();
    assert(status["time_source"] == "manual" && status["epoch_s"] == 1796284800 &&
           status["manual_time_available"] == true && status["manual_time_rtc_available"] == false);
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284900,"write_rtc":true})"));
    assert(manualRtcWrites == 0 && testEpoch == 1796284800);
    manualRtcPresent = true;
    assert(statusJson()["manual_time_rtc_available"] == true);
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284900,"write_rtc":1})"));
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284900,"write_rtc":true,"expires_at_s":1800000030,"cmd_id":"remote-rtc"})", true));
    assert(manualRtcWrites == 0);
    manualRtcWorks = false;
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284900,"write_rtc":true})"));
    assert(manualRtcWrites == 1 && testEpoch == 1796284800);
    manualRtcWorks = true;
    assert(run(R"({"cmd":"set_manual_time","epoch_s":1796284900,"write_rtc":true})"));
    assert(manualRtcWrites == 2 && testEpoch == 1796284900);
    assert(restMode_isEnabled() && testNvs::data == stored && outputDriverWrites == writes);
    assert(founderApp::setRest(false));
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":1796284999,"write_rtc":true})"));
    assert(manualRtcWrites == 2 && testEpoch == 1796284900);
    std::cout << "Founder manual clock checks Pause, remote policy and explicit verified hardware write\n";
    return 0;
  }
  if (!strcmp(mode, "--command-assignment")) {
    assert(run(rebootConfig));
    JsonDocument changed;
    assert(!deserializeJson(changed, rebootConfig));
    changed["expected_revision"] = 1;
    changed["equipment"][0]["output"] = "OUT12_2";
    changed["equipment"][0]["voltage"] = 12;
    changed["equipment"][0]["max_daily_runtime_ms"] = 500;
    String body;
    serializeJson(changed, body);
    assert(run(body.c_str()) && founderEquipment::localRevision() == 2 && founderApp::setRest(false));
    nowMs = 600000;
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    const std::string start = std::string(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"p1",)") +
                              R"("cmd_id":"r1","expires_at_s":1800000010,"boot_session_id":")" +
                              founderApp::bootSession() + R"(","expected_revision":)";
    for (bool remote : {false, true}) {
      for (const char* stale : {"1", "3", "null", "true", "\"2\""}) {
        String response;
        assert(!founderApp::command((start + stale + "}").c_str(), response, remote));
        assert(std::string(response.c_str()).find("EQUIPMENT_REVISION") != std::string::npos);
      }
    }
    assert(!run(R"({"cmd":"set_device","id":"dev2","percent":50,"expected_revision":1})"));
    assert(outputDriverWrites == writes && testNvs::data == stored);
    // The corrected MQTT command can still use its original command and event IDs.
    assert(run((start + "2}").c_str(), true));
    assert(!founderOutputs::applied(1) && founderOutputs::remainingMs(2) == 100);
    assert(run(R"({"cmd":"stop_device","id":"dev1","expected_revision":1})"));
    assert(!founderOutputs::applied(2));
    assert(run(R"({"cmd":"set_device","id":"dev2","percent":50,"expected_revision":2})"));
    assert(run(R"({"cmd":"stop_all"})") && restMode_isEnabled());
    return 0;
  }
  if (!strcmp(mode, "--command-id-shape")) {
    assert(run(rebootConfig) && founderApp::setRest(false));
    nowMs = 600000;
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    const std::string pulse =
        R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"checked-id")";
    for (const auto* value : {"null", "\"\"", "\"   \"", "\"x\\ty\"", "1", "false", "\"x\\u0000y\""}) {
      String reply;
      assert(!founderApp::command((pulse + ",\"cmd_id\":" + value + "}").c_str(), reply, false));
      assert(strstr(reply.c_str(), "COMMAND_ID"));
      assert(outputDriverWrites == writes && testNvs::data == stored);
    }
    assert(!run(R"({"cmd":"set_device","id":"dev2","percent":50,"cmd_id":""})"));
    assert(!run(R"({"cmd":"test_output","output":"OUT12_2","state":true,"cmd_id":null})"));
    const std::string remote = pulse + R"(,"cmd_id":"   ","expires_at_s":1800000010,"boot_session_id":")" +
                               founderApp::bootSession() + R"("})";
    assert(!run(remote.c_str(), true));
    assert(outputDriverWrites == writes && testNvs::data == stored);
    const std::string command = pulse + R"(,"cmd_id":"checked-\u00e4"})";
    assert(run(command.c_str()));
    assert(founderOutputs::remainingMs(1) == 100);
    assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
    String reply;
    assert(!founderApp::command(command.c_str(), reply, false));
    assert(strstr(reply.c_str(), "COMMAND_DUPLICATE"));
    assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"unnamed"})"));
    assert(run(R"({"cmd":"stop_all","cmd_id":null})") && restMode_isEnabled());
    assert(!run(R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":null})") && restMode_isEnabled());
    return 0;
  }
  if (!strcmp(mode, "--command-deadline-shape")) {
    assert(run(rebootConfig) && founderApp::setRest(false));
    nowMs = 600000;
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    const std::string pulse =
        R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"deadline","cmd_id":"checked")";
    for (const auto* value : {"null", "0", "-1", "false", "1.5", "\"1800000010\"", "4294967296"}) {
      String reply;
      assert(!founderApp::command((pulse + ",\"expires_at_s\":" + value + "}").c_str(), reply, false));
      assert(strstr(reply.c_str(), "COMMAND_DEADLINE"));
      assert(outputDriverWrites == writes && testNvs::data == stored);
    }
    // Invalid fields consume neither the local command ID nor the pump event.
    assert(run((pulse + R"(,"expires_at_s":1800000010})").c_str()));
    assert(founderOutputs::remainingMs(1) == 100);
    assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
    assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"unstamped"})"));
    return 0;
  }
  if (!strcmp(mode, "--command-demand-types")) {
    assert(run(rebootConfig) && founderApp::setRest(false));
    nowMs = 600000;
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    const std::string remote = std::string(R"({"cmd":"run_device","id":"dev1","cmd_id":"typed",)") +
                               R"("expires_at_s":1800000010,"boot_session_id":")" + founderApp::bootSession() + R"(",)";
    for (const auto* fields : {
             R"("runtime_ms":100)", R"("event_id":"typed")", R"("runtime_ms":"100","event_id":"typed")",
             R"("runtime_ms":0,"event_id":"typed")", R"("runtime_ms":-1,"event_id":"typed")",
             R"("runtime_ms":1.5,"event_id":"typed")", R"("runtime_ms":100,"event_id":"  ")",
             R"("runtime_ms":100,"event_id":"typed\u0000suffix")", R"("runtime_ms":100,"event_id":false)"}) {
      assert(!run((remote + fields + "}").c_str(), true));
    }
    const std::string level = R"({"cmd":"set_device","id":"dev2","cmd_id":"level",)";
    for (const auto* fields : {R"("state":null)", R"("state":1)", R"("percent":true)", R"("percent":"50")",
                               R"("percent":-1)", R"("percent":101)"}) {
      assert(!run((level + fields + "}").c_str()));
    }
    assert(outputDriverWrites == writes && testNvs::data == stored);
    // No malformed packet may poison the command ID of a corrected request.
    assert(run((remote + R"("runtime_ms":100,"event_id":"typed"})").c_str(), true));
    assert(founderOutputs::remainingMs(1) == 100);
    assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
    assert(run((level + R"("percent":40})").c_str()));
    return 0;
  }
  if (!strcmp(mode, "--command-output-shape")) {
    assert(run(rebootConfig) && founderApp::setRest(false));
    nowMs = 600000;
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    for (const auto* invalid : {
             R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"shape","state":false})",
             R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"shape","percent":0})",
             R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"shape","output":"OUT12_2"})",
             R"({"cmd":"set_device","id":"dev2","state":false,"percent":50})",
             R"({"cmd":"set_device","id":"dev2","runtime_ms":100,"percent":50})",
             R"({"cmd":"test_output","output":"OUT12_2","state":true,"percent":0})",
             R"({"cmd":"test_output","output":"OUT12_2","state":true,"runtime_ms":100})",
             R"({"cmd":"test_output","output":"OUT12_2\u0000suffix","state":true})",
             R"({"cmd":"test_output","output":"OUT12_2","id":"dev1","state":true})"}) {
      assert(!run(invalid));
      assert(outputDriverWrites == writes && testNvs::data == stored);
    }
    std::string command = std::string(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"shape",)") +
                          R"("cmd_id":"shape-1","expires_at_s":1800000010,"boot_session_id":")" +
                          founderApp::bootSession() + '"';
    assert(!run((command + R"(,"state":null})").c_str(), true));
    assert(outputDriverWrites == writes && testNvs::data == stored);
    assert(run((command + "}").c_str(), true));
    assert(founderOutputs::remainingMs(1) == 100);
    assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
    assert(!founderOutputs::applied(1));
    assert(run(R"({"cmd":"set_device","id":"dev2","percent":50})"));
    assert(run(R"({"cmd":"test_output","output":"OUT12_2","state":true})"));
    assert(run(R"({"cmd":"stop_all"})") && restMode_isEnabled());
    return 0;
  }
  if (!strcmp(mode, "--command-json-shape")) {
    const auto stored = testNvs::data;
    String response;
    founderApp::CommandReceipt receipt;
    assert(!founderApp::command(R"({"cmd_id":"rejected"})", response, true, &receipt));
    assert(receipt.hasId && !strcmp(receipt.id, "rejected"));
    for (const char* invalid : {
             R"({"cmd":"set_rest_mode","enabled":true,"enabled":false,"cmd_id":"json-shape"})",
             R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"json-shape","\u0063md":"stop_all"})",
             R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"json-shape","extra":{"x":0,"x":1}})",
             R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"json-shape","extra":"\uD800"})",
             R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"json-shape","extra":01})",
             R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"one","cmd_id":"two"})",
             R"({'cmd':'set_rest_mode','enabled':false,'cmd_id':'json-shape'})",
         }) {
      assert(!founderApp::command(invalid, response, true, &receipt));
      assert(!receipt.hasId && !*receipt.id);
      assert(response == R"({"ok":false,"message":"Invalid command JSON","error":"COMMAND_JSON"})");
      assert(restMode_isEnabled() && testNvs::data == stored);
    }
    assert(!founderApp::command(R"({"cmd":"stop_all","cmd_id":"fixture\u0000suffix"})",
                                response, true, &receipt));
    assert(!receipt.hasId && !*receipt.id && testNvs::data == stored);
    assert(founderApp::command(" \n{\"cmd\":\"set_rest_mode\",\"enabled\":false,\"cmd_id\":\"json-shape\"}\t\r\n",
                               response, false, &receipt));
    assert(receipt.hasId && !strcmp(receipt.id, "json-shape"));
    assert(!restMode_isEnabled());
    std::cout << "Founder command JSON shape and duplicate keys checked before dispatch\n";
    return 0;
  }
  if (!strcmp(mode, "--boot-nvs")) {
    assert(testBootStatsCalls == 1);
    const auto data = testNvs::data;
    testBootStats = {630, 0, 630, 16};
    for (unsigned n = 0; n < 5; ++n) {
      const auto status = statusJson();
      const auto counters = status["boot_nvs"];
      const auto records = status["pump_records"];
      assert(records.size() == 3);
      for (const auto* key : {"manual_events", "scheduled_runs", "pump_budget"})
        assert(records[key].size() == 2 && records[key][0] == 0 && records[key][1] == 0);
      assert(counters.size() == 4 && counters["used_entries"] == 300 && counters["total_entries"] == 630 &&
             counters["free_entries"] == 330 && counters["namespace_count"] == 12);
    }
    JsonDocument telemetry;
    assert(!deserializeJson(telemetry, founderApp::status(founderApp::StatusView::Mqtt)));
    assert(telemetry["boot_nvs"].isUnbound() && testBootStatsCalls == 1 && data == testNvs::data);
    assert(telemetry["pump_records"].isUnbound());
    founderApp::bootSafetyBegin("POWER_ON");
    assert(testBootStatsCalls == 2 && statusJson()["boot_nvs"]["free_entries"] == 0);
    for (auto stats : {nvs_stats_t{}, nvs_stats_t{631, 0, 630, 1}, nvs_stats_t{1, 630, 630, 1},
                       nvs_stats_t{1, 0, 630, 2}, nvs_stats_t{1, SIZE_MAX, 630, 0}}) {
      testBootStats = stats;
      founderApp::bootSafetyBegin("POWER_ON");
      const auto status = statusJson();
      assert(!status["boot_nvs"].isUnbound() && status["boot_nvs"].isNull());
    }
    testBootStats = {100, 530, 630, 8};
    testBootStatsError = -1;
    founderApp::bootSafetyBegin("POWER_ON");
    assert(statusJson()["boot_nvs"].isNull());
    testBootStatsError = 0;
    founderApp::bootSafetyBegin("POWER_ON");
    assert(statusJson()["boot_nvs"]["free_entries"] == 530 && testBootStatsCalls == 9);
    std::cout << "Founder NVS: boot-only snapshot, bounds, SDK error and MQTT omission passed\n";
    return 0;
  }
  if (!strcmp(mode, "--command-boot-session")) {
    const auto localStatus = statusJson();
    const std::string beforeBoot = localStatus["boot_session_id"] | "";
    assert(beforeBoot.size() == 16);
    assert(localStatus["mqtt"]["host"] == "bench-broker.example" &&
           localStatus["ip"] == wifiOTA_getIP());
    JsonDocument telemetry;
    assert(!deserializeJson(telemetry, founderApp::status(founderApp::StatusView::Mqtt)));
    assert(telemetry["ip"].isUnbound() && telemetry["ota_hostname"].isUnbound() &&
           telemetry["mqtt"]["host"].isUnbound());
    assert(telemetry["cube_id"] == localStatus["cube_id"] &&
           telemetry["boot_session_id"] == beforeBoot &&
           telemetry["equipment_revision"] == localStatus["equipment_revision"] &&
           telemetry["mqtt"]["connected"] == false);
    founderApp::bootSafetyBegin("POWER_ON");
    founderApp::settingsBegin();
    founderOutputs::begin();
    const std::string afterBoot = statusJson()["boot_session_id"] | "";
    assert(afterBoot.size() == 16 && afterBoot != beforeBoot && restMode_isEnabled());
    JsonDocument command;
    command["cmd"] = "set_rest_mode";
    command["enabled"] = false;
    command["cmd_id"] = "boot-pinned";
    command["expires_at_s"] = testEpoch + 10;
    const auto submit = [&] {
      String body, reply;
      serializeJson(command, body);
      return founderApp::command(body, reply, true);
    };
    const auto stored = testNvs::data;
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["boot_session_id"] = beforeBoot;
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["boot_session_id"] = std::string(afterBoot).append(1, '\0');
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["boot_session_id"] = nullptr;
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["boot_session_id"] = afterBoot;
    const auto currentRevision = founderEquipment::localRevision();
    command["expected_revision"] = currentRevision + 1;
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["expected_revision"] = nullptr;
    assert(!submit() && restMode_isEnabled() && testNvs::data == stored);
    command["expected_revision"] = currentRevision;
    assert(submit() && !restMode_isEnabled());
    command["cmd"] = "stop_all";
    command["cmd_id"] = "boot-unpinned-stop";
    command.remove("boot_session_id");
    command["expected_revision"] = currentRevision + 1;
    assert(submit() && restMode_isEnabled());
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5},{"id":"dev2","profile":"switch","name":"Light","output":"OUT12_1","voltage":12},{"id":"dev3","profile":"fan_0_10v","name":"Analog fan","output":"0_10V_OUT_1"}],"fan_ports":[{"enabled":true,"name":"PWM fan"},{"enabled":false,"name":"Unused"}]})"));
    assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
    nowMs = 600000;
    const auto checkBootRequired = [&](const char* payload) {
      assert(!deserializeJson(command, payload));
      command["expires_at_s"] = testEpoch + 20;
      const auto storedBefore = testNvs::data;
      const auto writes = outputDriverWrites;
      assert(!submit());
      command["boot_session_id"] = beforeBoot;
      assert(!submit() && testNvs::data == storedBefore && outputDriverWrites == writes);
      command["boot_session_id"] = afterBoot;
      assert(submit());
    };
    checkBootRequired(R"({"cmd":"set_device","cmd_id":"switch","id":"dev2","state":true})");
    assert(founderOutputs::applied(0) == 100);
    checkBootRequired(R"({"cmd":"set_device","cmd_id":"analog","id":"dev3","percent":40})");
    assert(founderOutputs::applied(3) == 40);
    checkBootRequired(R"({"cmd":"set_fan_manual","cmd_id":"pwm","fan":1,"percent":30})");
    assert(manualFans[0] == 30);
    checkBootRequired(R"({"cmd":"run_device","cmd_id":"pulse","id":"dev1","runtime_ms":100,"event_id":"boot-test"})");
    assert(founderOutputs::applied(1) == 100);
    assert(run(R"({"cmd":"stop_device","cmd_id":"device-stop","id":"dev1","expires_at_s":1800000010})", true));
    assert(founderOutputs::applied(1) == 0);
    assert(run(R"({"cmd":"set_fan_manual","cmd_id":"fan-stop","fan":1,"percent":0,"expires_at_s":1800000010})", true));
    assert(manualFans[0] == 0);
    checkBootRequired(R"({"cmd":"set_rtc_config","cmd_id":"rtc","enabled":true})");
    std::cout << "Founder MQTT boot binding and unbound stop compatibility passed\n";
    return 0;
  }
  if (!strcmp(mode, "--pulse-write-clock")) {
    assert(argc == 3);
    const std::string scenario = argv[2];
    const bool budget = scenario == "midnight" || scenario == "lost" || scenario == "group" ||
                        scenario == "budget-backward";
    const bool group = scenario == "group";
    const bool remote = scenario == "expired" || scenario == "backward";
    JsonDocument config;
    assert(!deserializeJson(config, rebootConfig));
    if (budget) config["equipment"][0]["max_daily_runtime_ms"] = 1000;
    String setup;
    serializeJson(config, setup);
    assert(run(setup.c_str()) && founderApp::setRest(false));
    nowMs = 600000;
    JsonDocument packet;
    if (group) {
      assert(!deserializeJson(packet, R"({"cmd":"apply_actions","expected_revision":1,"actions":[
          {"kind":"level","targets":["FAN1"],"percent":40},
          {"kind":"pulse","targets":["dev1"],"runtime_ms":500,"event_id":"late"}]})"));
    } else {
      assert(!deserializeJson(packet, R"({"cmd":"run_device","id":"dev1","runtime_ms":500,"event_id":"late"})"));
    }
    packet["boot_session_id"] = founderApp::bootSession();
    if (scenario == "midnight") testEpoch = (testEpoch / 86400 + 1) * 86400 - 1;
    if (remote || group || scenario == "local" || scenario == "within") {
      packet["cmd_id"] = "deadline";
      packet["expires_at_s"] = testEpoch + 2;
    }
    const auto stamp = testEpoch;
    bool changed = false;
    const auto before = highWrites[founder::OUTPUTS[1].pin];
    testNvs::afterWrite = [&](const std::string& key) {
      if (key != (budget ? "founder-devices/pump-budget" : "founder-devices/events")) return;
      changed = true;
      if (scenario == "lost") clockReady = false;
      else if (scenario == "backward" || scenario == "budget-backward") --testEpoch;
      else testEpoch += scenario == "midnight" || scenario == "within" ? 1 : 2;
    };
    String body;
    serializeJson(packet, body);
    const bool accepted = run(body.c_str(), remote);
    testNvs::afterWrite = {};
    assert(changed);
    if (scenario == "within") {
      assert(accepted && founderOutputs::applied(1) == 100);
      return 0;
    }
    assert(!accepted && !founderOutputs::applied(1) && highWrites[founder::OUTPUTS[1].pin] == before);
    if (group) assert(restMode_isEnabled() && !manualFans[0]);
    testEpoch = stamp;
    clockReady = true;
    if (budget) assert(statusJson()["equipment"][0]["runtime_budget_reserved_ms"] == 500);
    founderEquipment::begin();
    if (group) assert(founderApp::setRest(false));
    assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":500,"event_id":"late"})"));
    assert(highWrites[founder::OUTPUTS[1].pin] == before);
    return 0;
  }
  if (!strcmp(mode, "--manual-actions")) {
    JsonDocument config;
    assert(!deserializeJson(config, rebootConfig));
    config["equipment"][0]["max_daily_runtime_ms"] = 1000;
    auto outlet = config["equipment"].add<JsonObject>();
    outlet["id"] = "dev3";
    outlet["profile"] = "switch";
    outlet["name"] = "Outlet";
    outlet["output"] = "OUT12_2";
    outlet["voltage"] = 12;
    String configBody;
    serializeJson(config, configBody);
    assert(run(configBody.c_str()));
    assert(founderApp::setRest(false));
    JsonDocument packet;
    packet["cmd"] = "apply_actions";
    packet["boot_session_id"] = founderApp::bootSession();
    packet["expected_revision"] = 1;
    packet["expires_at_s"] = testEpoch + 60;
    unsigned serial = 0;
    const auto body = [&](const char* actions) {
      JsonDocument input;
      assert(!deserializeJson(input, actions));
      packet["actions"].set(input.as<JsonArrayConst>());
      packet["cmd_id"] = std::string("group-") + std::to_string(++serial);
      String value;
      serializeJson(packet, value);
      return value;
    };
    const auto reject = [&](const char* actions, bool remote = false) {
      const auto writes = outputDriverWrites;
      const auto attempts = testNvs::writeAttempts;
      const auto paused = restMode_isEnabled();
      assert(!run(body(actions).c_str(), remote));
      assert(outputDriverWrites == writes && testNvs::writeAttempts == attempts && restMode_isEnabled() == paused);
    };
    const auto mixed = R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":600,"event_id":"water"},
                         {"kind":"level","targets":["FAN1","dev2"],"percent":40},
                         {"kind":"switch","targets":["dev3"],"state":true}])";
    const auto stop = R"([{"kind":"stop","targets":["dev2","dev1","FAN1","dev3"]}])";
    reject(mixed);  // pump startup lock rejects even the other members
    nowMs = 600000;
    reject(mixed, true);
    clockReady = false;
    reject(mixed);
    clockReady = true;
    packet["boot_session_id"] = "0000000000000000";
    reject(mixed);
    packet["boot_session_id"] = founderApp::bootSession();
    packet["expected_revision"] = 0;
    reject(mixed);
    packet["expected_revision"] = 1;
    packet["expires_at_s"] = testEpoch;
    reject(mixed);
    packet["expires_at_s"] = testEpoch + 61;
    reject(mixed);
    packet["expires_at_s"] = testEpoch + 60;
    packet["start_plans"] = true;
    reject(mixed);
    packet.remove("start_plans");
    const auto inFlight = founderApp::operationGeneration();
    assert(founderApp::setRest(true));
    reject(mixed);
    assert(founderApp::setRest(false));
    String reply;
    assert(!founderApp::httpCommand(body(mixed), reply, inFlight));
    assert(strstr(reply.c_str(), "CONTROL_CHANGED"));
    reject("[]");
    reject(R"([{"kind":"level","targets":["FAN1","FAN1"],"percent":25}])");
    reject(R"([{"kind":"level","targets":["dev2"],"percent":30},{"kind":"stop","targets":["dev2"]}])");
    reject(R"([{"kind":"level","targets":["dev2","FAN2"],"percent":45}])");
    reject(R"([{"kind":"level","targets":["dev2","dev3"],"percent":80}])");
    reject(R"([{"kind":"level","targets":["dev1"],"percent":10}])");
    reject(R"([{"kind":"level","targets":["FAN1"],"percent":101}])");
    reject(R"([{"kind":"switch","targets":["dev3"],"state":1}])");
    reject(R"([{"kind":"stop","targets":["OUT12_2"]}])");
    reject(R"([{"kind":"stop","targets":["dev3\u0000x"]}])");
    reject(R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":1001,"event_id":"water"}])");
    simulatedFanFault = true;
    reject(mixed);
    simulatedFanFault = false;
    testEpoch += 61;
    packet["expires_at_s"] = testEpoch + 60;
    reject(R"([{"kind":"level","targets":["FAN1"],"percent":10,"extra":0}])");
    reject(R"([{"kind":"stop","targets":[]}])");
    reject(R"([{"kind":"pulse","targets":["dev1","dev3"],"runtime_ms":1,"event_id":"water"}])");
    reject(R"([{"kind":"stop","targets":["dev1","dev2","dev3","dev4","dev5","FAN1","FAN2","extra"]}])");
    reject(R"([{"kind":"stop","targets":["FAN1"]},1,2,3,4,5,6,7])");
    reject(R"([{"kind":"run_device","targets":["dev1"],"runtime_ms":100,"event_id":"water"}])");
    reject(R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":100,"event_id":""}])");
    const auto original = body(mixed);
    assert(run(original.c_str()));
    assert(founderOutputs::applied(2) == 100 && founderOutputs::applied(3) == 40 &&
           founderOutputs::applied(1) == 100 && manualFans[0] == 40);
    reject(R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":50,"event_id":"busy"}])");
    assert(run(body(stop).c_str()));
    for (unsigned i = 0; i < 5; ++i) assert(!founderOutputs::applied(i));
    assert(!manualFans[0]);
    for (unsigned i = 0; i < 17; ++i) {
      const std::string other = R"({"cmd":"stop_device","id":"dev3","cmd_id":"other-)" + std::to_string(i) + R"("})";
      assert(run(other.c_str()));
    }
    const auto writes = outputDriverWrites;
    assert(!run(original.c_str()) && writes == outputDriverWrites);
    reject(R"([{"kind":"level","targets":["FAN1"],"percent":50},
              {"kind":"pulse","targets":["dev1"],"runtime_ms":50,"event_id":"water"}])");
    reject(R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":401,"event_id":"budget"}])");
    // A journal error after continuous demands must park every member.
    testNvs::failKey = "founder-devices/events";
    const auto failure = body(R"([{"kind":"pulse","targets":["dev1"],"runtime_ms":100,"event_id":"failure"},
                                {"kind":"level","targets":["FAN1","dev2"],"percent":35}])");
    const auto positives = positiveFanWrites;
    assert(!founderApp::command(failure, reply));
    assert(strstr(reply.c_str(), "ACTION_FAILED") && positiveFanWrites == positives + 1);
    assert(restMode_isEnabled() && !manualFans[0]);
    for (unsigned i = 0; i < 5; ++i) assert(!founderOutputs::applied(i));
    testNvs::failKey.clear();
    assert(founderApp::setRest(false));
    assert(!run(failure.c_str()));
    assert(founderApp::setRest(true));
    const std::string clear = R"({"cmd":"reset_equipment","confirm":true,"expected_revision":1,"boot_session_id":")"
                              + std::string(founderApp::bootSession()) + R"("})";
    assert(run(clear.c_str()));
    assert(founderApp::setRest(false));
    reject(mixed);  // old membership
    packet["expected_revision"] = 2;
    reject(stop);   // missing targets at the new revision
    assert(founderApp::setRest(true));
    assert(run(R"({"cmd":"configure_equipment","expected_revision":2,"equipment":[{"id":"dev1",
                   "profile":"light_switch","name":"Scheduled","output":"OUT12_1","voltage":12,
                   "plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}],
                   "fan_ports":[{"enabled":true,"name":"Manual"},{"enabled":false,"name":"Unused"}]})"));
    assert(founderApp::setRest(false));
    packet["expected_revision"] = 3;
    testEpoch += 61;
    packet["expires_at_s"] = testEpoch + 60;
    reject(R"([{"kind":"level","targets":["FAN1"],"percent":40},{"kind":"stop","targets":["dev1"]}])");
    assert(!manualFans[0]);
    std::cout << "Local action groups: scope, typed members, overlap, replay, budget and partial failure passed\n";
    return 0;
  }
  if (!strcmp(mode, "--mqtt-output-replay")) {
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"switch","name":"Light","output":"OUT12_1","voltage":12}]})"));
    assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
    const std::string boot = statusJson()["boot_session_id"] | "";
    JsonDocument packet;
    packet["cmd"] = "set_device";
    packet["id"] = "dev1";
    packet["state"] = true;
    packet["boot_session_id"] = boot;
    const auto sendOutput = [&](const std::string& id, uint32_t expiry) {
      packet["cmd_id"] = id;
      packet["expires_at_s"] = expiry;
      String body, reply;
      serializeJson(packet, body);
      founderApp::CommandReceipt receipt;
      const bool ok = founderApp::command(body, reply, true, &receipt);
      assert(receipt.hasId && id == receipt.id);
      return ok;
    };
    const uint32_t start = testEpoch;
    const uint32_t deadline = start + 60;
    assert(!sendOutput("first", deadline + 1));
    assert(sendOutput("first", deadline));
    assert(founderOutputs::applied(0) == 100);

    // Other requests can evict the ordinary 16-entry recent-ID cache.
    for (unsigned i = 0; i < 17; ++i) {
      const std::string stop = "{\"cmd\":\"stop_device\",\"id\":\"dev1\",\"cmd_id\":\"stop-" +
                               std::to_string(i) + "\"}";
      assert(run(stop.c_str()));
    }
    const auto writesBeforeReplay = outputDriverWrites;
    assert(!sendOutput("first", deadline));
    assert(founderOutputs::applied(0) == 0 && outputDriverWrites == writesBeforeReplay);

    for (unsigned i = 1; i < 16; ++i) {
      assert(sendOutput("output-" + std::to_string(i), deadline));
    }
    assert(run(R"({"cmd":"stop_device","id":"dev1","cmd_id":"remote-stop","expires_at_s":1800000010})", true));
    assert(founderOutputs::applied(0) == 0);
    assert(!sendOutput("after-expiry", deadline));
    testEpoch = deadline;
    assert(!sendOutput("first", deadline));
    assert(sendOutput("after-expiry", deadline + 1));
    assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
    testEpoch = start + 5;
    assert(!sendOutput("first", deadline));
    assert(founderOutputs::applied(0) == 0);
    assert(sendOutput("new-output", deadline + 1));
    assert(founderOutputs::applied(0) == 100);
    std::cout << "Founder MQTT output replay window, capacity, expiry and clock correction passed\n";
    return 0;
  }
  if (!strcmp(mode, "--pause-save-warning")) {
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"switch","name":"Light","output":"OUT12_1","voltage":12}]})"));
    assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
    assert(run(R"({"cmd":"set_device","id":"dev1","state":true})") && founderOutputs::applied(0) == 100);
    testNvs::failKey = "founder-app/operation";
    assert(!run(R"({"cmd":"stop_all"})"));
    auto status = statusJson();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    assert(status["healthy"] == false && status["warning"] == "PAUSE_SAVE_FAILED" &&
           status["pause_save_failed"] == true && status["schedule_run_enabled"] == false);
    assert(founderApp::activeFaultMask() != 0);
    founderApp::loop();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    testNvs::failKey.clear();
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    status = statusJson();
    assert(status["healthy"] == true && status["warning"] == "OK" &&
           status["pause_save_failed"] == false && status["rest_mode"]["enabled"] == true);
    assert(founderApp::activeFaultMask() == 0);
    std::cout << "Founder incomplete Pause storage warning, stop and explicit retry passed\n";
    return 0;
  }
  if (!strcmp(mode, "--pause-release-storage")) {
    constexpr char Release[] = R"({"cmd":"set_rest_mode","enabled":false})";
    constexpr char Pause[] = R"({"cmd":"stop_all"})";
    constexpr char RestKey[] = "vgrow-rest/enabled";
    constexpr char IntentKey[] = "founder-app/operation";
    minuteOfDay = 490;
    assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
    founderApp::loop();
    assert(founderOutputs::applied(0) == 100);

    const auto releaseRecord = testNvs::data.at(IntentKey);
    testNvs::failKey = RestKey;
    assert(!run(Pause));
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    const auto pauseRecord = testNvs::data.at(IntentKey);
    assert(pauseRecord != releaseRecord);
    assert(!run(Release));
    assert(testNvs::data.at(IntentKey) == pauseRecord);
    testNvs::failKey.clear();

    const auto reboot = [] {
      founderApp::bootSafetyBegin("POWER_ON");
      founderApp::settingsBegin();
      founderOutputs::begin();
      founderEquipment::begin();
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
      founderApp::loop();
    };
    const auto checkPaused = [] {
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
      const auto status = statusJson();
      assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
    };
    reboot();
    checkPaused();

    testNvs::afterWrite = [&](const std::string& key) {
      if (key != IntentKey) return;
      const auto& rest = testNvs::data.at(RestKey);
      assert(rest.size() == 1 && rest.front() == 1);
      // Simulate losing the final Rest write after the Run record commits.
      testNvs::failKey = RestKey;
    };
    assert(!run(Release));
    testNvs::afterWrite = {};
    assert(testNvs::data.at(IntentKey) == releaseRecord);
    testNvs::failKey.clear();
    reboot();
    checkPaused();

    failFanSave = true;
    assert(run(Pause) == false);
    assert(!run(Release));
    assert(testNvs::data.at(IntentKey) == pauseRecord);
    failFanSave = false;
    reboot();
    checkPaused();
    assert(run(Release));
    reboot();
    assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);

    // A full-length record with a damaged complement must fail closed as well.
    assert(run(R"({"cmd":"set_targets","temperature_c":26,"humidity_pct":54})"));
    const auto equipmentRevision = statusJson()["equipment_revision"].as<unsigned>();
    testNvs::data.at(IntentKey).back() ^= 1;
    const auto damagedIntent = testNvs::data.at(IntentKey);
    reboot();
    checkPaused();
    auto damaged = statusJson();
    assert(damaged["settings_checks"]["application"] == false &&
           damaged["pause_save_failed"] == true && damaged["warning"] == "PAUSE_SAVE_FAILED" &&
           damaged["targets"]["temperature_c"] == 26);
    assert(!run(Release));
    testNvs::failKey = IntentKey;
    assert(!run(Pause));
    assert(testNvs::data.at(IntentKey) == damagedIntent);
    checkPaused();
    assert(statusJson()["pause_save_failed"] == true);
    testNvs::failKey.clear();
    assert(run(Pause));
    assert(testNvs::data.at(IntentKey) == pauseRecord);
    reboot();
    checkPaused();
    const auto repaired = statusJson();
    assert(repaired["settings_checks"]["application"] == true &&
           repaired["pause_save_failed"] == false && repaired["equipment_revision"] == equipmentRevision &&
           repaired["targets"]["temperature_c"] == 26);
    assert(run(Release));
    founderApp::loop();
    assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
    for (const std::vector<uint8_t>& broken : std::vector<std::vector<uint8_t>>{{2}, {255}, {0, 1}}) {
      testNvs::data[RestKey] = broken;
      reboot();
      checkPaused();
      const auto invalid = statusJson();
      assert(invalid["settings_checks"]["pause"] == false && testNvs::data.at(RestKey) == broken);
      // The dashboard must offer a Pause retry even though a release is disabled.
      assert(invalid["pause_save_failed"] == true && invalid["warning"] == "PAUSE_SAVE_FAILED");
      assert(!run(Release));
      testNvs::failKey = RestKey;
      assert(!run(Pause) && testNvs::data.at(RestKey) == broken);
      testNvs::failKey.clear();
      assert(run(Pause) && statusJson()["settings_checks"]["pause"] == true);
      assert(statusJson()["pause_save_failed"] == false);
      reboot();
      checkPaused();
      assert(run(Release));
      founderApp::loop();
      assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
    }
    // A full byte count from putBytes is insufficient if the readback disagrees.
    assert(run(Pause));
    for (size_t offset = 0; offset < releaseRecord.size(); ++offset) {
      testNvs::afterWrite = [&](const std::string& key) {
        if (key == IntentKey) testNvs::data.at(key).at(offset) ^= 1;
      };
      assert(!run(Release));
      testNvs::afterWrite = {};
      checkPaused();
      assert(testNvs::data.at(RestKey).at(0) == 1);
      assert(statusJson()["pause_save_failed"] == true);
      assert(!run(Release));
      assert(run(Pause));
    }
    testNvs::failReadKey = IntentKey;
    assert(!run(Release));
    testNvs::failReadKey.clear();
    checkPaused();
    reboot();
    checkPaused();
    assert(run(Pause));
    assert(run(Release));
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == IntentKey) testNvs::data.at(key).pop_back();
    };
    assert(!run(Pause));
    testNvs::afterWrite = {};
    checkPaused();
    assert(!run(Release));
    assert(run(Pause));
    assert(run(Release));
    assert(run(Pause));
    testNvs::data.at(RestKey)[0] = 0;  // Cached Pause no longer agrees with flash.
    assert(!run(Release));
    assert(testNvs::data.at(IntentKey) == pauseRecord);
    checkPaused();
    assert(run(Pause));
    for (bool unreadable : {false, true}) {
      testNvs::afterWrite = [&](const std::string& key) {
        if (key != RestKey) return;
        if (unreadable) testNvs::failReadKey = key;
        else testNvs::data.at(key)[0] = 1;
      };
      assert(!run(Release));
      testNvs::afterWrite = {};
      testNvs::failReadKey.clear();
      checkPaused();
      assert(testNvs::data.at(IntentKey) == pauseRecord);
      assert(!restMode_settingsReady());
      assert(statusJson()["pause_save_failed"] == true);
      reboot();
      checkPaused();
      assert(run(Pause));
    }
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == RestKey) {
        testNvs::failReadKey = key;
        testNvs::failKey = IntentKey;
      }
    };
    assert(!run(Release));
    testNvs::afterWrite = {};
    checkPaused();
    assert(statusJson()["pause_save_failed"] == true);
    testNvs::failReadKey.clear();
    testNvs::failKey.clear();
    assert(run(Pause));
    assert(statusJson()["pause_save_failed"] == false);
    reboot();
    checkPaused();
    assert(run(Release));
    std::cout << "Founder split Pause/release storage, write verification, cold restart and corrupt intent repair passed\n";
    return 0;
  }
  if (!strcmp(mode, "--pump-startup-wrap")) {
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
    assert(founderApp::setRest(false));
    const char* pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"after-wrap"})";
    nowMs = 599999;
    assert(statusJson()["equipment"][0]["startup_remaining_ms"] == 1 && !run(pulse));
    nowMs = 600000;
    assert(statusJson()["equipment"][0]["startup_remaining_ms"] == 0);
    nowMs = 10;
    simulatedTimerOffsetUs = (int64_t(UINT32_MAX) + 1) * 1000;
    assert(statusJson()["equipment"][0]["startup_remaining_ms"] == 0 && run(pulse));
    nowMs += 100;
    testTimer::fire();
    assert(gpio[founder::OUTPUTS[1].pin] == LOW && !run(pulse));
    std::cout << "Pump boot guard holds for ten minutes once and remains released after millis wrap\n";
    return 0;
  }
  if (!strcmp(mode, "--http-ota-watch")) {
    nowMs = UINT32_MAX - 100;
    founderWeb::begin();
    assert(otaObserver && otaAvailable);
    const auto saved = testNvs::data;
    const auto writes = outputDriverWrites;
    auto& server = *testWeb::started;
    const std::string pin = std::string("X-GROVA-Core: ") + founderApp::deviceId() + "\r\n";
    const auto requestWatch = [](int socket, const std::string& fields) {
      testSocket::input[socket] = "GET /api/v1/ota/progress HTTP/1.1\r\nHost: cube\r\n" + fields + "\r\n";
      testWeb::nextClient = socket;
      founderWeb::loop();
      assert(testSocket::input[socket].empty());
    };
    requestWatch(1, "");
    assert(server.code == 409);
    requestWatch(1, "X-GROVA-Core: wrong\r\n");
    assert(server.code == 409);
    requestWatch(1, pin + "Origin: http://other\r\n");
    assert(server.code == 403);
    server.localAddress = 2;
    setupPortalActive = true;
    requestWatch(1, pin);
    assert(server.code == 403);
    setupPortalActive = false;
    server.localAddress = 1;
    otaAvailable = false;
    requestWatch(1, pin);
    assert(server.code == 503);
    otaAvailable = true;
    const auto start = [&]() {
      testSocket::sent.clear();
      requestWatch(1, pin);
      assert(testSocket::sent.find("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson") == 0);
      assert(testSocket::sent.find("Cache-Control: no-store") != std::string::npos);
      assert(testSocket::sent.find(std::string("\r\n\r\n{\"state\":\"ready\",\"boot\":\"") +
                                  founderApp::bootSession() + "\"}\n") != std::string::npos);
    };
    start();
    requestWatch(2, pin);
    assert(server.code == 503);
    nowMs += 300;
    founderWeb::loop();
    const auto offset = testSocket::sent.size();
    otaObserver(OtaTransferEvent::Progress, {0, 2048});
    otaObserver(OtaTransferEvent::Progress, {2048, 2048});
    otaObserver(OtaTransferEvent::Failed, {2048, 2048});
    otaObserver(OtaTransferEvent::Finished, {2048, 2048});
    assert(testSocket::sent.substr(offset) ==
        "{\"state\":\"progress\",\"written\":0,\"total\":2048}\n"
        "{\"state\":\"progress\",\"written\":2048,\"total\":2048}\n"
        "{\"state\":\"failed\",\"written\":2048,\"total\":2048}\n");
    start();
    otaObserver(OtaTransferEvent::Finished, {5000, 5000});
    assert(testSocket::sent.find("\"state\":\"finished\"") != std::string::npos);
    for (int fault = 0; fault < 2; ++fault) {
      start();
      if (fault) testSocket::onSend = [](size_t n) { return int(n) - 1; };
      else testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
      const auto before = testSocket::attempts;
      otaObserver(OtaTransferEvent::Progress, {0, 4096});
      otaObserver(OtaTransferEvent::Progress, {2048, 4096});
      otaObserver(OtaTransferEvent::Finished, {4096, 4096});
      assert(testSocket::attempts == before + 1);
      testSocket::onSend = nullptr;
    }
    start();
    nowMs += 120000;
    auto before = testSocket::attempts;
    otaObserver(OtaTransferEvent::Progress, {0, 4096});
    assert(testSocket::attempts == before);
    start();
    testSocket::readError[1] = 0;
    nowMs += 250;
    founderWeb::loop();
    testSocket::readError[1] = EAGAIN;
    start();
    otaAvailable = false;
    founderWeb::loop();
    before = testSocket::attempts;
    otaObserver(OtaTransferEvent::Failed, {});
    assert(testSocket::attempts == before);
    assert(testNvs::data == saved && outputDriverWrites == writes);
    std::cout << "OTA progress: identity, isolation, slow observers, end states and timeout passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-ingress") || !strcmp(mode, "--http-ingress-internal")) {
    const unsigned initial = testExternalBlocks;
    const bool internal = !strcmp(mode, "--http-ingress-internal");
    if (internal) testExternalBlockLimit = initial;
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
    assert(founderApp::setRest(false));
    nowMs = 600000;
    founderWeb::begin();
    auto& server = *testWeb::started;
    const std::string header = "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\n";
    const std::string get = "GET /api/v1/status HTTP/1.1\r\nHost: cube\r\n\r\n";
    const std::string command = R"({"cmd":"set_rest_mode","enabled":true})";
    const auto post = [&](const std::string& extra, const std::string& body) {
      return header + extra + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    };
    const auto step = [](int client = -1) {
      assert(testWeb::nextClient == -1);
      const auto before = nowMs;
      const auto reads = testSocket::receives;
      testWeb::nextClient = client;
      founderWeb::loop();
      assert(testSocket::receives - reads <= 1 && nowMs == before);
    };
    assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"ingress"})"));
    const auto before = testNvs::data;
    const auto full = post("", command);
    testSocket::input[1] = full.substr(0, full.size() - 1);
    step(1);
    assert(!restMode_isEnabled() && testSocket::sent.empty());
    testSocket::input[2] = get;
    step(2);
    assert(server.code == 200 && testSocket::secondSent.find("HTTP/1.1 200") == 0);
    JsonDocument overlap;
    assert(!deserializeJson(overlap, server.body));
    assert(overlap["http_input"]["active"] == 1 && overlap["http_input"]["max_active"] == 2 &&
           overlap["http_input"]["complete"] == 1);
    for (unsigned tick = 1; tick <= 120; ++tick) {
      ++nowMs;
      step();
      testTimer::fire();
      assert(gpio[founder::OUT5_1] == (tick < 100 ? HIGH : LOW));
    }
    testSocket::input[1] = "}";
    nowMs = 605000;
    step();
    assert(!restMode_isEnabled() && testSocket::sent.empty() && testSocket::input[1] == "}");
    assert(testNvs::data == before && highWrites[founder::OUT5_1] == 1);

    // An idle peer and a peer sending one byte at a time share the same
    // absolute lifetime, even across the millisecond counter rollover.
    nowMs = UINT32_MAX - 1000;
    testSocket::input[1] = "P";
    step(1);
    step(2);
    for (unsigned i = 1; i < 5; ++i) {
      nowMs = uint32_t(nowMs + 1000);
      testSocket::input[1] = "O";
      step();
      step();
    }
    nowMs = uint32_t(nowMs + 1000);
    testSocket::input[2] = get;
    step();
    step();
    assert(testSocket::input[2] == get && testSocket::sent.empty());
    testSocket::input[2].clear();

    const auto single = [&](const std::string& wire, int code) {
      testSocket::sent.clear();
      testSocket::input[1] = wire;
      step(1);
      while (!testSocket::input[1].empty()) {
        const auto remaining = testSocket::input[1].size();
        step();
        assert(testSocket::input[1].size() < remaining);
      }
      assert(testSocket::sent.find("HTTP/1.1 " + std::to_string(code)) == 0);
    };
    single(header + "Content-Length: 16385\r\n\r\n", 400);
    assert(testSocket::sent.find("REQUEST_BODY_TOO_LARGE") != std::string::npos);
    single(post("Origin: http://other\r\n", command), 403);
    single(post("Sec-Fetch-Site: cross-site\r\n", command), 403);
    single(post("Origin: http://cube\r\norigin: http://other\r\n", command), 400);
    single(post("Transfer-Encoding: chunked\r\n", command), 400);
    for (int error : {0, ECONNRESET}) {
      testSocket::sent.clear();
      testSocket::input[1] = full.substr(0, full.size() - 1);
      step(1);
      testSocket::readError[1] = error;
      step();
      assert(testSocket::sent.empty());
    }
    testSocket::readError[1] = EAGAIN;
    assert(testNvs::data == before && !restMode_isEnabled());
    const auto large = command + std::string(16384 - command.size(), ' ');
    single(post("Origin: http://CUBE:80\r\n", large), 200);
    assert(restMode_isEnabled());
    single(get, 200);
    assert(!server.hasHeader("Origin") && !server.hasHeader("Content-Type") && !server.args());
    single("GET /api/v1/history?source=SHT4x%40ch3%2F0x44&signal=climate.temperature_c HTTP/1.0\r\n\r\n", 200);
    assert(server.arg("source") == "SHT4x@ch3/0x44");
    assert(testExternalBlocks == initial + (internal ? 0 : 2));
    const auto local = statusJson();
    const auto input = local["http_input"];
    assert(input["slots"] == 2 && input["external_slots"] == (internal ? 0 : 2));
    assert(input["active"] == 0 && input["max_active"] == 2);
    assert(input["complete"] == 6 && input["rejected"] == 3 && input["idle"] == 1);
    assert(input["timeouts"] == 2 && input["disconnected"] == 1 && input["errors"] == 1);
    assert(input["max_elapsed_ms"] == 5000 && input["max_step_us"] == 0);
    const auto mqtt = founderApp::status(founderApp::StatusView::Mqtt);
    assert(mqtt.length() && !strstr(mqtt.c_str(), "http_input"));
    const auto protectedSettings = testNvs::data;
    const auto protectedOutputs = outputDriverWrites;
    const std::string target = founderApp::deviceId();
    assert(!target.empty());
    const std::string pin = "x-grova-core: " + target + "\r\n";
    const std::string release = R"({"cmd":"set_rest_mode","enabled":false})";
    for (const auto& other : {target + "X", target.substr(0, target.size() - 1), std::string("grova-core-ABCDEF123456")}) {
      single(post("X-GROVA-Core: " + other + "\r\n", release), 409);
      assert(server.indexedArgumentReads == 0 && testSocket::sent.find("CORE_CHANGED") != std::string::npos);
      assert(server.responseHeaders.at("Cache-Control") == "no-store");
    }
    single(post("X-GROVA-Core: \t\r\n", release), 400);
    single(post(pin + "X-GROVA-Core: other\r\n", release), 400);
    assert(testNvs::data == protectedSettings && outputDriverWrites == protectedOutputs && restMode_isEnabled());
    single(post(pin, release), 200);
    assert(!restMode_isEnabled());
    single(post("", command), 200);
    assert(restMode_isEnabled());
    std::cout << "Core target: wrong, empty and duplicate identities refused, pinned and legacy requests passed\n";
    std::cout << "Founder HTTP ingress: two peers, timer, rollover, disconnect, maximum command and origin checks passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-memory-recovery")) {
    using Frame = founderHttp::Request;
    constexpr size_t full = sizeof(Frame) + Frame::BodyBytes + 1;
    const auto saved = testNvs::data;
    const unsigned blocks = testExternalBlocks;
    const uint32_t boot = UINT32_MAX - 1500;
    const auto at = [&](uint32_t offset) {
      nowMs = uint32_t(boot + offset);
      founderWeb::loop();
    };
    // Total free bytes alone do not make a contiguous allocation possible.
    testExternalMaxBlock = full - 1;
    rejectAllocationSize = sizeof(Frame);
    nowMs = boot;
    founderWeb::begin();
    assert(founderWeb::inputTiming().slots == 0 && testExternalBlocks == blocks);
    const auto attempts = testExternalAttempts;
    for (uint32_t elapsed = 0; elapsed < 5000; elapsed += 5) at(elapsed);
    assert(testExternalAttempts == attempts && testSocket::receives == 0);

    testExternalMaxBlock = full;
    testExternalBlockLimit = blocks + 1;
    at(5000);
    assert(founderWeb::inputTiming().slots == 1 && founderWeb::inputTiming().externalSlots == 1);
    assert(testExternalBlocks == blocks + 1);
    const std::string get = "GET /api/v1/status HTTP/1.1\r\nHost: cube\r\n\r\n";
    testSocket::input[1] = get;
    testWeb::nextClient = 1;
    at(5005);
    assert(testSocket::sent.find("HTTP/1.1 200") == 0);
    testSocket::sent.clear();
    const std::string form = R"({"cmd":"set_rest_mode","enabled":false})";
    const auto command = [](const std::string& body) {
      return "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\nContent-Length: " +
             std::to_string(body.size()) + "\r\n\r\n" + body;
    };
    const auto wire = command(form);
    testSocket::input[1] = wire.substr(0, wire.size() - 1);
    testWeb::nextClient = 1;
    at(9999);
    assert(founderWeb::inputTiming().active == 1 && testSocket::sent.empty());
    // The second receiver regains only a small header allocation. Preparing
    // it must leave the partially read first request intact.
    rejectAllocationSize = 0;
    testWeb::nextClient = 2;
    testSocket::input[2] = get;
    at(10000);
    auto timing = founderWeb::inputTiming();
    assert(timing.slots == 2 && timing.externalSlots == 1 && timing.active == 1 && timing.maxActive == 2);
    assert(testSocket::secondSent.find("HTTP/1.1 200") == 0);
    assert(restMode_isEnabled() && testNvs::data == saved);

    const auto large = form + std::string(Frame::BodyBytes - form.size(), ' ');
    // Keep slot one busy while denying just the internal POST body.
    testSocket::secondSent.clear();
    testWeb::nextClient = 2;
    testSocket::input[2] = command(large).substr(0, 1024);
    rejectAllocationSize = Frame::BodyBytes + 1;
    at(10005);
    at(10010);
    rejectAllocationSize = 0;
    assert(testSocket::secondSent.find("HTTP/1.1 503") == 0);
    assert(testNvs::data == saved && founderWeb::inputTiming().active == 1);
    testSocket::input[1] = "}";
    at(10015);
    assert(testSocket::sent.find("HTTP/1.1 200") == 0 && !restMode_isEnabled());
    const auto prepared = testExternalAttempts;
    at(20000);
    assert(testExternalAttempts == prepared && testExternalBlocks == blocks + 1);
    assert(founderWeb::inputTiming().active == 0);
    std::cout << "HTTP input recovery: no slots, then one and two, header " << sizeof(Frame)
              << " bytes, full " << full << " bytes, partial command and failed POST allocation passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-wifi")) {
    checkWifiHttpInput();
    return 0;
  }
  if (!strcmp(mode, "--history-render")) {
    assert(founderApp::setRest(true) && founderOutputTest::available());
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto stored = testNvs::data;
    const auto writes = testNvs::writeAttempts;
    founderDevices::historyCapacityFixture = true;
    for (unsigned h = 0; h < 720; ++h) {
      nowMs += 3600000;
      founderHistory::loop();
    }
    founderDevices::historyCapacityFixture = false;
    static uint32_t deadline, observed;
    const char* routes[] = {"/api/v1/history", "/api/v1/history/daily", "/api/v1/history/weekly",
                            "/api/v1/history/monthly", "/api/v1/history", "/api/v1/history",
                            "/api/v1/history/monthly"};
    const char* source = "history-probe-00-00000000000000000000";
    tickDuringDelay = true;
    for (unsigned port = 0; port < founderOutputTest::PortCount; ++port) {
      server.arguments = {{"source", source}, {"signal", "climate.temperature_c"}};
      if (port == 5) server.arguments["sample_ages"] = "1";
      if (port == 6) server.arguments.clear();  // Full catalog.
      server.request(routes[port], HTTP_GET);
      assert(server.code == 200);
      const auto reference = server.body;
      // The microsecond counter rolls over 50 ms into the first build.
      if (!port) simulatedTimerOffsetUs +=
          int64_t(UINT32_MAX) - uint32_t(esp_timer_get_time()) - 10000000;
      assert(founderOutputTest::start(port, port < 3 ? 100 : 40));
      deadline = nowMs + founderOutputTest::DurationMs;
      nowMs = deadline - 50;
      observed = UINT32_MAX;
      testString::afterConcat = [] {
        delay(1);
        if (!founderOutputTest::running() && observed == UINT32_MAX) observed = nowMs;
      };
      server.request(routes[port], HTTP_GET);
      testString::afterConcat = nullptr;
      std::cout << "History render port " << port << " build " << nowMs - (deadline - 50)
                << " ms, observed stop lag " << observed - deadline << " ms\n";
      assert(observed >= deadline && observed - deadline <= 17);
      assert(!founderOutputTest::running() && !founderOutputs::testing() && !fan_testing());
      if (port < 5) assert(founderOutputs::applied(port) == 0);
      assert(nowMs - (deadline - 50) <= 270);
      if (port == 6) {
        // Catalog metadata still fits the time budget.
        assert(server.code == 200 && server.body == reference.c_str());
      } else {
        assert(server.code == 503 && server.body == R"({"error":"HISTORY_BUSY"})");
      }
      server.request(routes[port], HTTP_GET);
      assert(server.code == 200 && server.body == reference.c_str());
    }
    const auto status = statusJson();
    assert(status["timed_digital_cutoff"]["deadline_count"] == 3);
    assert(status["timed_digital_cutoff"]["max_lag_us"] == 0);
    assert(status["history_http_timing"]["live"]["unavailable_count"] == 2);
    assert(status["history_http_timing"]["monthly"]["unavailable_count"] == 1);
    // Exercise the final fragment after the last periodic checkpoint.
    static unsigned fragments, remaining;
    String live;
    testString::afterConcat = [] { ++fragments; };
    assert(founderHistory::liveJson(live) == 200 && fragments > 15000);
    static uint32_t cost;
    for (cost = 249999; cost <= 250000; ++cost) {
      remaining = fragments;
      testString::afterConcat = [] { if (!--remaining) simulatedTimerOffsetUs += cost; };
      String output;
      const int code = founderHistory::liveJson(output);
      assert(!remaining);
      if (cost == 249999) assert(code == 200 && output == live.c_str());
      else assert(code == 503 && output == R"({"error":"HISTORY_BUSY"})");
    }
    testString::afterConcat = nullptr;
    assert(testNvs::writeAttempts == writes && testNvs::data == stored);
    std::cout << "Seven delayed history builds: deadline service, 503, unchanged retry and no NVS writes passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-service-test")) {
    assert(founderApp::setRest(true));
    assert(founderOutputTest::available());
    founderWeb::begin();
    const auto post = [](const std::string& body) {
      return "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\nContent-Length: " +
             std::to_string(body.size()) + "\r\n\r\n" + body;
    };
    const auto pause = post(R"({"cmd":"set_rest_mode","enabled":true})");
    const auto release = post(R"({"cmd":"set_rest_mode","enabled":false})");
    static unsigned current;
    static uint32_t deadline;
    tickDuringDelay = true;
    testSocket::onThirdSend = [](size_t) {
      if (current < 3) assert(gpio[founder::OUTPUTS[current].pin] == (nowMs < deadline ? HIGH : LOW));
      assert(restMode_isEnabled() && founderOutputTest::running() == (nowMs < deadline));
      if (current == 3 || current == 4)
        assert(founderOutputs::applied(current) == (nowMs < deadline ? 40 : 0));
      if (current >= 5) assert(fan_testing() == (nowMs < deadline));
      errno = EAGAIN;
      return -1;
    };
    for (current = 0; current < founderOutputTest::PortCount; ++current) {
      assert(founderOutputTest::start(current, current < 3 ? 100 : 40));
      const auto saved = testNvs::data;
      deadline = nowMs + founderOutputTest::DurationMs;
      nowMs = deadline - 100;
      // A slow Pause occupies one receiver. A second peer asks to release
      // operation and stops reading the denial across the test deadline.
      testSocket::sent.clear();
      testSocket::input[1] = pause.substr(0, pause.size() - 1);
      testWeb::nextClient = 1;
      founderWeb::loop();
      assert(testSocket::input[1].empty() && testSocket::sent.empty());
      testSocket::input[3] = release;
      testWeb::nextClient = 3;
      founderWeb::loop();
      assert(testSocket::input[3].empty() && testWeb::started->code == 400);
      assert(nowMs == deadline + 150 && testNvs::data == saved && restMode_isEnabled());
      assert(!founderOutputTest::remainingMs());
      // No display pass has occurred since the test began.
      assert(!founderOutputTest::running() && !founderOutputs::testing() && !fan_testing());
      if (current < 5) assert(founderOutputs::applied(current) == 0);
      testSocket::input[1] = "}";
      founderWeb::loop();
      assert(testSocket::sent.find("HTTP/1.1 200") == 0 && restMode_isEnabled());
    }
    const auto local = statusJson();
    assert(local["control_http_timing"]["send_failure_count"] == 7);
    assert(local["timed_digital_cutoff"]["deadline_count"] == 3);
    assert(local["timed_digital_cutoff"]["max_lag_us"] == 0);
    std::cout << "Seven service tests under HTTP contention: release denied, digital expiry and cooperative stop passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-stop-order")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto post = [](std::string body) {
      return "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\nContent-Length: " +
             std::to_string(body.size()) + "\r\n\r\n" + body;
    };
    const auto release = post(R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"reviewed-run"})");
    const auto pause = post(R"({"cmd":"set_rest_mode","enabled":true})");
    const auto stop = post(R"({"cmd":"stop_all"})");
    const auto beginSlow = [](const std::string& wire) {
      testSocket::input[1] = wire.substr(0, wire.size() - 1);
      testSocket::sent.clear();
      testWeb::nextClient = 1;
      founderWeb::loop();
      assert(testSocket::input[1].empty() && testSocket::sent.empty());
    };
    const auto second = [&](const std::string& wire) {
      testSocket::input[2] = wire;
      testSocket::secondSent.clear();
      testWeb::nextClient = 2;
      for (int i = 0; i < 2 && testSocket::secondSent.empty(); ++i) founderWeb::loop();
      assert(testSocket::secondSent.find("HTTP/1.1 200") == 0);
    };
    const auto finish = [&](bool allowed) {
      testSocket::input[1] = "}";
      founderWeb::loop();
      assert(testSocket::input[1].empty());
      if (!allowed && server.code != 400)
        std::cerr << "Delayed command returned " << server.code << ", paused=" << restMode_isEnabled() << std::endl;
      assert(server.code == (allowed ? 200 : 400));
      if (!allowed) assert(testSocket::sent.find("CONTROL_CHANGED") != std::string::npos);
    };
    // An explicit Stop must also cancel a release started while already paused.
    for (const auto& halt : {stop, pause}) {
      beginSlow(release);
      second(halt);
      const auto stopped = testNvs::data;
      finish(false);
      assert(restMode_isEnabled() && testNvs::data == stopped);
    }
    // A fresh review may reuse the identity. An earlier Stop still wins.
    beginSlow(stop);
    second(release);
    assert(!restMode_isEnabled());
    finish(true);
    assert(restMode_isEnabled());
    // A delayed plan activation must not write equipment after a local stop.
    beginSlow(post(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
    assert(founderApp::setRest(true));
    const auto stopped = testNvs::data;
    finish(false);
    assert(testNvs::data == stopped && restMode_isEnabled());
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
    nowMs = 600000;
    const auto pulse = post(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pending-run"})");
    beginSlow(pulse);
    assert(founderApp::setRest(false));
    const auto released = testNvs::data;
    finish(false);
    assert(testNvs::data == released && highWrites[founder::OUT5_1] == 0);
    second(pulse);
    assert(highWrites[founder::OUT5_1] == 1);
    second(stop);
    assert(restMode_isEnabled() && gpio[founder::OUT5_1] == LOW);
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev2","profile":"switch","name":"Light","output":"OUT12_1","voltage":12},{"id":"dev3","profile":"fan_0_10v","name":"Analog fan","output":"0_10V_OUT_1"}],"fan_ports":[{"enabled":true,"name":"PWM fan"},{"enabled":false,"name":"Unused"}]})"));
    unsigned sequence = 0;
    for (const auto& demand : {
             R"({"cmd":"set_device","id":"dev2","state":true})",
             R"({"cmd":"set_device","id":"dev3","percent":40})",
             R"({"cmd":"set_fan_manual","fan":1,"percent":30})",
             R"({"cmd":"test_output","output":"OUT12_2","state":true})"}) {
      assert(founderApp::setRest(false));
      beginSlow(post(demand));
      std::string remote = R"({"cmd":"stop_all","cmd_id":"stop-)" + std::to_string(++sequence) +
                           R"(","expires_at_s":1800000010})";
      assert(run(remote.c_str(), true) && restMode_isEnabled());
      assert(founderApp::setRest(false));
      const auto writes = outputDriverWrites;
      finish(false);
      assert(!restMode_isEnabled() && writes == outputDriverWrites && !manualFans[0]);
      assert(run(demand));
      assert(founderApp::setRest(true));
    }
    for (const auto& off : {
             R"({"cmd":"set_device","id":"dev2","state":false})",
             R"({"cmd":"set_device","id":"dev3","percent":0})",
             R"({"cmd":"stop_device","id":"dev2"})",
             R"({"cmd":"set_fan_manual","fan":1,"percent":0})",
             R"({"cmd":"test_output","output":"OUT12_2","state":false})"}) {
      beginSlow(post(off));
      assert(founderApp::setRest(false));
      finish(true);
      assert(founderApp::setRest(true));
    }
    std::cout << "Overlapping HTTP commands respect Pause, global Stop and operation release\n";
    return 0;
  }
  if (!strcmp(mode, "--dashboard-cutoff")) {
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
    assert(founderApp::setRest(false));
    nowMs = 600000;
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto reserved = testExternalBlocks;
    testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    server.request("/", HTTP_GET);
    assert(server.code == 200);
    server.clientSocket = 2;
    server.requestHeaders["Accept-Encoding"] = "gzip";
    server.request("/", HTTP_GET);
    assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "gzip");
    const auto gzipBytes = std::stoul(server.responseHeaders.at("Content-Length").c_str());
    server.clientSocket = 3;
    server.request("/", HTTP_GET);
    assert(server.code == 503 && server.responseHeaders.at("Retry-After") == "1");
    assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"two-readers"})"));
    const auto oneStep = [] {
      const auto calls = testSocket::attempts;
      const auto before = nowMs;
      founderWeb::loop();
      assert(testSocket::attempts == calls + 1 && nowMs == before);
    };
    oneStep();
    oneStep();
    // During a third client's blocked status send, the independent timer
    // still expires. Both page transfers remain queued until the loop returns.
    testSocket::onThirdSend = [](size_t) {
      testTimer::fire();
      assert(gpio[founder::OUT5_1] == (nowMs < 600100 ? HIGH : LOW));
      errno = EAGAIN;
      return -1;
    };
    server.request("/api/v1/status", HTTP_GET);
    assert(server.client().stopped && nowMs == 600250);
    testSocket::onThirdSend = nullptr;
    for (unsigned i = 0; i < 24; ++i) oneStep();
    const auto split = testSocket::secondSent.find("\r\n\r\n");
    assert(split != std::string::npos && testSocket::secondSent.size() - split - 4 == gzipBytes);
    assert(testSocket::sent.empty() && testExternalBlocks == reserved);
    nowMs = 605000;
    founderWeb::loop();
    server.request("/api/v1/status", HTTP_GET);
    JsonDocument fresh;
    assert(server.code == 200 && !deserializeJson(fresh, server.body));
    const auto timing = fresh["dashboard_http_timing"];
    assert(timing["active"] == 0 && timing["busy"] == 1 && timing["timeouts"] == 1 && timing["completed"] == 1);
    assert(fresh["status_http_send_failures"] == 1);
    assert(fresh["timed_digital_cutoff"]["outputs"]["OUT5_1"]["deadline_count"] == 1);
    assert(gpio[founder::OUT5_1] == LOW && highWrites[founder::OUT5_1] == 1);
    std::cout << "Two dashboard readers and a stalled status client: cutoff, gzip and recovery passed\n";
    return 0;
  }
  if (!strcmp(mode, "--control-send-budget")) {
    assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
    assert(founderApp::setRest(false));
    nowMs = 600000;
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    const char* pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"lost-http-ack"})";
    server.setRequestBody(pulse);
    testSocket::onSend = [](size_t) {
      testTimer::fire();
      assert(gpio[founder::OUTPUTS[1].pin] == (nowMs < 600100 ? HIGH : LOW));
      errno = EAGAIN;
      return -1;
    };
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && server.client().stopped && nowMs == 600250);
    const auto ledger = testNvs::data.at("founder-devices/events");
    testSocket::onSend = nullptr;
    server.request("/api/v1/status", HTTP_GET);
    JsonDocument fresh;
    assert(server.code == 200 && !server.client().stopped && !deserializeJson(fresh, server.body));
    const auto timing = fresh["control_http_timing"];
    assert(timing["last_status"] == 200 && timing["last_send_us"] == 250000 &&
           timing["send_failure_count"] == 1 && timing["response_count"] == 1);
    assert(fresh["timed_digital_cutoff"]["deadline_count"] == 1);
    auto expired = fresh["timed_digital_cutoff"]["outputs"];
    assert(expired.size() == 1 && expired["OUT5_1"]["deadline_count"] == 1);
    assert(expired["OUT5_1"]["last_lag_us"] == fresh["timed_digital_cutoff"]["last_lag_us"]);
    server.setRequestBody(pulse);
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 400 && testNvs::data.at("founder-devices/events") == ledger);
    assert(gpio[founder::OUTPUTS[1].pin] == LOW && founderOutputs::remainingMs(1) == 0);
    std::cout << "Control ACK stalled: independent cutoff, fresh status and no duplicate run passed\n";
    return 0;
  }
  if (!strcmp(mode, "--http-rejection-budget")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto before = testNvs::data;
    nowMs = UINT32_MAX - 100;
    const auto check = [&](const char* path, int method, int expectedStatus) {
      const uint32_t start = nowMs;
      testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
      server.request(path, method);
      assert(server.code == expectedStatus && server.client().stopped);
      assert(uint32_t(nowMs) - start == 250 && server.indexedArgumentReads == 0);
    };
    server.requestHeaders["Content-Type"] = "text/plain";
    check("/api/v1/control", HTTP_POST, 415);
    check("/api/v1/absent", HTTP_GET, 404);
    server.requestHeaders["Origin"] = "http://unrelated.test";
    check("/api/v1/control", HTTP_POST, 403);
    testSocket::onSend = nullptr;
    server.requestHeaders.clear();
    server.request("/api/v1/status", HTTP_GET);
    JsonDocument fresh;
    assert(server.code == 200 && !server.client().stopped && !deserializeJson(fresh, server.body));
    assert(fresh["control_http_timing"].isUnbound() && testNvs::data == before);
    std::cout << "Rejected API writes share the socket budget and leave command state intact\n";
    return 0;
  }
  if (!strcmp(mode, "--status-send-budget")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    nowMs = UINT32_MAX - 100;
    const uint32_t started = nowMs;
    testSocket::onSend = [](size_t length) {
      if (testSocket::attempts == 1) {
        nowMs += 240;
        return int(length);
      }
      if (testSocket::attempts == 2) return 8;
      errno = EAGAIN;
      return -1;
    };
    server.request("/api/v1/status", HTTP_GET);
    assert(uint32_t(nowMs) - started == 250 && server.client().stopped);
    assert(testSocket::attempts == 12 && testSocket::sent.find("\r\n\r\n{") != std::string::npos);
    assert(testSocket::sent.size() - testSocket::sent.find("\r\n\r\n") - 4 == 8);
    auto status = statusJson();
    const auto failedBody = status["last_status_write_failure"];
    assert(failedBody["phase"] == "body" && failedBody["reason"] == "deadline" && failedBody["accepted_bytes"] == 8 &&
           failedBody["requested_bytes"] == server.body.length());
    assert(status["status_http_timing"]["last_send_us"] == 250000 &&
           status["status_http_send_failures"] == 1 &&
           status["status_http_timing"]["unavailable_count"] == 0);

    testSocket::attempts = 0;
    testSocket::sent.clear();
    testSocket::onSend = [](size_t) {
      errno = EPIPE;
      return -1;
    };
    server.request("/api/status", HTTP_GET);
    assert(server.client().stopped && testSocket::attempts == 1 && testSocket::sent.empty());
    const auto failedStatus = statusJson();
    assert(failedStatus["status_http_send_failures"] == 2 &&
           failedStatus["last_status_write_failure"]["phase"] == "header" &&
           failedStatus["last_status_write_failure"]["reason"] == "socket_error" &&
           failedStatus["last_status_write_failure"]["accepted_bytes"] == 0 &&
           failedStatus["last_status_write_failure"]["requested_bytes"].as<unsigned>() > 0);

    testSocket::attempts = 0;
    testSocket::onSend = nullptr;
    testString::appendLimit = 0;
    server.request("/api/status", HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    const auto errorStart = testSocket::sent.find("\r\n\r\n");
    assert(errorStart != std::string::npos && testSocket::attempts == 2 && !server.client().stopped);
    assert(server.code == 503 && server.usedSendP &&
           testSocket::sent.substr(errorStart + 4) == founderApp::StatusMemoryError);

    testSocket::sent.clear();
    server.request("/api/v1/status", HTTP_GET);
    const auto bodyStart = testSocket::sent.find("\r\n\r\n");
    assert(server.code == 200 && !server.client().stopped && bodyStart != std::string::npos);
    assert(testSocket::sent.substr(bodyStart + 4) == server.body.c_str());
    assert(!deserializeJson(status, server.body));
    assert(status["last_status_write_failure"]["reason"] == "socket_error");
    assert(status["status_http_timing"]["response_count"] == 3 &&
           status["status_http_send_failures"] == 2 &&
           status["status_http_timing"]["unavailable_count"] == 1);
    // The binary deflate fixture contains a NUL. Losing the peer after it must
    // account for both accepted bytes and release the compression workspace.
    const unsigned blocks = testExternalBlocks;
    server.arguments["compression"] = "deflate";
    server.requestHeaders["Accept-Encoding"] = "deflate";
    testSocket::sent.clear();
    testSocket::attempts = 0;
    testSocket::onSend = [](size_t length) {
      if (testSocket::attempts == 1) return int(length);
      if (testSocket::attempts == 2) { errno = EINTR; return -1; }
      if (testSocket::attempts == 3) return 2;
      return 0;
    };
    const uint32_t beforeWrite = nowMs;
    server.request("/api/v1/status", HTTP_GET);
    testSocket::onSend = nullptr;
    const auto split = testSocket::sent.find("\r\n\r\n");
    assert(server.client().stopped && split != std::string::npos && testSocket::attempts == 4);
    assert(testSocket::sent.substr(split + 4) == std::string("a\0", 2));
    assert(uint32_t(nowMs) - beforeWrite == 1 && testExternalBlocks == blocks);
    const auto afterZero = statusJson();
    const auto failure = afterZero["last_status_write_failure"];
    assert(afterZero["status_http_send_failures"] == 3 && failure["reason"] == "zero_write");
    assert(failure["phase"] == "body" && failure["requested_bytes"] == 3 && failure["accepted_bytes"] == 2);

    testSocket::sent.clear();
    server.request("/api/status", HTTP_GET);
    const auto retry = testSocket::sent.find("\r\n\r\n");
    assert(!server.client().stopped && server.responseHeaders.at("Content-Encoding") == "deflate");
    assert(retry != std::string::npos && testSocket::sent.substr(retry + 4) == std::string("a\0b", 3));
    assert(testExternalBlocks == blocks && statusJson()["status_http_send_failures"] == 3);
    std::cout << "Founder status shared HTTP send budget, short header, 503 and recovery passed\n";
    return 0;
  }
  if (!strcmp(mode, "--read-send-budget")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    const struct {
      const char* path;
      const char* group;
      const char* route;
      int method;
    } cases[] = {
      {"/api/v1/history", "history_http_timing", "live", HTTP_GET},
      {"/api/v1/events", "snapshot_http_timing", "events", HTTP_GET},
      {"/api/v1/dashboard/layout", "snapshot_http_timing", "dashboard_layout", HTTP_GET},
      {"/api/v1/profiles/bindings/preview", "preview_http_timing", "profile_bindings", HTTP_POST},
    };
    for (const auto& item : cases) {
      if (item.method == HTTP_POST) {
        std::ifstream profile("profiles/examples/storage-monitoring.json", std::ios::binary);
        assert(profile);
        const std::string bytes{std::istreambuf_iterator<char>(profile), std::istreambuf_iterator<char>()};
        server.requestHeaders["Content-Type"] = "application/json";
        server.setRequestBody(bytes.c_str());
      }
      nowMs = UINT32_MAX - 100;
      const uint32_t started = nowMs;
      testSocket::attempts = 0;
      testSocket::sent.clear();
      testSocket::onSend = [](size_t length) {
        if (testSocket::attempts == 1) {
          nowMs += 245;
          return int(length);
        }
        if (testSocket::attempts == 2) return 5;
        errno = EAGAIN;
        return -1;
      };
      server.request(item.path, item.method);
      assert(uint32_t(nowMs) - started == 250 && server.client().stopped);
      auto status = statusJson();
      assert(status[item.group][item.route]["send_failure_count"] == 1);
      assert(status[item.group][item.route]["unavailable_count"] == 0);
      assert(status["status_http_send_failures"] == 0);
      testSocket::onSend = nullptr;
      testSocket::sent.clear();
      server.request(item.path, item.method);
      const auto headerEnd = testSocket::sent.find("\r\n\r\n");
      assert(server.code == 200 && !server.client().stopped && headerEnd != std::string::npos);
      assert(testSocket::sent.substr(headerEnd + 4) == server.body.c_str());
      status = statusJson();
      assert(status[item.group][item.route]["response_count"] == 2);
      assert(status[item.group][item.route]["send_failure_count"] == 1);
    }
    return 0;
  }
  if (!strcmp(mode, "--pause-interlock")) {
    assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Secured light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
    assert(!restMode_isEnabled() && statusJson()["schedule_run_enabled"] == true);
    testing = true;
    assert(restMode_setEnabled(true, false));
    founderApp::loop();
    assert(statusJson()["schedule_resume_pending"] == true);
    assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    auto status = statusJson();
    assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
    testing = false;
    founderApp::loop();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);

    assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
    founderOutputs::inhibit();
    assert(restMode_setEnabled(true, false));
    assert(run(R"({"cmd":"stop_all","cmd_id":"interlocked-stop","expires_at_s":1800000010})", true));
    assert(founderOutputs::inhibited() && restMode_isEnabled());
    assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
    founderApp::bootSafetyBegin("POWER_ON");
    founderApp::settingsBegin();
    founderOutputs::begin();
    founderApp::loop();
    status = statusJson();
    assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    std::cout << "Founder explicit Pause revokes automatic recovery during WLAN and OTA interlocks\n";
    return 0;
  }
  if (!strcmp(mode, "--profile-climate")) {
    configureNamedClimate();
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"Bench fan","mode":"manual"},{"enabled":false,"name":"Unused","mode":"manual"}]})"));
    JsonDocument request;
    assert(!deserializeJson(request, R"({"profile":{"format":"grova-application-profile","schema_version":1,
      "id":"bench-climate","version":"1.0.0","name":"Climate","description":"Named climate check",
      "category":"bench","author":"GROVA","license":"GPL-3.0-only","safety_notes":["Preview only"],
      "sensor_roles":{"air":{"label":"Climate","quantity":"","required":true}},
      "device_roles":{"fan":{"label":"Fan","capability":"variable","required":true}},
      "automation":{"fan":{"fallback_percent":25,"rules":[{"sensor_role":"air","direction":"lower",
        "target":2,"band":1,"hysteresis":0.1,"delay_s":0}]}}},
      "sensor_bindings":{},"device_bindings":{"fan":5}})"));
    request["expected_revision"] = founderEquipment::localRevision();
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    for (unsigned pass = 0; pass < 3; ++pass) {
      if (pass) nowMs += founderAutomation::InputMaxAgeMs;
      if (pass == 2) publishNamedClimate();
      const auto snapshot = statusJson();
      const auto items = snapshot["virtual_sensors"]["items"].as<JsonArrayConst>();
      unsigned checked = 0;
      for (unsigned q = 0; q < unsigned(founderVirtualSensors::Quantity::Count); ++q) {
        const auto& info = founderVirtualSensors::quantityInfo(static_cast<founderVirtualSensors::Quantity>(q));
        request["profile"]["sensor_roles"]["air"]["quantity"] = info.id;
        String body, reply;
        serializeJson(request["profile"], body);
        assert(founderProfile::previewBindings(body, reply) == 200);
        JsonDocument bindings;
        assert(!deserializeJson(bindings, reply));
        const auto role = bindings["sensor_roles"]["air"];
        assert(role["quantity"] == info.id && bindings["missing_required_candidates"] == false);
        const auto choices = role["candidates"].as<JsonArrayConst>();
        unsigned matches = 0;
        for (const auto item : items) {
          for (const auto signal : item["signals"].as<JsonArrayConst>()) {
            if (signal["id"] != info.id) continue;
            assert(signal["unit"] == info.unit && signal["quality"] == (pass == 1 ? "STALE" : "OK"));
            assert(choices[matches]["source"] == item["source"] && choices[matches]["quality"] == signal["quality"]);
            ++matches;
            ++checked;
            if (pass) continue;
            request["sensor_bindings"]["air"] = item["source"];
            body = "";
            serializeJson(request, body);
            assert(founderProfile::previewImport(body, reply) == 200);
            JsonDocument preview;
            assert(!deserializeJson(preview, reply));
            const auto rule = preview["configuration"]["fan_ports"][0]["automation"]["rules"][0];
            assert(rule["signal"] == info.id && rule["source"] == item["source"]);
            assert(preview["configuration"]["start_plans"] == false);
          }
        }
        assert(matches && matches == choices.size());
      }
      assert(checked == 28);
    }
    // Measured and estimated variants may not be substituted during import.
    request["profile"]["sensor_roles"]["air"]["quantity"] = "climate.leaf_vpd_kpa";
    request["sensor_bindings"]["air"] = statusJson()["virtual_sensors"]["items"][2]["source"].as<std::string>();
    String body, reply;
    serializeJson(request, body);
    assert(founderProfile::previewImport(body, reply) == 400);
    assert(testNvs::data == stored && outputDriverWrites == writes);
    std::cout << "Profile previews: 28 named bindings, exact fan rules, expiry, recovery and wrong mode passed\n";
    return 0;
  }
  const bool profileContract = !strcmp(mode, "--portable-profile-contract");
  const bool layoutA = !strcmp(mode, "--portable-layout-a");
  const bool layoutB = !strcmp(mode, "--portable-layout-b");
  if (!strcmp(mode, "--portable-profile-example") || profileContract || layoutA || layoutB) {
    assert(argc == (profileContract ? 5 : 3));
    std::ifstream file(argv[2], std::ios::binary);
    if (!file) {
      std::cerr << "Cannot open profile example " << argv[2] << '\n';
      return 1;
    }
    std::string input(founderProfile::MaxProfileBytes + 1, '\0');
    file.read(input.data(), input.size());
    assert(!file.bad());
    String body;
    assert(body.concat(input.data(), file.gcount()));
    if (layoutA || layoutB) {
      const unsigned fan = layoutA ? 0 : 1;
      const char* source = layoutA ? "SHT4x@ch0/0x44" : "SHT4x@ch1/0x44";
      founderDevices::signalCatalog = R"("devices":[{"source":"SHT4x@ch0/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]},{"source":"SHT4x@ch1/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]}])";
      JsonDocument setup;
      setup["cmd"] = "configure_equipment";
      setup["equipment"].to<JsonArray>();
      for (unsigned index = 0; index < 2; ++index) {
        auto port = setup["fan_ports"][index].to<JsonObject>();
        port["enabled"] = index == fan;
        port["name"] = index == fan ? "Assigned" : "Unused";
        port["mode"] = "manual";
      }
      String packet;
      serializeJson(setup, packet);
      assert(run(packet.c_str()) && restMode_isEnabled());
      JsonDocument profile;
      assert(!deserializeJson(profile, body));
      JsonDocument req;
      req["profile"].set(profile.as<JsonObjectConst>());
      req["expected_revision"] = founderEquipment::localRevision();
      req["sensor_bindings"]["air_temperature"] = source;
      req["device_bindings"]["exhaust_fan"] = 5 + (1 - fan);
      const auto prior = testNvs::data;
      const auto preview = [&](String& response) {
        String encoded;
        serializeJson(req, encoded);
        return founderProfile::previewImport(encoded, response);
      };
      String response;
      assert(preview(response) == 400 && testNvs::data == prior);
      req["device_bindings"]["exhaust_fan"] = 5 + fan;
      assert(preview(response) == 200 && testNvs::data == prior);
      JsonDocument plan;
      assert(!deserializeJson(plan, response));
      auto config = plan["configuration"].as<JsonObject>();
      config["cmd"] = "configure_equipment";
      config["pause_before_save"] = true;
      packet = "";
      serializeJson(config, packet);
      assert(run(packet.c_str()));
      founderEquipment::begin();
      assert(founderEquipment::backup(response));
      assert(!deserializeJson(plan, response));
      const auto ports = plan["configuration"]["fan_ports"];
      assert(ports[fan]["automation"]["rules"][0]["source"] == source);
      assert(ports[fan]["mode"] == "automatic" && ports[1 - fan]["enabled"] == false);
      assert(restMode_isEnabled() && manualFans[0] == 0 && manualFans[1] == 0);
      return 0;
    }
    JsonDocument contractProfile;
    const bool separateZoneRules = profileContract && !deserializeJson(contractProfile, body) &&
        contractProfile["automation"]["reserve_fan"]["rules"][0]["sensor_role"] == "south_temperature";
    if (profileContract) {
      assert(run(separateZoneRules
          ? R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"North","mode":"manual"},{"enabled":true,"name":"South","mode":"manual"}]})"
          : R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"Bench fan","mode":"manual"},{"enabled":false,"name":"Unused","mode":"manual"}]})"));
      founderDevices::signalCatalog = R"("devices":[{"source":"SHT4x@ch0/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]}])";
    }
    if (separateZoneRules) {
      founderDevices::signalCatalog = R"("devices":[{"source":"SHT4x@ch0/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]},{"source":"SHT4x@ch1/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]}])";
    }
    const auto stored = testNvs::data;
    const auto revision = founderEquipment::localRevision();
    founderWeb::begin();
    assert(testWeb::started);
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    server.setRequestBody(body);
    server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
    const int expectedBindingStatus = profileContract ? std::stoi(argv[3]) : 200;
    assert(!strstr(server.body.c_str(), "synthetic-profile-secret"));
    if (server.code != expectedBindingStatus) {
      std::cerr << argv[2] << ": HTTP " << server.code << ' ' << server.body.c_str() << '\n';
      return 1;
    }
    JsonDocument response;
    assert(!deserializeJson(response, server.body));
    if (expectedBindingStatus == 200) {
      assert(response["sensor_roles"].is<JsonObjectConst>() && response["device_roles"].is<JsonObjectConst>());
    }
    const bool twoZones = expectedBindingStatus == 200 && response["device_roles"]["reserve_fan"]["zone"] == "south";
    if (twoZones) assert(response["device_roles"]["exhaust_fan"]["zone"] == "north");
    const bool fullDescriptor = twoZones && separateZoneRules && contractProfile["phases"].size() == 16;
    const bool missingSwitch = fullDescriptor && contractProfile["device_roles"]["exhaust_fan"]["capability"] == "switch";
    if (fullDescriptor) {
      const auto role = response["device_roles"]["exhaust_fan"];
      assert(response["missing_required_candidates"] == missingSwitch);
      assert(role["capability"] == (missingSwitch ? "switch" : "variable"));
      assert(role["candidates"].size() == (missingSwitch ? 0 : 2));
      assert(response["sensor_roles"]["south_temperature"]["candidates"].size() == 2);
    }
    if (profileContract) {
      char suffix[180];
      snprintf(suffix, sizeof(suffix), R"(,"sensor_bindings":{"air_temperature":"SHT4x@ch0/0x44"},"device_bindings":{"exhaust_fan":5},"expected_revision":%lu})",
               static_cast<unsigned long>(revision));
      String request = R"({"profile":)";
      assert(request.concat(body) && request.concat(suffix));
      server.setRequestBody(request);
      server.request("/api/v1/profiles/import/preview", HTTP_POST);
      const int expectedImportStatus = std::stoi(argv[4]);
      assert(!strstr(server.body.c_str(), "synthetic-profile-secret"));
      if (server.code != expectedImportStatus) {
        std::cerr << argv[2] << ": import HTTP " << server.code << ' ' << server.body.c_str() << '\n';
        return 1;
      }
      assert(!deserializeJson(response, server.body));
      assert(response["configuration"].is<JsonObjectConst>() == (expectedImportStatus == 200));
      if (expectedImportStatus == 200) assert(response["configuration"]["start_plans"] == false);
      if (twoZones) {
        if (expectedImportStatus == 200) assert(response["changes"][0]["zone"] == "north");
        JsonDocument sameSlot;
        assert(!deserializeJson(sameSlot, request));
        sameSlot["device_bindings"]["reserve_fan"] = 5;
        request = "";
        serializeJson(sameSlot, request);
        server.setRequestBody(request);
        server.request("/api/v1/profiles/import/preview", HTTP_POST);
        assert(server.code == 400);
        if (separateZoneRules && !missingSwitch) {
          sameSlot["device_bindings"]["reserve_fan"] = 6;
          sameSlot["sensor_bindings"]["south_temperature"] = "SHT4x@ch1/0x44";
          request = "";
          serializeJson(sameSlot, request);
          server.setRequestBody(request);
          server.request("/api/v1/profiles/import/preview", HTTP_POST);
          assert(server.code == 200 && !deserializeJson(response, server.body));
          assert(response["changes"].size() == 2);
          assert(response["configuration"]["start_plans"] == false);
          for (auto key : {"overview", "zones", "phases"}) assert(response["configuration"][key].isUnbound());
          const auto fans = response["configuration"]["fan_ports"];
          for (auto change : response["changes"].as<JsonArrayConst>()) {
            const bool north = change["role"] == "exhaust_fan";
            assert(change["zone"] == (north ? "north" : "south") && change["slot"] == (north ? 5 : 6));
            assert(response["configuration"]["schema"] == 9 && fans[north ? 0 : 1]["zone"] == change["zone"]);
            const auto rule = fans[north ? 0 : 1]["automation"]["rules"][0];
            assert(rule["target"] == (north ? 25 : 19));
            assert(rule["source"] == (north ? "SHT4x@ch0/0x44" : "SHT4x@ch1/0x44"));
          }
        }
      }
    }
    assert(founderEquipment::localRevision() == revision && testNvs::data == stored);
    assert(restMode_isEnabled());
    for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
    assert(manualFans[0] == 0 && manualFans[1] == 0);
    std::cout << argv[2] << (profileContract ? ": both Founder HTTP outcomes matched the portable contract in Pause\n"
                                             : ": Founder portable profile preview passed in Pause\n");
    return 0;
  }
  if (!strcmp(mode, "--control-ack-memory")) {
    founderWeb::begin();
    assert(testWeb::started);
    checkControlAcknowledgments(*testWeb::started);
    return 0;
  }
  if (otaBootTest) {
    const bool accepted = !strcmp(mode, "--ota-boot-accept");
    const bool confirmFailed = !strcmp(mode, "--ota-boot-confirm") || confirmedState != ESP_OTA_IMG_VALID ||
                               confirmationReadResult != ESP_OK;
    const bool invalidSlot = !runningPartition || runningPartition == &fakeFactoryApp ||
                             runningPartition == &fakeMisaligned;
    const bool stateFailed = invalidSlot || runningStateResult != ESP_OK ||
                             runningState != ESP_OTA_IMG_PENDING_VERIFY;
    assert(!confirmCalls && restMode_isEnabled());
    assert(founderApp::bootAcceptanceBlocksOperation());
    assert(!founderApp::setRest(false));
    founderApp::finishBootAcceptance();
    founderApp::finishBootAcceptance();
    assert(founderApp::bootAcceptanceBlocksOperation() == !accepted);
    assert(confirmCalls == unsigned(accepted || confirmFailed));
    const bool verified = !invalidSlot && imageResult == ESP_OK && imageByte;
    imageResult = ESP_OK;
    imageByte = 0xcc;
    const auto boot = statusJson();
    assert(imageChecks == unsigned(!invalidSlot));
    if (verified) {
      assert(boot["firmware_image_sha256"] ==
             "5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a");
    } else {
      assert(!boot["firmware_image_sha256"].isUnbound() && boot["firmware_image_sha256"].isNull());
    }
    assert(boot["firmware_ota"]["acceptance"] ==
           (accepted ? "accepted" : confirmFailed ? "confirmation_failed" :
            stateFailed ? "state_unavailable" : "safety_failed"));
    if (invalidSlot) {
      assert(boot["firmware_ota"]["running_slot"].isUnbound());
      assert(boot["firmware_ota"]["state"].isUnbound());
    } else {
      const char* expectedState = !strcmp(mode, "--ota-boot-new") ? "new" :
                                  !strcmp(mode, "--ota-boot-invalid") ? "invalid" :
                                  !strcmp(mode, "--ota-boot-aborted") ? "aborted" :
                                  confirmationReadResult == ESP_ERR_NOT_FOUND ? "not_recorded" :
                                  confirmationReadResult != ESP_OK ? "unavailable" :
                                  accepted ? "valid" : stateFailed ? "unavailable" : "pending_verify";
      assert(boot["firmware_ota"]["state"] == expectedState);
      assert(boot["firmware_ota"]["running_slot"] == "ota_1");
    }
    assert(boot["healthy"] == accepted && boot["warning"] == (accepted ? "OK" : "OTA_BOOT"));
    assert(founderOutputs::inhibited() == !accepted);
    if (!strcmp(mode, "--ota-boot-rest")) {
      assert(!accepted);
    } else {
      Preferences persisted;
      assert(persisted.begin("vgrow-rest", true) && persisted.getBool("enabled", false));
    }
    clockReady = true;
    founderApp::loop();
    assert(restMode_isEnabled());
    for (unsigned i = 0; i < 5; ++i) assert(founderOutputs::applied(i) == 0);
    // Save the boot decision before the explicit release attempt below.
    // A new process must not resume the plan, even if the Rest write failed.
    if (argc == 4) saveNvs(argv[3]);
    assert(founderApp::setRest(false) == accepted);
    if (confirmationReadResult != ESP_OK) {
      // A later status read succeeding must not retroactively release the boot latch.
      runningStateResult = ESP_OK;
      founderApp::finishBootAcceptance();
      const auto recovered = statusJson();
      assert(confirmCalls == 1 && recovered["firmware_ota"]["state"] == "valid");
      assert(recovered["firmware_ota"]["acceptance"] == "confirmation_failed");
      assert(restMode_isEnabled() && founderOutputs::inhibited() && !founderApp::setRest(false));
    }
    if (!accepted) {
      // Another ArduinoOTA write would target the previous application.
      const auto writes = testNvs::writeAttempts;
      assert(!founderApp::prepareOtaTransfer());
      assert(testNvs::writeAttempts == writes);
      assert(restMode_isEnabled() && founderOutputs::inhibited());
    }
    return 0;
  }
  if (repairWriteFault || rtcRepairFault) testNvs::failWrites = true;
  if (fanRepair && !strcmp(argv[4], "rest")) testNvs::failKey = "vgrow-rest/enabled";
  founderApp::finishBootAcceptance();
  if (repairWriteFault) {
    testNvs::failWrites = false;
    assert(statusJson()["pause_save_failed"] == true);
  }
  assert(!confirmCalls);
  if (!strcmp(mode, "--led-pwm")) {
    checkLedPwm(argv[2], argv[3]);
    return 0;
  }
  if (!strcmp(mode, "--status-reservation")) {
    checkStatusBufferReservation();
    return 0;
  }
  if (pendingSettings) {
    assert(argc == 4 && restMode_isEnabled() && statusJson()["schedule_resume_pending"] == true);
    const auto reset = std::string(R"({"cmd":"reset_climate_targets","boot_session_id":")") +
        founderApp::bootSession() + R"(","expected_targets":{"temperature_c":23,"humidity_pct":65}})";
    const char* change = R"({"cmd":"set_ota_hostname","prefix":"rack-1"})";
    const unsigned writes = testNvs::writeAttempts;
    const bool changed = run(change);
    const bool cleared = run(reset.c_str());
    assert(!cleared && testNvs::writeAttempts == writes);
    assert(!changed && hostnamePrefix.empty());
    assert(run(R"({"cmd":"stop_all"})"));
    assert(run(change) && hostnamePrefix == "rack-1");
    assert(run(reset.c_str()) && testNvs::data.count("founder-app/targets"));
    nowMs = 600000;
    minuteOfDay = 481;
    founderApp::loop();
    assert(restMode_isEnabled());
    for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
    saveNvs(argv[3]);
    return 0;
  }
  if (pendingClock) {
    assert(argc == 4);
    clockReady = false;
    manualClockAllowed = manualRtcPresent = true;
    nowMs = 600000;
    minuteOfDay = 481;
    founderApp::loop();
    assert(statusJson()["schedule_resume_blocker"] == "WAIT_TIME");
    const char* request = writeClock
        ? R"({"cmd":"set_manual_time","epoch_s":1800000000,"write_rtc":true})"
        : R"({"cmd":"set_manual_time","epoch_s":1800000000})";
    const auto before = testNvs::data;
    assert(!run(R"({"cmd":"set_manual_time","epoch_s":0})"));
    assert(testNvs::data == before && statusJson()["schedule_resume_pending"] == true);
    if (writeClock) {
      testNvs::failKey = "vgrow-rest/enabled";
      assert(!run(request) && !manualClockSet && !manualRtcWrites);
      testNvs::failKey.clear();
    }
    assert(run(request) && manualClockSet && manualRtcWrites == unsigned(writeClock));
    founderApp::loop();
    for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
    assert(restMode_isEnabled() && !restMode_hasSavedRelease());
    assert(statusJson()["schedule_run_enabled"] == false);
    saveNvs(argv[3]);
    return 0;
  }
  if (pendingInputs || !strcmp(mode, "--mqtt-input-restore")) {
    auto status = statusJson();
    JsonDocument request;
    request["cmd"] = "restore_mqtt_inputs";
    request["boot_session_id"] = status["boot_session_id"];
    request["expected_inputs"].to<JsonArray>();
    auto backup = request["backup"].to<JsonObject>();
    backup["format"] = "grova-mqtt-inputs";
    backup["version"] = 1;
    backup["cube_id"] = status["cube_id"];
    auto input = backup["inputs"].add<JsonObject>();
    input["id"] = "room"; input["signal"] = "light.lux";
    const auto submit = [&](bool remote = false) {
      String body;
      serializeJson(request, body);
      return run(body.c_str(), remote);
    };
    if (pendingInputs) {
      assert(argc == 4 && restMode_isEnabled() && status["schedule_resume_pending"] == true);
      const auto before = testNvs::data;
      assert(!submit() && !founderNetwork::inputChanges && testNvs::data == before);
      assert(run(R"({"cmd":"stop_all"})") && submit() && founderNetwork::inputChanges == 1);
      nowMs = 600000;
      minuteOfDay = 481;
      founderApp::loop();
      assert(restMode_isEnabled() && statusJson()["schedule_run_enabled"] == false);
      for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
      saveNvs(argv[3]);
      return 0;
    }
    request["cmd_id"] = "remote-mqtt-input-restore";
    request["expires_at_s"] = getEpochSeconds() + 10;
    assert(!submit(true) && founderNetwork::inputChanges == 0);
    request.remove("cmd_id");
    request.remove("expires_at_s");
    backup["extra"] = true;
    assert(!submit());
    backup.remove("extra");
    request.remove("expected_inputs");
    assert(!submit());
    request["expected_inputs"].to<JsonArray>();
    assert(founderApp::setRest(false) && !submit());
    assert(founderApp::setRest(true));
    backup["cube_id"] = "grova-core-000000000000";
    assert(!submit());
    backup["cube_id"] = status["cube_id"];
    request["boot_session_id"] = "0000000000000000";
    assert(!submit());
    request["boot_session_id"] = status["boot_session_id"];
    assert(!founderNetwork::inputChanges && submit() && founderNetwork::inputChanges == 1);
    assert(!submit() && founderNetwork::inputChanges == 1);
    request["expected_inputs"].set(backup["inputs"]);
    backup["inputs"].to<JsonArray>();
    assert(submit() && !founderMqttInputs::bank().count && restMode_isEnabled());
    std::cout << "Same-Core MQTT restore: Pause, prior bindings, boot, replacement and empty scope passed\n";
    return 0;
  }
  if (!strcmp(mode, "--ota-hostname")) {
    const char* change = R"({"cmd":"set_ota_hostname","prefix":"rack-1"})";
    assert(run(change) && statusJson()["ota_hostname_prefix"] == "rack-1");
    assert(statusJson()["ota_hostname"] == wifiOTA_hostname());
    assert(!run(R"({"cmd":"set_ota_hostname","prefix":"rack\u0000extra"})"));
    assert(!run(R"({"cmd":"set_ota_hostname","prefix":1})"));
    assert(!run(change, true));
    assert(founderApp::setRest(false));
    assert(!run(R"({"cmd":"set_ota_hostname","prefix":""})"));
    assert(founderApp::setRest(true) && run(R"({"cmd":"set_ota_hostname","prefix":""})"));
    assert(statusJson()["ota_hostname_prefix"] == "");
    return 0;
  }
  if (!strcmp(mode, "--status-capacity-inventory")) {
    assert(argc == 3);
    std::ifstream file(argv[2], std::ios::binary);
    const std::string catalog{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    assert(!file.bad() && !catalog.empty());
    checkStatusCapacity(true, catalog.c_str());
    return 0;
  }
  if (!strcmp(mode, "--status-capacity") || !strcmp(mode, "--status-capacity-complex")) {
    checkStatusCapacity(!strcmp(mode, "--status-capacity-complex"));
    String exported;
    JsonDocument payload;
    assert(founderEquipment::backup(exported) && !deserializeJson(payload, exported));
    JsonDocument command;
    command["cmd"] = "restore_equipment";
    command["boot_session_id"] = founderApp::bootSession();
    command["expected_revision"] = founderEquipment::localRevision();
    command["expected_dependency_revision"] = founderVirtualSensors::localRevision();
    command["backup"].set(payload.as<JsonObjectConst>());
    assert(!command.overflowed() && measureJson(command) <= founderEquipment::BackupMaxBytes);
    std::cout << "Equipment export: " << exported.length() << " compact bytes, " << measureJsonPretty(payload)
              << " pretty bytes, " << measureJson(command) << " restore bytes\n";
    return 0;
  }
  if (!strcmp(mode, "--snapshot-http-timing")) {
    founderWeb::begin();
    assert(testWeb::started);
    auto& server = *testWeb::started;
    checkSnapshotHttpTiming(server);
    for (bool identified : {false, true}) {
      server.arguments["identity"] = identified ? "1" : "0";
      server.request("/api/v1/history", HTTP_GET);
      JsonDocument history;
      assert(server.code == 200 && !deserializeJson(history, server.body));
      if (identified) {
        assert(history["capture"]["cube_id"] == founderApp::deviceId());
        assert(history["capture"]["boot_session_id"] == founderApp::bootSession());
      } else assert(history["capture"].isUnbound());
    }
    server.arguments.erase("identity");
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    server.request("/api/v1/diagnostics/memory", HTTP_GET);
    JsonDocument report;
    assert(server.code == 200 && !deserializeJson(report, server.body) && report["version"] == 1);
    assert(report["https"].isUnbound());
    assert(report["internal_8bit"]["largest_block_bytes"] == 12000 && report["internal_8bit"]["free_bytes"] == 16000);
    assert(report["psram_8bit"]["largest_block_bytes"] == 50000 && report["psram_8bit"]["free_blocks"] == 4);
    founderHistory::begin();
    server.request("/api/v1/diagnostics/memory", HTTP_GET);
    assert(server.code == 200 && server.body.length() <= 512 && !deserializeJson(report, server.body));
    const auto storage = report["history_storage"];
    unsigned allocated = 0;
    for (const char* key : {"sample_ages_bytes", "daily_bytes", "weekly_bytes", "monthly_bytes"}) {
      assert(storage[key].is<unsigned>() && storage[key].as<unsigned>() > 0);
      allocated += storage[key].as<unsigned>();
    }
    assert(storage["live_ring_bytes"].as<unsigned>() > 0 && storage["psram_budget_bytes"] == allocated);
    std::cout << "History fixed storage (host ABI): live ring " << storage["live_ring_bytes"].as<unsigned>()
              << " bytes, PSRAM objects " << allocated << " bytes\n";

    assert(stored == testNvs::data && outputDriverWrites == writes);
    return 0;
  }
  if (!strcmp(mode, "--reset-series") || !strcmp(mode, "--reset-series-load")) {
    assert(argc == 5);
    const std::string order = argv[3];
    const unsigned completed = unsigned(atoi(argv[4]));
    assert(order.size() == 4 && completed <= order.size());
    if (!strcmp(mode, "--reset-series-load")) {
      nowMs = 600000;
      founderApp::loop();
      const auto status = statusJson();
      const auto cleared = [&](char scope) { return order.find(scope) < completed; };
      assert(restMode_isEnabled() && founderEquipment::settingsReady());
      assert(status["equipment_revision"] == (cleared('E') ? 2 : 1));
      assert(status["equipment"].size() == (cleared('E') ? 0 : 1));
      assert(status["virtual_sensors"]["revision"] == (cleared('V') ? 2 : 1));
      assert(status["virtual_sensors"]["items"].size() == (cleared('V') ? 0 : 1));
      assert(status["targets"]["temperature_c"] == (cleared('T') ? 23 : 24));
      assert(status["targets"]["humidity_pct"] == (cleared('T') ? 65 : 60));
      String body;
      JsonDocument layout;
      assert(founderApp::dashboardLayout(body) == 200 && !deserializeJson(layout, body));
      assert(layout["revision"] == (cleared('D') ? 2 : 1));
      assert(layout["layout"]["hidden"].size() == (cleared('D') ? 0 : 1));
    } else {
      assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
      assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"switch","name":"Light","output":"OUT12_1","voltage":12}]})"));
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
      assert(run(ventSensor));
      assert(run(R"({"cmd":"set_targets","temperature_c":24,"humidity_pct":60})"));
      assert(run(R"({"cmd":"set_dashboard_layout","expected_layout_revision":0,"layout":{"hidden":["climate.co2_ppm"],"wide":[],"order":[],"sources":[],"sourceCards":[]}})"));
      const std::string confirm = std::string(R"(,"confirm":true,"boot_session_id":")") + founderApp::bootSession() + R"("})";
      const std::string scopes = "EVTD";
      const char* keys[] = {"founder-devices/configuration", "founder-app/virtual-sensors",
                            "founder-app/targets", "founder-app/dashboard"};
      const char* commands[] = {
        R"({"cmd":"reset_equipment","expected_revision":1)",
        R"({"cmd":"reset_virtual_sensors","expected_revision":1)",
        R"({"cmd":"reset_climate_targets","expected_targets":{"temperature_c":24,"humidity_pct":60})",
        R"({"cmd":"reset_dashboard_layout","expected_layout_revision":1)"
      };
      for (unsigned step = 0; step < order.size(); ++step) {
        const auto i = scopes.find(order[step]);
        assert(i < scopes.size());
        const auto before = testNvs::data;
        if (step == completed) testNvs::failKey = keys[i];
        assert(run((commands[i] + confirm).c_str()) == (step < completed));
        assert(restMode_isEnabled());
        if (step == completed) {
          assert(testNvs::data == before);
          break;
        }
        auto changed = testNvs::data;
        assert(changed.at(keys[i]) != before.at(keys[i]));
        changed[keys[i]] = before.at(keys[i]);
        assert(changed == before);
      }
      saveNvs(argv[2]);
    }
    for (const auto& port : founder::OUTPUTS) assert(!highWrites[port.pin]);
    assert(!positiveFanWrites);
    return 0;
  }
  if (!strcmp(mode, "--scoped-reset")) {
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(run(R"({"cmd":"set_targets","temperature_c":24,"humidity_pct":60})"));
    assert(run(R"({"cmd":"set_dashboard_layout","expected_layout_revision":0,"layout":{"hidden":[],"wide":[],"order":[],"sources":[],"sourceCards":[]}})"));
    const auto before = testNvs::data;
    const auto writes = testNvs::writeAttempts;
    const auto pins = outputDriverWrites;
    const std::string boot = std::string(R"(,"boot_session_id":")") + founderApp::bootSession() + '"';
    const std::string targets = R"({"cmd":"reset_climate_targets","expected_targets":{"temperature_c":24,"humidity_pct":60})";
    const std::string layout = R"({"cmd":"reset_dashboard_layout","expected_layout_revision":1)";
    const std::string sensor = R"({"cmd":"reset_virtual_sensors","expected_revision":0)";
    const std::string fan = R"({"cmd":"repair_fan_policy","fan":2)";
    const std::string budget = R"({"cmd":"repair_pump_budget","expected_revision":0)";
    auto rejected = [](const std::string& request) {
      String response;
      assert(!founderApp::command(request.c_str(), response));
      JsonDocument reply;
      assert(!deserializeJson(reply, response) && reply["error"] == "RESET_SCOPE");
    };
    for (const auto& base : {targets, layout, sensor, fan, budget}) {
      for (const char* confirm : {"false", "null", "1", "\"true\""})
        rejected(base + boot + R"(,"confirm":)" + confirm + "}");
      rejected(base + R"(,"confirm":true})");
      for (const char* field : {"scope", "layout", "enabled", "equipment", "reset_equipment"})
        rejected(base + boot + ",\"" + field + "\":true}");
    }
    rejected(targets.substr(0, targets.size() - 1) + R"(,"timezone":"UTC"})" + boot + "}");
    assert(before == testNvs::data && writes == testNvs::writeAttempts && pins == outputDriverWrites);
    const auto resetTargets = targets + boot + R"(,"confirm":true,"cmd_id":"clear-targets"})";
    const auto resetLayout = layout + boot + R"(,"confirm":true})";
    assert(run(resetTargets.c_str()));
    assert(!run(resetTargets.c_str()));
    auto remaining = testNvs::data;
    assert(remaining.at("founder-app/targets") != before.at("founder-app/targets"));
    remaining["founder-app/targets"] = before.at("founder-app/targets");
    assert(remaining == before);
    testNvs::failKey = "founder-app/dashboard";
    const auto afterTargets = testNvs::data;
    assert(!run(resetLayout.c_str()) && testNvs::data == afterTargets);
    testNvs::failKey.clear();
    assert(run(resetLayout.c_str()));
    assert(!run(resetLayout.c_str()));
    remaining = testNvs::data;
    assert(remaining.at("founder-app/dashboard") != before.at("founder-app/dashboard"));
    remaining["founder-app/dashboard"] = before.at("founder-app/dashboard");
    assert(remaining == afterTargets && pins == outputDriverWrites && restMode_isEnabled());
    std::cout << "Reset scopes: 51 malformed requests and a failed second reset preserved separate settings\n";
    return 0;
  }
  if (!strcmp(mode, "--dashboard-layout")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    auto snapshot = [&] {
      server.request("/api/v1/dashboard/layout", HTTP_GET);
      JsonDocument result;
      assert(server.code == 200 && !deserializeJson(result, server.body));
      return result;
    };
    const auto initial = snapshot();
    assert(initial["revision"] == 0 && initial["layout"].isNull());
    const auto priorRevision = founderEquipment::localRevision();
    const auto priorWrites = outputDriverWrites;
    const char* valid = R"({"hidden":["climate.co2_ppm"],"order":["climate.temperature_c","SHT4x@ch0/0x44|climate.humidity_pct"],"wide":[],"sources":[["climate.temperature_c","SHT4x@ch0/0x44"]],"sourceCards":["SHT4x@ch0/0x44|climate.humidity_pct"]})";
    auto sendLayout = [&](unsigned revision, const char* layout) {
      server.requestHeaders["Content-Type"] = "application/json";
      std::string body = "{\"cmd\":\"set_dashboard_layout\",\"expected_layout_revision\":" +
                         std::to_string(revision) + ",\"layout\":" + layout + "}";
      server.setRequestBody(body.c_str());
      server.request("/api/v1/control", HTTP_POST);
      return server.code;
    };
    assert(sendLayout(0, valid) == 200);
    const auto saved = snapshot();
    assert(saved["version"] == 1 && saved["revision"] == 1);
    assert(saved["layout"]["sources"][0][1] == "SHT4x@ch0/0x44");
    const auto stored = testNvs::data.at("founder-app/dashboard");
    const auto checkLayoutError = [&](const char* error) {
      JsonDocument body;
      assert(server.code == 400 && !deserializeJson(body, server.body));
      assert(body["ok"] == false && body["message"].is<const char*>() && body["error"] == error);
    };
    const auto dashboardWrites = testNvs::writeAttempts;
    testNvs::missKeyOnce = "founder-app/dashboard";
    assert(sendLayout(0, R"({"hidden":[],"order":[],"wide":[],"sources":[],"sourceCards":[]})") == 400);
    checkLayoutError("DASHBOARD_LAYOUT_UNAVAILABLE");
    testNvs::missKeyOnce = "founder-app/dashboard";
    server.request("/api/v1/dashboard/layout", HTTP_GET);
    assert(server.code == 503);
    assert(statusJson()["snapshot_http_timing"]["dashboard_layout"]["unavailable_count"] == 1);
    assert(testNvs::data.at("founder-app/dashboard") == stored && testNvs::writeAttempts == dashboardWrites);
    assert(snapshot()["revision"] == 1);
    assert(sendLayout(0, valid) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_REVISION");
    assert(sendLayout(1, R"({"hidden":[],"order":[],"wide":[],"sources":[],"sourceCards":["card<script>"]})") == 400);
    checkLayoutError("DASHBOARD_LAYOUT_INVALID");
    std::string oversized = R"({"hidden":[],"wide":[],"sources":[],"sourceCards":[],"order":[)";
    for (unsigned i = 0; i < 90; ++i) {
      if (i) oversized += ',';
      oversized += '"' + std::string(95, 'a') + '"';
    }
    oversized += "]}";
    assert(sendLayout(1, oversized.c_str()) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_SERIALIZE");
    testNvs::failKey = "founder-app/dashboard";
    assert(sendLayout(1, valid) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_WRITE");
    testNvs::failKey.clear();
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == "founder-app/dashboard") testNvs::data.at(key) = stored;
    };
    assert(sendLayout(1, valid) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_WRITE");
    assert(!run(R"({"cmd":"reset_dashboard_layout","expected_layout_revision":1})"));
    testNvs::afterWrite = {};
    assert(snapshot()["revision"] == 1 && testNvs::data.at("founder-app/dashboard") == stored);
    assert(restMode_isEnabled() && founderEquipment::localRevision() == priorRevision &&
           outputDriverWrites == priorWrites);
    founderApp::settingsBegin();
    assert(snapshot()["revision"] == 1);
    const auto afterReboot = testNvs::data;
    server.setRequestBody(R"({"cmd":"reset_dashboard_layout","expected_layout_revision":0})");
    server.request("/api/v1/control", HTTP_POST);
    checkLayoutError("DASHBOARD_LAYOUT_REVISION");
    assert(testNvs::data == afterReboot);
    assert(run(R"({"cmd":"reset_dashboard_layout","expected_layout_revision":1})"));
    const auto cleared = snapshot();
    assert(cleared["revision"] == 2 && cleared["layout"]["sources"].is<JsonArrayConst>() &&
           cleared["layout"]["sources"].size() == 0);
    auto isolated = testNvs::data;
    isolated["founder-app/dashboard"] = stored;
    assert(isolated == afterReboot && founderEquipment::localRevision() == priorRevision);
    // Legacy JSON is read without writes. Its next save upgrades the same NVS key.
    const auto legacy = std::string(R"({"version":1,"revision":1,"layout":)") + valid + '}';
    auto& bytes = testNvs::data.at("founder-app/dashboard");
    bytes.assign(legacy.begin(), legacy.end());
    const auto readsOnly = testNvs::writeAttempts;
    assert(snapshot()["revision"] == 1 && testNvs::writeAttempts == readsOnly);
    assert(sendLayout(1, valid) == 200 && snapshot()["revision"] == 2);
    const auto checked = bytes;
    const auto beforeFaults = testNvs::writeAttempts;
    for (size_t i = 0; i < checked.size(); ++i) {
      bytes[i] ^= 1;
      assert(sendLayout(2, valid) == 400);
      checkLayoutError("DASHBOARD_LAYOUT_UNAVAILABLE");
      bytes[i] ^= 1;
    }
    for (size_t length = 0; length < checked.size(); ++length) {
      bytes.assign(checked.begin(), checked.begin() + length);
      assert(sendLayout(2, valid) == 400);
      checkLayoutError("DASHBOARD_LAYOUT_UNAVAILABLE");
    }
    assert(testNvs::writeAttempts == beforeFaults && outputDriverWrites == priorWrites);
    const auto maxRevision = std::string(R"({"version":1,"revision":4294967295,"layout":)") + valid + '}';
    testNvs::data["founder-app/dashboard"].assign(maxRevision.begin(), maxRevision.end());
    assert(sendLayout(UINT32_MAX, valid) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_REVISION_LIMIT");
    testNvs::data["founder-app/dashboard"] = {'{'};
    assert(sendLayout(2, valid) == 400);
    checkLayoutError("DASHBOARD_LAYOUT_UNAVAILABLE");
    server.request("/api/v1/dashboard/layout", HTTP_GET);
    assert(server.code == 503 && server.usedSendP);
    const auto status = statusJson();
    assert(status["healthy"] == true);
    const auto timing = status["snapshot_http_timing"]["dashboard_layout"];
    // One inconsistent lookup and one malformed record.
    assert(timing["last_status"] == 503 && timing["unavailable_count"] == 2 && timing["send_failure_count"] == 0);
    return 0;
  }
  if (!strcmp(mode, "--event-pages")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    for (unsigned i = 0; i < founderEvents::Capacity + 2; ++i) founderEvents::configuration(i);
    JsonDocument result;
    auto readPage = [&] {
      server.request("/api/v1/events", HTTP_GET);
      assert(server.code == 200 && !deserializeJson(result, server.body));
      return result["event_log"].as<JsonObjectConst>();
    };
    const auto full = readPage();
    const auto total = full["total"].as<uint64_t>();
    assert(full["events"].size() == founderEvents::Capacity && full["returned_count"].isUnbound());
    assert(full["boot_session_id"].isUnbound());
    server.arguments["limit"] = "2";
    const auto first = readPage();
    assert(first["count"] == founderEvents::Capacity && first["returned_count"] == 2);
    const auto pageBoot = first["boot_session_id"].as<std::string>();
    assert(pageBoot.size() == 16 && pageBoot == statusJson()["boot_session_id"].as<std::string>());
    assert(first["events"][0]["sequence"] == total && first["events"][1]["sequence"] == total - 1);
    assert(first["next_before_sequence"] == total - 1);
    founderEvents::configuration(100);  // An event arrives while the client is between pages.
    server.arguments["before_sequence"] = std::to_string(total - 1).c_str();
    server.arguments["boot_session_id"] = pageBoot.c_str();
    const auto second = readPage();
    assert(second["events"][0]["sequence"] == total - 2 && second["events"][1]["sequence"] == total - 3);
    const auto oldest = total + 2 - founderEvents::Capacity;
    server.arguments["before_sequence"] = std::to_string(oldest + 1).c_str();
    const auto ending = readPage();
    assert(ending["returned_count"] == 1 && ending["events"][0]["sequence"] == oldest);
    assert(ending["next_before_sequence"].isNull());
    server.arguments["before_sequence"] = "1";
    const auto empty = readPage();
    assert(empty["returned_count"] == 0 && empty["events"].size() == 0 && empty["next_before_sequence"].isNull());
    for (const auto* invalid : {"", "0", "65", "-2", "2x"}) {
      server.arguments["limit"] = invalid;
      server.request("/api/v1/events", HTTP_GET);
      assert(server.code == 400 && !deserializeJson(result, server.body) && result["error"] == "EVENT_PAGE_QUERY");
    }
    server.arguments = {{"before_sequence", "18446744073709551616"}};
    server.request("/api/v1/events", HTTP_GET);
    assert(server.code == 400);
    assert(statusJson()["event_log"]["returned_count"].isUnbound());
    server.arguments = {{"boot_session_id", "0123456789ABCDE!"}};
    server.request("/api/v1/events", HTTP_GET);
    assert(server.code == 400 && !deserializeJson(result, server.body) && result["error"] == "EVENT_PAGE_QUERY");

    founderApp::bootSafetyBegin("POWER_ON");
    founderEvents::begin();
    server.arguments = {{"boot_session_id", pageBoot.c_str()}, {"before_sequence", "1"}};
    server.request("/api/v1/events", HTTP_GET);
    assert(server.code == 409 && server.responseHeaders.at("Cache-Control") == "no-store");
    assert(!deserializeJson(result, server.body) && result["error"] == "EVENT_PAGE_BOOT_SESSION");
    server.arguments = {{"limit", "2"}};
    const auto restarted = readPage();
    assert(restarted["boot_session_id"].as<std::string>() != pageBoot);
    assert(restarted["returned_count"] == 1 && restarted["events"][0]["sequence"] == 1);
    assert(restarted["events"][0]["category"] == "system");
    return 0;
  }
  if (!strcmp(mode, "--profile-catalog")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto stored = testNvs::data;
    server.request("/api/v1/profiles/catalog", HTTP_GET);
    assert(server.code == 200 && server.body.length() <= 65536);
    JsonDocument catalog;
    assert(!deserializeJson(catalog, server.body));
    assert(catalog["format"] == "grova-bundled-profile-catalog" && catalog["schema_version"] == 1);
    const auto entries = catalog["profiles"].as<JsonArrayConst>();
    assert(entries.size() > 0 && entries.size() <= 24);
    server.requestHeaders["Content-Type"] = "application/json";
    for (auto entry : entries) {
      const char* raw = entry["profile"];
      assert(raw && strlen(raw) <= 12288);
      JsonDocument profile;
      assert(!deserializeJson(profile, raw));
      assert(profile["format"] == "grova-application-profile" && profile["schema_version"] == 1);
      for (const auto* field : {"id", "version", "name", "category", "author", "license"}) {
        const char* value = entry[field];
        assert(value && profile[field] == value);
      }
      server.setRequestBody(raw);
      server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
      if (server.code != 200) std::cerr << server.code << ' ' << server.body.c_str() << '\n';
      assert(server.code == 200);
    }
    setupPortalActive = true;
    server.localAddress = 2;
    server.request("/api/v1/profiles/catalog", HTTP_GET);
    assert(server.code == 403);
    assert(restMode_isEnabled() && testNvs::data == stored);
    return 0;
  }
  if (!strcmp(mode, "--http-origin")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Host"] = "grova.local:80";
    server.requestHeaders["Content-Type"] = "application/json";
    const auto stored = testNvs::data;
    const auto outputWrites = outputDriverWrites;
    const auto posts = operationalPosts(server);
    const auto rejectAll = [&] {
      for (const auto& path : posts) {
        const auto* route = path.c_str();
        server.setRequestBody(R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"origin-check"})");
        server.request(route, HTTP_POST);
        assert(server.code == 403 && server.indexedArgumentReads == 0);
        JsonDocument error;
        assert(!deserializeJson(error, server.body) && error["error"] == "REQUEST_ORIGIN");
        assert(server.responseHeaders["Cache-Control"] == "no-store");
        assert(testNvs::data == stored && outputDriverWrites == outputWrites && restMode_isEnabled());
      }
    };
    for (const auto* origin : {"null", "https://grova.local", "http://grova.local:8000",
                              "http://grova.local/path", "http://grova.local.example",
                              "http://other.example"}) {
      server.requestHeaders["Origin"] = origin;
      rejectAll();
    }
    server.requestHeaders["Sec-Fetch-Site"] = "same-origin";
    rejectAll();  // A matching site claim never overrides a foreign Origin.
    for (const auto* site : {"cross-site", "same-site", "none", "unknown"}) {
      server.requestHeaders["Sec-Fetch-Site"] = site;
      server.requestHeaders.erase("Origin");
      rejectAll();
      server.requestHeaders["Origin"] = "http://GROVA.local";
      rejectAll();
    }
    server.requestHeaders["Sec-Fetch-Site"] = "same-origin";
    for (const auto& path : posts) {
      server.setRequestBody("{}");
      server.requestHeaders["Content-Type"] = "text/plain";
      server.request(path.c_str(), HTTP_POST);
      assert(server.code == 415 && server.indexedArgumentReads == 0);
      server.requestHeaders["Content-Type"] = "application/json";
      server.declaredBodyLength = 65536;
      server.request(path.c_str(), HTTP_POST);
      assert(server.code == (path == "/api/v1/control" ? 400 : 413));
      assert(server.indexedArgumentReads == 0 && testNvs::data == stored && outputDriverWrites == outputWrites);
    }
    server.setRequestBody(R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"origin-check"})");
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && !restMode_isEnabled());
    server.setRequestBody("{}");
    server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
    assert(server.code == 400 && server.indexedArgumentReads == 1);
    server.requestHeaders.erase("Origin");
    server.requestHeaders.erase("Sec-Fetch-Site");
    server.setRequestBody(R"({"cmd":"stop_all"})");
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && restMode_isEnabled());
    checkConcurrentOrigins(server);
    std::cout << "Founder operational POST origin checks and local client compatibility passed\n";
    return 0;
  }
  if (!strcmp(mode, "--exact-signal")) {
    constexpr char climate[] = "SHT4x@ch0/0x44";
    const uint32_t stamp = UINT32_MAX - 100;
    nowMs = 10;
    signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 25, climate, stamp);
    signalRegistry_publishAt(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, climate, stamp);
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Room","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    const auto state = statusJson();
    const auto named = state["virtual_sensors"]["items"][0]["source"].as<std::string>();
    assert(!named.empty());
    founderWeb::begin();
    auto& server = *testWeb::started;
    JsonDocument sample;
    const auto read = [&](const char* source, const char* signal, unsigned code = 200) {
      server.arguments = {{"source", source}, {"signal", signal}};
      server.request("/api/v1/signals", HTTP_GET);
      assert(server.code == int(code) && !deserializeJson(sample, server.body));
      if (code == 200) assert(sample["source"] == source && sample["signal"] == signal);
    };
    const auto before = testNvs::data;
    read(climate, "climate.temperature_c");
    assert(sample["value"] == 25 && sample["unit"] == "C" && sample["quality"] == "OK");
    assert(sample["sampled_at_ms"] == stamp && sample["age_ms"] == 111);
    read(named.c_str(), "climate.air_vpd_kpa");
    const float vpd = sample["value"];
    assert(vpd > 1.5f && vpd < 1.7f && sample["unit"] == "kPa" && sample["quality"] == "OK");
    assert(sample["sampled_at_ms"] == stamp && sample["age_ms"] == 111);
    const auto rule = founderAutomation::ReadingAt{uint32_t(millis())}(founderAutomation::AirVpdSignal, named.c_str());
    assert(rule.valid && fabsf(rule.value - vpd) < 0.001f && rule.ageMs == 111);
    read("SHT4x@ch7/0x44", "climate.temperature_c");
    assert(sample["quality"] == "MISSING" && sample["value"].isNull() && sample["age_ms"].isNull());
    nowMs = stamp + founderAutomation::InputMaxAgeMs;
    read(named.c_str(), "climate.air_vpd_kpa");
    assert(sample["quality"] == "STALE" && sample["value"].isNull());
    read(climate, "climate.temperature_c");
    assert(sample["quality"] == "STALE" && sample["value"].isNull());
    read(climate, "made.up", 404);
    assert(sample["error"] == "SIGNAL_NOT_FOUND");
    auto& inputs = founderMqttInputs::bank();
    JsonDocument bindings;
    assert(!deserializeJson(bindings, R"([{"id":"room","signal":"climate.humidity_pct"},{"id":"two","signal":"light.lux"},{"id":"three","signal":"climate.temperature_c"},{"id":"fourth","signal":"climate.co2_ppm"}])"));
    assert(inputs.parse(bindings.as<JsonVariantConst>()));
    constexpr char payload[] = R"({"v":1,"epoch_s":100,"unit":"%","value":0})";
    assert(inputs.accept(0, payload, sizeof(payload)-1, 100, nowMs));
    read("mqtt/room", "climate.humidity_pct");
    assert(sample["value"] == 0 && sample["quality"] == "OK" && sample["age_upper_bound_ms"] == 1000);
    assert(sample["sample_epoch_s"] == 100);
    assert(sample["age_ms"].isNull() && sample["sampled_at_ms"].isNull());
    server.arguments.clear();
    server.request("/api/v1/signals", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(sample, server.body));
    assert(sample["mqtt_inputs"][0]["source"] == "mqtt/room" && sample["mqtt_inputs"][0]["value"] == 0);
    JsonDocument expected;
    founderMqttInputs::appendReadings(expected.to<JsonArray>(), nowMs);
    assert(sample["mqtt_inputs"].size() == founderMqttInputs::Capacity);
    assert(sample["mqtt_inputs"].as<JsonArrayConst>() == expected.as<JsonArrayConst>());
    assert(sample["mqtt_inputs"][3]["quality"] == "MISSING" && sample["mqtt_inputs"][3]["sample_epoch_s"].isUnbound());
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char prefix[] = R"({"id":"fourth")";
      return size >= sizeof(prefix) - 1 && !memcmp(data, prefix, sizeof(prefix) - 1);
    };
    server.request("/api/v1/signals", HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && !deserializeJson(sample, server.body) && sample["error"] == "SIGNALS_UNAVAILABLE");
    server.request("/api/v1/signals", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(sample, server.body));
    assert(sample["mqtt_inputs"].as<JsonArrayConst>() == expected.as<JsonArrayConst>());
    server.arguments = {{"source", climate}};
    server.request("/api/v1/signals", HTTP_GET);
    assert(server.code == 400 && !deserializeJson(sample, server.body) && sample["error"] == "SIGNAL_QUERY");
    founderHistory::begin();
    founderHistory::loop();
    nowMs += 30000;
    founderHistory::loop();
    server.arguments = {{"source", "mqtt/room"}, {"signal", "climate.humidity_pct"}, {"sample_ages", "1"}};
    server.request("/api/v1/history", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(sample, server.body));
    auto series = sample["series"][0];
    assert(series["source"] == "mqtt/room" && series["values"].size() == 2);
    assert(series["values"][0].is<float>() && series["values"][0] == 0 && series["values"][1].isNull());
    assert(series["sample_age_ms"].size() == 2 && series["sample_age_ms"][0].isNull() &&
           series["sample_age_ms"][1].isNull());
    assert(testNvs::data == before && restMode_isEnabled());
    return 0;
  }
  if (!strcmp(mode, "--preview-sensor-redundancy")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    nowMs = 100;  // The second valid sample can precede uptime wrap.
    const char* primary = "SHT4x@ch0/0x44";
    const char* fallback = "SHT4x@ch1/0x44";
    JsonDocument request;
    request["signal"] = "climate.temperature_c";
    request["sources"].add(primary);
    request["sources"].add(fallback);
    request["max_spread"] = 2;
    request["quorum"] = 2;
    const auto check = [&](const char* state, const char* selected) {
      String body;
      serializeJson(request, body);
      server.setRequestBody(body);
      server.request("/api/v1/sensors/redundancy/preview", HTTP_POST);
      JsonDocument reply;
      assert(!deserializeJson(reply, server.body) && server.code == (state ? 200 : 400));
      if (state) {
        assert(reply["max_sample_skew_ms"] == 2000);
        assert(reply["cube_id"] == founderApp::deviceId());
        assert(reply["state"] == state && reply["boot_session_id"] == founderApp::bootSession());
        if (selected) assert(reply["selected_source"] == selected);
        else assert(reply["selected_source"].isUnbound() && reply["value"].isUnbound());
      } else assert(reply["error"] == "SENSOR_POLICY_INVALID");
      assert(testNvs::data == stored && outputDriverWrites == writes);
    };
    signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 28, primary, nowMs);
    founderDevices::secondClimateSample = uint32_t(nowMs - 2000);
    check("primary", primary);
    request["max_spread"] = 1.99;
    check("disagreement", nullptr);
    request["max_spread"] = 2;
    --founderDevices::secondClimateSample;
    check("sample_skew", nullptr);
    founderDevices::secondClimateSample = nowMs;
    signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 28, primary, uint32_t(nowMs - 10000));
    check("below_quorum", nullptr);
    request["quorum"] = 1;
    check("fallback", fallback);
    signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 29, primary, nowMs);
    check("primary", primary);
    // A live diagnostic at the skew boundary uses one reference time even as
    // millis() advances between successive calls and across uptime wrap.
    founderAutomation::Config config;
    config.count = 1;
    auto policy = std::make_shared<founderAutomation::SourcePolicy>();
    SignalId signal;
    assert(founderApp::readSourcePolicy(request.as<JsonObjectConst>(), signal, *policy));
    auto& rule = config.rules[0];
    strcpy(rule.source, primary);
    rule.signal = signal;
    rule.sourcePolicy = policy;
    nowMs = 1;
    founderDevices::secondClimateSample = uint32_t(nowMs - 2000);
    signalRegistry_publishAt(signal, 29, primary, nowMs);
    millisStep = 1;
    JsonDocument detail;
    founderAutomation::appendDecision(detail.to<JsonObject>(), {}, config);
    millisStep = 0;
    const auto input = detail["automation_status"]["rules"][0];
    assert(input["selection_reason"] == "primary" && input["age_ms"] == 0);
    request["sources"][1] = primary;
    check(nullptr, nullptr);
    request["sources"][1] = "VEML7700@ch0/0x10";
    check(nullptr, nullptr);
    std::cout << "Redundancy preview: quorum, exact fallback, disagreement, skew and recovery passed\n";
    return 0;
  }
  if (!strcmp(mode, "--usage-meter") || !strcmp(mode, "--usage-meter-load")) {
    assert(argc == 3);
    const char* key = "founder-app/usage-meters";
    auto meters = [] {
      JsonDocument doc;
      founderUsage::append(doc.to<JsonObject>());
      return doc;
    };
    auto request = [&](const char* action, const char* output = "OUT5_1") {
      JsonDocument body;
      body["cmd"] = "usage_meter";
      body["boot_session_id"] = founderApp::bootSession();
      body["action"] = action;
      body["confirm"] = true;
      body["output"] = output;
      body["expected_revision"] = meters()["revision"].as<uint32_t>();
      body["expected_equipment_revision"] = founderEquipment::localRevision();
      if (!strcmp(action, "start")) {
        body["unit"] = "mL";
        body["rate_milli"] = 2500;
        body["threshold_milli"] = 250;
      }
      return body;
    };
    const auto sendMeter = [&](const JsonDocument& req, bool remote = false) {
      const auto writes = outputDriverWrites;
      String body;
      serializeJson(req, body);
      const bool ok = run(body.c_str(), remote);
      assert(writes == outputDriverWrites);
      return ok;
    };
    const auto pulse = [&](unsigned ms) {
      assert(founderApp::setRest(false) && founderDigital::pulse(1, ms));
      nowMs += ms;
      testTimer::fire();
      assert(!founderDigital::on(1) && founderApp::setRest(true));
    };
    if (!strcmp(mode, "--usage-meter-load")) {
      assert(meters()["items"][0]["state"] == "saved");
      // The second 32-byte meter is OUT5_1. Its 100 ms cannot
      // originate from an empty start count, even with a valid checksum.
      {
        Preferences storage;
        assert(storage.begin("founder-app", false));
        auto& record = testNvs::data.at(key);
        const auto original = record;
        assert(record.size() == 112 && record[32] == 100 && record[40] == 1);
        record[40] = 0;
        const size_t end = record.size() - sizeof(uint32_t);
        const auto sum = founderStorage::bytesChecksum(record.data(), end);
        memcpy(record.data() + end, &sum, sizeof(sum));
        const auto attempts = testNvs::writeAttempts;
        founderUsage::begin(storage, true);
        assert(meters()["settings_ok"] == false && meters()["items"].isUnbound());
        assert(statusJson()["local_records"]["usage_meters"].isNull());
        assert(testNvs::writeAttempts == attempts);
        record = original;
        founderUsage::begin(storage, true);
        assert(meters()["items"][0]["starts"] == 1);
      }
      pulse(80);  // Before resume. Exclude from this and all future windows.
      assert(meters()["items"][0]["on_ms"] == 100);
      assert(!sendMeter(request("save")));
      const auto resume = request("resume");
      const auto attempts = testNvs::writeAttempts;
      assert(sendMeter(resume) && !sendMeter(resume) && testNvs::writeAttempts == attempts);
      pulse(120);
      const auto totals = meters();
      assert(totals["items"][0]["on_ms"] == 220 && totals["items"][0]["starts"] == 2);
      assert(fabs(totals["items"][0]["estimated"].as<double>() - 0.55) < 1e-6);
      testNvs::failKey = key;
      assert(!sendMeter(request("save")) && meters()["items"][0]["saved_on_ms"] == 100);
      testNvs::failKey.clear();
      assert(sendMeter(request("save")) && meters()["items"][0]["saved_on_ms"] == 220);
      assert(!sendMeter(request("save")) && meters()["items"][0]["on_ms"] == 220);
      String message;
      assert(founderEquipment::resetAssignments(1, message));
      assert(meters()["items"][0]["state"] == "assignment_changed");
      assert(meters()["items"][0]["estimated"].isUnbound() && !sendMeter(request("save")));
      assert(sendMeter(request("clear")));
      testNvs::failCommitKey = key;
      assert(!sendMeter(request("clear", "OUT12_2")) && meters()["settings_ok"] == false);
      testNvs::failCommitKey.clear();
      Preferences store;
      assert(store.begin("founder-app", false));
      const auto bytes = testNvs::data.at(key);
      assert(bytes.size() == 112);
      for (size_t i = 0; i < bytes.size(); ++i) {
        testNvs::data[key][i] ^= 1;
        founderUsage::begin(store, true);
        assert(meters()["settings_ok"] == false);
        testNvs::data[key][i] ^= 1;
      }
      founderUsage::begin(store, true);
      assert(meters()["settings_ok"] == true && meters()["items"].size() == 0);
      std::cout << "Meter restart: gap exclusion, exact deltas, assignment invalidation and storage faults passed\n";
      return 0;
    }
    CommandUsage total{};
    using founderUsage::addWindow;
    using founderUsage::reached;
    assert(!addWindow({}, {2,1}, {1,1}, total) && !addWindow({}, {1,2}, {2,1}, total));
    assert(!addWindow({}, {}, {10,UINT32_MAX}, total));
    assert(!addWindow({0,UINT32_MAX-1}, {}, {1,1}, total));
    assert(!addWindow({(uint64_t(1)<<53)-1,0}, {}, {1,0}, total));
    assert(!reached(333, 3, 1, true) && reached(334, 3, 1, true));
    assert(!reached(3599999, UINT32_MAX, UINT32_MAX, false) && reached(3600000, UINT32_MAX, UINT32_MAX, false));
    JsonDocument config;
    assert(!deserializeJson(config, rebootConfig));
    auto outlet = config["equipment"].add<JsonObject>();
    outlet["id"] = "dev3";
    outlet["profile"] = "switch";
    outlet["name"] = "Outlet";
    outlet["output"] = "OUT12_2";
    outlet["voltage"] = 12;
    String equipment;
    serializeJson(config, equipment);
    assert(run(equipment.c_str()));
    pulse(50);
    const auto before = testNvs::writeAttempts;
    auto start = request("start");
    for (auto field : {"boot_session_id","confirm","expected_revision","expected_equipment_revision","threshold_milli"}) {
      auto bad = start;
      bad.remove(field);
      assert(!sendMeter(bad));
    }
    auto bad = start;
    bad["rate_milli"] = 0;
    assert(!sendMeter(bad));
    bad["rate_milli"] = 1.5;
    assert(!sendMeter(bad));
    bad = start;
    bad["expected_equipment_revision"] = 0;
    assert(!sendMeter(bad));
    assert(!sendMeter(start, true) && !sendMeter(request("start", "OUT12_1")));
    assert(!sendMeter(request("start", "0_10V_OUT_1")) && !sendMeter(request("start", "OUT12_2")));
    assert(testNvs::writeAttempts == before && sendMeter(start) && !sendMeter(start));
    auto power = request("start", "OUT12_2");
    power["unit"] = "Wh";
    power["rate_milli"] = 36000;
    power["threshold_milli"] = 10;
    assert(sendMeter(power));
    const auto savedMeters = statusJson()["local_records"]["usage_meters"][1].as<uint32_t>();
    assert(savedMeters && statusJson()["local_records"]["usage_meters"][0] == 2);
    assert(founderApp::setRest(false));
    const auto writes = testNvs::writeAttempts;
    founderDigital::set(2, true);
    assert(founderDigital::pulse(1, 100));
    nowMs += 99;
    assert(meters()["items"][0]["threshold_reached"] == false);
    nowMs++;
    testTimer::fire();
    nowMs += 900;
    auto report = statusJson();
    const auto rows = report["usage_meters"]["items"];
    assert(report["local_records"]["usage_meters"][1] == savedMeters);
    assert(rows.size() == 2 && rows[0]["threshold_reached"] == true && rows[1]["threshold_reached"] == true);
    assert(rows[0]["on_ms"] == 100 && rows[0]["starts"] == 1 && rows[0]["estimated"] == 0.25);
    assert(rows[1]["on_ms"] == 1000 && fabs(rows[1]["estimated"].as<double>() - 0.01) < 1e-7);
    assert(!sendMeter(request("save")) && testNvs::writeAttempts == writes);
    assert(founderApp::setRest(true));
    auto save = request("save");
    assert(sendMeter(save) && !sendMeter(save) && sendMeter(request("save", "OUT12_2")));
    assert(statusJson()["local_records"]["usage_meters"][1] != savedMeters);
    saveNvs(argv[2]);
    std::cout << "Commanded usage windows: timed and switched loads, flow, energy, thresholds and overflow passed\n";
    return 0;
  }
  if (!strcmp(mode, "--zone-config") || !strcmp(mode, "--zone-load")) {
    assert(argc == 3 && restMode_isEnabled());
    const bool reload = !strcmp(mode, "--zone-load");
    JsonDocument config;
    assert(!deserializeJson(config, R"({"cmd":"configure_equipment","expected_revision":0,"start_plans":false,"equipment":[],"fan_ports":[]})"));
    for (unsigned i = 0; i < 2; ++i) {
      auto fan = config["fan_ports"].add<JsonObject>();
      fan["enabled"] = true;
      fan["name"] = i ? "South" : "North";
      fan["zone"] = i ? "south" : "north";
      fan["mode"] = "automatic";
      auto control = fan["automation"].to<JsonObject>();
      control["fallback_percent"] = 0;
      auto rule = control["rules"].to<JsonArray>().add<JsonObject>();
      rule["signal"] = "climate.temperature_c";
      rule["source"] = i ? "SHT4x@ch1/0x44" : "SHT4x@ch0/0x44";
      rule["target"] = 25;
      rule["band"] = 5;
      rule["delay_s"] = 0;
      rule["direction"] = "lower";
    }
    auto analog = config["equipment"].add<JsonObject>();
    analog["id"] = "dev1";
    analog["name"] = "North secondary";
    analog["profile"] = "fan_0_10v";
    analog["output"] = "0_10V_OUT_1";
    analog["mode"] = "automatic";
    analog["zone"] = "north";
    analog["automation"].set(config["fan_ports"][0]["automation"]);
    const auto submit = [](const JsonDocument& doc) {
      String message;
      serializeJson(doc, message);
      return run(message.c_str());
    };
    founderDevices::secondClimateSample = nowMs;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 24, "SHT4x@ch0/0x44");
    if (!reload) {
      const auto before = testNvs::data;
      for (auto name : {"North", "bad/value", "", "white space", "012", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"}) {
        auto bad = config;
        bad["fan_ports"][0]["zone"] = name;
        assert(!submit(bad));
      }
      auto bad = config;
      bad["fan_ports"][0]["zone"] = nullptr;
      assert(!submit(bad));
      bad = config;
      bad["fan_ports"][0]["enabled"] = false;
      assert(!submit(bad));
      bad = config;
      bad["schema"] = 8;
      assert(!submit(bad));
      bad = config;
      auto other = bad["equipment"].add<JsonObject>();
      other.set(config["equipment"][0]);
      other["id"] = "dev2";
      other["zone"] = "south";
      assert(!submit(bad));  // two owners, one primary
      other["output"] = "0_10V_OUT_2";
      bad["equipment"][0]["profile"] = "light_0_10v";
      other["profile"] = "light_0_10v";
      for (auto row : bad["equipment"].as<JsonArray>()) {
        row["power_output"] = "OUT5_1";
        row["power_voltage"] = 5;
      }
      assert(!submit(bad));  // two primaries, one companion
      other["power_output"] = "OUT12_1";
      other["power_voltage"] = 12;
      String validation;
      assert(founderEquipment::configure(bad.as<JsonObjectConst>(), validation, true));
      assert(testNvs::data == before && submit(config) && !submit(config));
    }
    assert(restMode_isEnabled() && founderEquipment::localRevision() == 1);
    const auto report = statusJson();
    assert(report["fan_ports"][0]["zone"] == "north" && report["fan_ports"][1]["zone"] == "south");
    assert(report["equipment"][0]["zone"] == "north");
    String exported, error;
    JsonDocument restore;
    assert(founderEquipment::backup(exported));
    JsonDocument backup;
    assert(!deserializeJson(backup, exported) && backup["configuration"]["schema"] == 9);
    assert(backup["configuration"]["fan_ports"][0]["zone"] == "north");
    assert(backup["configuration"]["equipment"][0]["zone"] == "north");
    restore["backup"] = backup;
    restore["expected_revision"] = 1;
    assert(founderEquipment::restoreBackup(restore.as<JsonObjectConst>(), error, true));
    restore["backup"]["configuration"]["schema"] = 8;
    assert(!founderEquipment::restoreBackup(restore.as<JsonObjectConst>(), error, true));
    if (!reload) {
      saveNvs(argv[2]);
      return 0;
    }
    assert(founderApp::setRest(false));
    founderApp::loop();
    assert(!manualFans[0] && manualFans[1] == 100);
    nowMs += 1000;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 30, "SHT4x@ch0/0x44");
    founderApp::loop();
    assert(manualFans[0] == 100 && manualFans[1] == 100);
    founderDevices::secondClimateSample = UINT32_MAX;
    nowMs += 1000;
    founderApp::loop();
    assert(manualFans[0] == 100 && !manualFans[1]);
    assert(founderApp::setRest(true) && !manualFans[0] && !manualFans[1]);
    std::cout << "Zone ownership, paused reload, separate and simultaneous demands and source loss passed\n";
    return 0;
  }
  if (!strcmp(mode, "--phase-clock") || !strcmp(mode, "--phase-load")) {
    assert(argc == 3);
    const char* key = "founder-app/phase-cursor";
    auto phase = [] {
      JsonDocument report;
      founderPhases::append(report.to<JsonObject>());
      return report;
    };
    auto request = [&](const char* action) {
      JsonDocument req;
      req["cmd"] = "profile_phase";
      req["action"] = action;
      req["boot_session_id"] = founderApp::bootSession();
      req["confirm"] = true;
      const auto p = phase();
      req["expected_revision"] = p["revision"];
      req["expected_generation"] = p["generation"];
      return req;
    };
    auto submit = [&](const JsonDocument& req, bool remote = false) {
      String body;
      serializeJson(req, body);
      const auto writes = outputDriverWrites;
      const bool ok = run(body.c_str(), remote);
      assert(outputDriverWrites == writes);
      return ok;
    };
    assert(restMode_isEnabled());
    if (!strcmp(mode, "--phase-load")) {
      assert(phase()["position"] == 1 && phase()["id"] == "review" && phase()["active_s"] == 2);
      assert(phase()["armed"] == false && phase()["counting"] == false);
      assert(founderApp::setRest(false));
      nowMs += 80000;
      assert(founderApp::setRest(true) && phase()["active_s"] == 2);
      assert(!submit(request("next")));
      auto arm = request("arm");
      const auto attempts = testNvs::writeAttempts;
      assert(submit(arm) && !submit(arm) && testNvs::writeAttempts == attempts);
      assert(founderApp::setRest(false));
      nowMs += 750;
      assert(founderApp::setRest(true) && phase()["active_s"] == 3);
      auto advance = request("next");
      testNvs::failKey = key;
      assert(!submit(advance) && phase()["position"] == 1 && phase()["settings_ok"] == true);
      testNvs::failKey.clear();
      testNvs::failCommitKey = key;
      assert(!submit(advance) && phase()["settings_ok"] == false && !submit(advance));
      testNvs::failCommitKey.clear();
      Preferences store;
      assert(store.begin("founder-app", false));
      founderPhases::begin(store, true);
      assert(phase()["position"] == 2 && phase()["armed"] == false && phase()["active_s"] == 0);
      assert(phase()["revision"] == 4);  // The unacknowledged transition was committed.
      assert(!submit(advance) && submit(request("arm")) && !submit(request("next")));
      const auto bytes = testNvs::data.at(key);
      assert(bytes.size() == 280);
      for (size_t i = 0; i < bytes.size(); ++i) {
        testNvs::data[key][i] ^= 1;
        founderPhases::begin(store, true);
        assert(phase()["settings_ok"] == false);
        testNvs::data[key][i] ^= 1;
      }
      testNvs::data[key].pop_back();
      founderPhases::begin(store, true);
      assert(phase()["settings_ok"] == false);
      testNvs::data[key] = bytes;
      founderPhases::begin(store, true);
      assert(submit(request("clear")) && phase()["count"] == 0);
      founderPhases::begin(store, true);
      assert(phase()["count"] == 0 && phase()["revision"] == 5);
      assert(testNvs::data.at(key).size() == 12);
      auto full = request("install");
      full["profile_id"] = "maximum";
      full["profile_version"] = "1.0.0-test";
      for (unsigned i = 0; i < 17; ++i) {
        auto item = full["phases"].add<JsonObject>();
        char text[49];
        snprintf(text, sizeof(text), "p%047u", i);
        item["id"] = text;
        item["minimum_active_s"] = 31622400;
      }
      assert(!submit(full));
      full["phases"].remove(16);
      assert(submit(full) && testNvs::data.at(key).size() == 1008);
      founderPhases::begin(store, true);
      assert(phase()["count"] == 16 && phase()["minimum_active_s"] == 31622400);
      std::cout << "Phase cursor: cold start, explicit arm, partial seconds, write faults, 280 corruptions and 16 phases passed\n";
      return 0;
    }
    auto install = request("install");
    install["profile_id"] = "trial";
    install["profile_version"] = "1.0.0";
    auto add = [&](const char* id, double seconds) {
      auto entry = install["phases"].add<JsonObject>();
      entry["id"] = id;
      entry["minimum_active_s"] = seconds;
    };
    add("observe", 60);
    add("review", 3);
    add("finish", 0);
    const auto attempts = testNvs::writeAttempts;
    assert(!submit(install, true));
    for (auto field : {"boot_session_id", "confirm", "action", "expected_revision", "expected_generation",
                       "profile_id", "profile_version", "phases"}) {
      JsonDocument bad = install;
      bad.remove(field);
      assert(!submit(bad));
    }
    JsonDocument bad = install;
    bad["phases"][1]["id"] = "observe";
    assert(!submit(bad));
    bad = install;
    bad["phases"][1]["minimum_active_s"] = 1.5;
    assert(!submit(bad));
    bad = install;
    bad["phases"][0]["cmd"] = "stop_all";
    assert(!submit(bad) && testNvs::writeAttempts == attempts);
    assert(submit(install) && !submit(install));
    assert(statusJson()["profile_phase"]["id"] == "observe" && phase()["armed"] == true);
    const auto savedPhase = statusJson()["local_records"]["profile_phase"][1].as<uint32_t>();
    assert(savedPhase && statusJson()["local_records"]["profile_phase"][0] == 1);
    assert(phase()["revision"] == 1 && !submit(request("next")));
    auto stale = request("save");
    assert(founderApp::setRest(false));
    const auto runningWrites = testNvs::writeAttempts;
    nowMs += 59800;
    testEpoch += 500000;
    assert(phase()["active_s"] == 59 && phase()["counting"] == true);
    assert(!submit(request("save")) && testNvs::writeAttempts == runningWrites);
    assert(founderApp::setRest(true));
    nowMs += 900000;
    testEpoch -= 750000;
    assert(phase()["active_s"] == 59 && !submit(stale) && !submit(request("next")));
    assert(statusJson()["local_records"]["profile_phase"][1] == savedPhase);
    assert(founderApp::setRest(false));
    nowMs += 200;
    assert(founderApp::setRest(true));
    auto advance = request("next");
    assert(submit(advance) && !submit(advance) && phase()["position"] == 1);
    assert(phase()["active_s"] == 0 && phase()["saved_active_s"] == 0);
    assert(founderApp::setRest(false));
    nowMs += 2250;
    assert(founderApp::setRest(true));
    assert(submit(request("save")) && !submit(request("save")));
    assert(phase()["active_s"] == 2 && phase()["revision"] == 3 && phase()["unsaved"] == false);
    assert(statusJson()["local_records"]["profile_phase"][1] != savedPhase);
    saveNvs(argv[2]);
    std::cout << "Phase cursor: local metadata, manual transition, monotonic operating time and stale requests passed\n";
    return 0;
  }
  if (!strcmp(mode, "--restore-setting")) {
    JsonDocument step;
    const auto prepare = [&](const char* json) {
      assert(!deserializeJson(step, json));
      step["cmd"] = "restore_setting";
      step["boot_session_id"] = founderApp::bootSession();
      step["expected_revision"] = founderEquipment::localRevision();
      step["expected_dependency_revision"] = founderVirtualSensors::localRevision();
      step["confirm"] = true;
    };
    const auto submit = [&](bool ok, bool remote = false) {
      const auto writes = testNvs::writeAttempts;
      const auto drivers = outputDriverWrites;
      String body;
      serializeJson(step, body);
      assert(run(body.c_str(), remote) == ok);
      if (!ok) assert(testNvs::writeAttempts == writes && outputDriverWrites == drivers);
      else assert(restMode_isEnabled());
    };
    const char* targets = R"({"scope":"climate_targets","expected":{"temperature_c":23,"humidity_pct":65},"value":{"temperature_c":22,"humidity_pct":60}})";
    prepare(targets);
    assert(founderApp::setRest(false));
    submit(false);
    assert(founderApp::setRest(true));
    submit(false, true);
    for (const char* field : {"expected_revision", "expected_dependency_revision", "confirm", "boot_session_id"}) {
      prepare(targets);
      step[field] = 1;
      submit(false);
    }
    prepare(targets);
    step["start_plans"] = true;
    submit(false);
    prepare(targets);
    step["value"]["cmd"] = "set_rest_mode";
    submit(false);
    prepare(targets);
    step["value"]["temperature_c"] = 61;
    submit(false);
    prepare(targets);
    step["expires_at_s"] = testEpoch - 1;
    submit(false);
    prepare(targets);
    submit(true);
    assert(statusJson()["targets"]["temperature_c"] == 22);
    submit(false);
    prepare(R"({"scope":"climate_inputs","expected":{"mode":"auto"},"value":{"mode":"fixed","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"}})");
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    submit(true);
    submit(false);
    prepare(R"({"scope":"schedule_timezone","expected":"Europe/Berlin","value":"UTC"})");
    submit(true);
    assert(!strcmp(founderClock::timezoneName(), "UTC"));
    submit(false);
    prepare(R"({"scope":"rtc_enabled","expected":true,"value":0})");
    submit(false);
    step["value"] = false;
    submit(true);
    prepare(R"({"scope":"display_geometry","expected":{"controller":"SSD1317","rotation":0,"offset":80},"value":{"controller":"SH1107","rotation":3,"offset":127}})");
    submit(true);
    step["expected"]["offset"] = 81;
    submit(false);
    prepare(R"({"scope":"saved_ota_hostname_prefix","expected":"","value":"pending"})");
    submit(true);
    assert(hostnamePrefix == "pending");
    submit(false);
    prepare(R"({"scope":"history_limit","expected":"monthly","value":"daily"})");
    submit(true);
    assert(statusJson()["history_retention"]["limit"] == "daily");
    submit(false);
    for (const char* invalid : {"equipment", "set_rest_mode", "mqtt", "credentials", "other"}) {
      step["scope"] = invalid;
      submit(false);
    }
    assert(restMode_isEnabled());
    std::cout << "Seven local setting restore scopes: comparison, boot, Pause, revision and field guards passed\n";
    return 0;
  }
  if (!strcmp(mode, "--restore-context")) {
    assert(run(rebootConfig));
    for (bool named : {false, true}) {
      assert(founderApp::setRest(false));
      const auto stored = testNvs::data;
      const auto writes = testNvs::writeAttempts;
      const auto outputs = outputDriverWrites;
      const auto equipment = founderEquipment::localRevision();
      const auto registry = statusJson()["virtual_sensors"]["revision"].as<uint32_t>();
      const auto peer = named ? equipment : registry;
      String native;
      assert(named ? founderVirtualSensors::backup(native) : founderEquipment::backup(native));
      JsonDocument request, backup;
      assert(!deserializeJson(backup, native));
      request["backup"].set(backup.as<JsonObjectConst>());
      request["cmd"] = named ? "restore_virtual_sensors" : "restore_equipment";
      request["expected_revision"] = named ? registry : equipment;
      const auto submit = [&](bool accept) {
        String body;
        serializeJson(request, body);
        assert(run(body.c_str()) == accept);
        assert(restMode_isEnabled() == accept);
        if (!accept) {
          assert(testNvs::data == stored && testNvs::writeAttempts == writes && outputDriverWrites == outputs);
        }
      };
      request["expected_dependency_revision"] = peer;
      submit(false);  // No boot for the paired revision.
      request["boot_session_id"] = "ffffffffffffffff";
      submit(false);
      request["boot_session_id"] = founderApp::bootSession();
      request["expected_dependency_revision"] = peer + 1;
      submit(false);
      request["expected_dependency_revision"] = false;
      submit(false);
      request["expected_dependency_revision"] = nullptr;
      submit(false);
      request["expected_dependency_revision"] = peer;
      testBootStats = {630, 0, 630, 16};
      submit(false);
      testBootStatsError = -1;
      submit(false);
      testBootStatsError = 0;
      testBootStats = {300, 330, 630, 12};
      submit(true);
      assert(founderEquipment::localRevision() == equipment + !named);
      assert(statusJson()["virtual_sensors"]["revision"] == registry + named);
    }
    std::cout << "Both restore commands checked boot and dependency revision before pausing\n";
    return 0;
  }
  if (!strcmp(mode, "--initial-budget-space")) {
    assert(run(rebootConfig) && founderApp::setRest(false));
    assert(!testNvs::data.count("founder-devices/pump-budget"));
    assert(!testNvs::data.count("founder-devices/budget-used"));
    String native;
    assert(founderEquipment::backup(native));
    JsonDocument request, backup;
    assert(!deserializeJson(backup, native));
    request["backup"].set(backup.as<JsonObjectConst>());
    request["backup"]["configuration"]["equipment"][0]["max_daily_runtime_ms"] = 1000;
    request["expected_revision"] = founderEquipment::localRevision();
    const auto preview = [&]() {
      String body, response;
      serializeJson(request, body);
      assert(founderApp::previewRestore(body, response) == 200);
      JsonDocument data;
      assert(!deserializeJson(data, response));
      return data;
    };
    const auto stored = testNvs::data;
    const auto writes = testNvs::writeAttempts;
    const auto outputs = outputDriverWrites;
    const auto report = preview();
    const auto estimate = report["nvs"];
    const size_t bytes = estimate["record_bytes"];
    const size_t minimum = 2 + (bytes + 31) / 32 + 6;
    const auto submit = [&](size_t free, bool accept) {
      testBootStats = {630 - free, free, 630, 12};
      JsonDocument command;
      command.set(request);
      command["cmd"] = "restore_equipment";
      command["boot_session_id"] = founderApp::bootSession();
      String body;
      serializeJson(command, body);
      assert(run(body.c_str()) == accept);
      if (!accept) {
        assert(!restMode_isEnabled() && outputDriverWrites == outputs);
        assert(testNvs::data == stored && testNvs::writeAttempts == writes);
      }
    };
    submit(minimum - 1, false);
    assert(estimate["initial_budget_entries"] == 6 && estimate["minimum_entries"] == minimum);
    submit(minimum, true);
    assert(restMode_isEnabled() && testNvs::data.count("founder-devices/pump-budget"));
    assert(testNvs::data.count("founder-devices/budget-used"));
    request["expected_revision"] = founderEquipment::localRevision();
    const auto again = preview();
    assert(again["nvs"]["initial_budget_entries"].isUnbound());
    assert(again["nvs"]["minimum_entries"] == minimum - 6);
    std::cout << "Initial pump budget and marker space checked once before restore\n";
    return 0;
  }
  if (!strcmp(mode, "--restore-preflight")) {
    assert(run(rebootConfig));
    assert(founderApp::setRest(false));
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    const auto stored = testNvs::data;
    const auto writes = outputDriverWrites;
    const auto registryRevision = statusJson()["virtual_sensors"]["revision"].as<uint32_t>();
    const auto nvsWrites = testNvs::writeAttempts;
    const auto checkSpace = [](JsonObjectConst nvs) {
      const size_t bytes = nvs["record_bytes"];
      assert(bytes > 0 && nvs["minimum_entries"] == 2 + (bytes + 31) / 32);
      if (testBootStatsError) assert(nvs["free_entries"].isNull() && !nvs["free_entries"].isUnbound());
      else assert(nvs["free_entries"] == testBootStats.free_entries);
    };
    for (bool named : {false, true}) {
      String native;
      assert(named ? founderVirtualSensors::backup(native) : founderEquipment::backup(native));
      JsonDocument request, backup;
      assert(!deserializeJson(backup, native));
      request["backup"].set(backup.as<JsonObjectConst>());
      const uint32_t revision = named ? registryRevision : founderEquipment::localRevision();
      const auto preview = [&](int code) {
        String body;
        serializeJson(request, body);
        server.setRequestBody(body);
        server.request("/api/v1/configuration/restore/preview", HTTP_POST);
        JsonDocument reply;
        assert(server.code == code && !deserializeJson(reply, server.body));
        assert(reply["valid"] == (code == 200) && testNvs::data == stored && outputDriverWrites == writes);
        assert(testNvs::writeAttempts == nvsWrites);
        assert(!restMode_isEnabled() && founderEquipment::localRevision() == 1);
        if (code == 200) {
          assert(reply["scope"] == (named ? "virtual_sensors" : "equipment") && reply["expected_revision"] == revision);
          assert(reply["boot_session_id"] == founderApp::bootSession());
          checkSpace(reply["nvs"]);
        } else assert(reply["error"] == "RESTORE_PREVIEW_INVALID" && reply["nvs"].isUnbound());
      };
      request["expected_revision"] = revision;
      preview(200);
      testBootStats = {630, 0, 630, 16};
      preview(200);
      testBootStatsError = -1;
      preview(200);
      testBootStatsError = 0;
      testBootStats = {300, 330, 630, 12};
      assert(statusJson()["boot_nvs"]["free_entries"] == 330);
      request["expected_revision"] = revision + 1;
      preview(400);
      request["expected_revision"] = revision;
      if (named) request["backup"]["controller"] = "foreign";
      else request["backup"]["hardware_profile"] = "foreign";
      preview(400);
      request["backup"]["format"] = "grova-dashboard-layout";
      preview(400);
    }
    JsonDocument layout;
    assert(!deserializeJson(layout, R"({"backup":{"format":"grova-dashboard-layout","version":1,"layout":{"hidden":[],"order":[],"wide":[],"sources":[],"sourceCards":[]}},"expected_revision":0})"));
    const auto checkLayout = [&](bool ok) {
      String body, response;
      serializeJson(layout, body);
      assert(founderApp::previewRestore(body, response) == (ok ? 200 : 400));
      JsonDocument reply;
      assert(!deserializeJson(reply, response) && reply["valid"] == ok && reply["scope"] == "dashboard_layout");
      if (ok) checkSpace(reply["nvs"]);
      else assert(reply["nvs"].isUnbound());
      assert(testNvs::writeAttempts == nvsWrites);
      assert(testNvs::data == stored && outputDriverWrites == writes && !restMode_isEnabled());
    };
    checkLayout(true);
    testBootStats = {630, 0, 630, 16};
    checkLayout(true);
    testBootStatsError = -1;
    checkLayout(true);
    testBootStatsError = 0;
    testBootStats = {300, 330, 630, 12};
    layout["expected_revision"] = 1;
    checkLayout(false);
    layout["expected_revision"] = 0;
    layout["backup"]["version"] = true;
    checkLayout(false);
    layout["backup"]["version"] = 1;
    layout["backup"]["layout"]["wide"].add("invalid id");
    checkLayout(false);
    std::cout << "Read-only equipment, dashboard and virtual restore preflight passed while operating\n";
    return 0;
  }
  if (!strcmp(mode, "--api-v1-contract")) {
    assert(statusJson()["chip_revision"] == 103);
    founderWeb::begin();
    auto& server = *testWeb::started;
    const auto before = testNvs::data;
    JsonDocument row;
    const auto get = [&](const char* path) {
      server.request(path, HTTP_GET);
      assert(server.code == 200 && !deserializeJson(row, server.body));
    };
    const auto assertStatus = [&] {
      assert(row["api_version"] == 1 && row["cube_id"] == founderApp::deviceId());
      assert(row["firmware_version"].is<const char*>() && row["hardware_profile"].is<const char*>());
      assert(row["boot_session_id"] == founderApp::bootSession());
      assert(row["uptime_s"].is<uint32_t>() && row["equipment_revision"].is<uint32_t>());
      assert(row["rest_mode"]["enabled"] == true && row["time_synced"].is<bool>());
      assert(row["event_log"]["events"].is<JsonArrayConst>());
      for (const char* key : {"devices", "equipment", "outputs", "fan_ports"})
        assert(row[key].is<JsonArrayConst>());
    };
    get("/api/status");
    assertStatus();
    get("/api/v1/status");
    assertStatus();
    get("/api/v1/signals");
    assert(row["devices"].is<JsonArrayConst>() && !row["virtual_sensors"].isNull());
    get("/api/v1/events");
    assert(row["event_log"]["events"].is<JsonArrayConst>());
    get("/api/v1/configuration");
    assert(row["configuration"]["equipment"].is<JsonArrayConst>());
    get("/api/v1/profiles/catalog");
    assert(row["profiles"].is<JsonArrayConst>());
    assert(testNvs::data == before && restMode_isEnabled());
    return 0;
  }
  if (!strcmp(mode, "--api-error-contract")) {
    founderWeb::begin();
    auto& server = *testWeb::started;
    server.requestHeaders["Content-Type"] = "application/json";
    JsonDocument reply;
    const auto expect = [&](const char* body, const char* code) {
      server.setRequestBody(body);
      server.request("/api/v1/control", HTTP_POST);
      assert(server.code == 400 && !deserializeJson(reply, server.body));
      assert(reply["ok"] == false && reply["error"] == code && reply["message"].is<const char*>());
    };
    expect("{", "COMMAND_JSON");
    expect(R"({"cmd":"set_targets","temperature_c":999,"humidity_pct":50})", "COMMAND_VALIDATION");
    testNvs::failKey = "founder-app/targets";
    expect(R"({"cmd":"set_targets","temperature_c":25,"humidity_pct":50})", "SETTINGS_STORAGE");
    testNvs::failKey = "";
    setup = true;
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 403 && server.indexedArgumentReads == 0 &&
           !deserializeJson(reply, server.body) && reply["error"] == "SETUP_INTERFACE");
    setup = false;
    testing = true;
    expect(R"({"cmd":"set_targets","temperature_c":25,"humidity_pct":50})", "CONTROL_INTERLOCK");
    testing = false;
    expect(R"({"cmd":"set_manual_time","epoch_s":1704067200})", "CLOCK_UNAVAILABLE");
    server.request("/api/v1/unknown", HTTP_GET);
    assert(server.code == 404 && !deserializeJson(reply, server.body) && reply["error"] == "API_NOT_FOUND");
    server.setRequestBody(R"({"cmd":"set_targets","temperature_c":25,"humidity_pct":50})");
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && !deserializeJson(reply, server.body));
    assert(reply["ok"] == true && reply["error"].isUnbound());
    return 0;
  }
  if (!strcmp(mode, "--timezone-command")) {
    assert(founderApp::setRest(true));
    const auto prior = testNvs::data;
    assert(!run(R"({"cmd":"set_schedule_timezone","timezone":"Europe/Berlin-other"})"));
    assert(!run(R"({"cmd":"set_schedule_timezone","timezone":"UTC\u0000suffix"})"));
    assert(!run(R"({"cmd":"set_schedule_timezone","timezone":"UTC"})", true));
    assert(testNvs::data == prior && !strcmp(founderClock::timezoneName(), "Europe/Berlin"));
    assert(founderApp::setRest(false));
    assert(!run(R"({"cmd":"set_schedule_timezone","timezone":"UTC"})"));
    assert(founderApp::setRest(true));
    testNvs::failKey = "founder-app/operation";
    assert(!run(R"({"cmd":"set_schedule_timezone","timezone":"UTC"})"));
    assert(!strcmp(founderClock::timezoneName(), "Europe/Berlin"));
    testNvs::failKey = "";
    assert(run(R"({"cmd":"set_schedule_timezone","timezone":"UTC"})"));
    assert(restMode_isEnabled() && statusJson()["schedule_timezone"] == "UTC");
    assert(statusJson()["schedule_timezones"].size() == founderClock::TimezoneCount);
    return 0;
  }
  if (!strcmp(mode, "--analog-usage")) {
    assert(founderApp::setRest(false));
    assert(founderOutputs::set("0_10V_OUT_1", 0.01f));  // Rounds to zero 12-bit duty.
    assert(statusJson()["outputs"][3]["commanded_usage_since_boot"]["starts"] == 0);
    assert(founderOutputs::set("0_10V_OUT_1", 0.02f));
    nowMs += 15;
    assert(founderOutputs::set("0_10V_OUT_1", 80));
    nowMs += 7;
    const auto active = statusJson();
    const auto usage = active["outputs"][3]["commanded_usage_since_boot"];
    assert(usage["starts"] == 1 && usage["on_ms"] == 22);
    assert(active["outputs"][4]["commanded_usage_since_boot"]["starts"] == 0);
    assert(founderApp::setRest(true));
    nowMs += 90;
    const auto stopped = statusJson();
    assert(stopped["outputs"][3]["voltage_setpoint"] == 0 &&
           stopped["outputs"][3]["commanded_usage_since_boot"]["on_ms"] == 22);
    return 0;
  }
  if (!strcmp(mode, "--direct-http")) {
    testFanUsage[0] = {UINT64_C(4294968295), 3};
    const auto usageStatus = statusJson();
    assert(usageStatus["fan1"]["commanded_usage_since_boot"]["on_ms"].as<uint64_t>() == UINT64_C(4294968295));
    assert(usageStatus["fan1"]["commanded_usage_since_boot"]["starts"] == 3);
    assert(usageStatus["fan2"]["commanded_usage_since_boot"]["starts"] == 0);
    directWifi = setupPortalActive = true;
    stationConnected = false;
    assert(restMode_setEnabled(true, true));
    founderWeb::begin();
    assert(testWeb::started);
    auto& server = *testWeb::started;
    server.localAddress = 2;
    server.requestHeaders["Host"] = wifiOTA_setupIP();
    server.request("/api/v1/status", HTTP_GET);
    JsonDocument status;
    assert(server.code == 200 && !deserializeJson(status, server.body));
    assert(status["wifi_direct"] == true && status["wifi_connected"] == false &&
           status["ip"] == "192.168.4.1");
    server.request("/api/v1/history", HTTP_GET);
    assert(server.code == 200);
    server.requestHeaders["Content-Type"] = "application/json";
    server.setRequestBody(R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":63})");
    const auto prior = testNvs::data;
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 403 && testNvs::data == prior && server.indexedArgumentReads == 0);
    JsonDocument error;
    assert(!deserializeJson(error, server.body) && error["error"] == "DIRECT_REQUEST_HEADER");
    server.requestHeaders["X-GROVA-Local-Request"] = "1";
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && testNvs::data != prior && restMode_isEnabled());
    server.setRequestBody(R"({"cmd":"configure_equipment","expected_revision":0,"equipment":[{"id":"dev1","profile":"light_switch","name":"Offline light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})");
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && restMode_isEnabled() && founderOutputs::applied(0) == 0);
    server.setRequestBody(R"({"cmd":"set_rest_mode","enabled":false,"expected_revision":1})");
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 200 && !restMode_isEnabled());
    founderApp::bootSafetyBegin("POWER_ON");
    founderApp::settingsBegin();
    founderOutputs::begin();
    founderEquipment::begin();
    clockReady = false;
    founderApp::loop();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    clockReady = true;
    minuteOfDay = 480;
    founderApp::loop();
    assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(status, server.body));
    assert(status["wifi_direct"] == true && status["wifi_connected"] == false);
    assert(status["equipment"][0]["name"] == "Offline light");
    minuteOfDay = 540;
    founderApp::loop();
    assert(founderOutputs::applied(0) == 0);
    server.localAddress = 1;
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 403);
    server.request("/api/v1/control", HTTP_POST);
    assert(server.code == 403 && server.indexedArgumentReads == 0);
    std::cout << "Founder direct status, history and paused local control request checks passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--co2-comparison")) {
    constexpr auto climate = "SHT4x@ch0/0x44";
    constexpr auto local = "SCD41@ch1/0x62";
    constexpr auto reference = "SCD41@ch2/0x62";
    auto publishCo2 = [&]() { signalRegistry_publish(SIGNAL_CLIMATE_CO2_PPM, 535, local); };
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, climate);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, climate);
    publishCo2();
    founderDevices::secondCo2Sample = nowMs;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Zone","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})"));

    auto& old = testNvs::data.at("founder-app/virtual-sensors");
    old.resize(old.size() - 8 * (sizeof(uint32_t) + 4 * founderDevices::SourceIdBytes));
    old[0] = 5;
    founderApp::settingsBegin();
    const auto state = []() { return statusJson(); };
    assert(state()["virtual_sensors"]["items"][0]["name"] == "Zone");
    auto save = [&](const char* source, const char* ref, unsigned revision) {
      JsonDocument request;
      request["cmd"] = "save_virtual_sensor";
      request["expected_revision"] = revision;
      request["id"] = 1;
      request["name"] = "Zone";
      request["temperature_source"] = climate;
      request["humidity_source"] = climate;
      if (source) {
        request["co2_comparison"]["source"] = source;
        request["co2_comparison"]["reference_source"] = ref;
      } else {
        request["co2_comparison"] = nullptr;
      }
      String body;
      serializeJson(request, body);
      return run(body.c_str());
    };
    assert(!save(local, local, 1));
    assert(!save(climate, reference, 1));
    assert(!save(local, "SCD41@ch7/0x62", 1));
    assert(save(local, reference, 1));
    const auto initialState = state();
    const auto item = initialState["virtual_sensors"]["items"][0];
    assert(item["co2_difference_ppm"] == -185);
    bool signalFound = false;
    for (JsonObjectConst signal : item["signals"].as<JsonArrayConst>()) {
      if (signal["id"] != "climate.co2_difference_ppm") continue;
      assert(signal["unit"] == "ppm" && signal["value"] == -185);
      signalFound = true;
    }
    assert(signalFound);
    String mqttPayload;
    JsonDocument mqttSnapshot;
    assert(founderVirtualSensors::telemetry(mqttPayload));
    assert(!deserializeJson(mqttSnapshot, mqttPayload));
    String signalsResponse;
    JsonDocument signalsSnapshot;
    assert(founderApp::signalsStatus(signalsResponse));
    assert(!deserializeJson(signalsSnapshot, signalsResponse));
    assert(signalsSnapshot["devices"].is<JsonArrayConst>());
    assert(signalsSnapshot["virtual_sensors"]["items"][0]["signals"].as<JsonArrayConst>() ==
           item["signals"].as<JsonArrayConst>());
    assert(signalsSnapshot["equipment"].isUnbound() && signalsSnapshot["event_log"].isUnbound());
    const auto publishedSignals = mqttSnapshot["items"][0]["signals"].as<JsonArrayConst>();
    assert(publishedSignals == item["signals"].as<JsonArrayConst>());

    String exported, body;
    JsonDocument backup, restore;
    assert(founderVirtualSensors::backup(exported));
    assert(!deserializeJson(backup, exported) && backup["version"] == 5);
    assert(backup["items"][0]["co2_comparison"]["reference_source"] == reference);
    const auto prior = testNvs::data;
    for (unsigned level = 0; level < 3; ++level) {
      JsonDocument request;
      request["expected_revision"] = 2;
      request["backup"].set(backup);
      auto object = request["backup"].as<JsonObject>();
      if (level) object = object["items"][0].as<JsonObject>();
      if (level == 2) object = object["co2_comparison"].as<JsonObject>();
      object["unexpected"] = true;
      String previewBody, reply, commandBody;
      serializeJson(request, previewBody);
      assert(founderApp::previewRestore(previewBody, reply) == 400);
      request["cmd"] = "restore_virtual_sensors";
      serializeJson(request, commandBody);
      assert(!run(commandBody.c_str()));
      assert(testNvs::data == prior);
    }
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 2;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["version"] = 4;
    serializeJson(restore, body);
    assert(!run(body.c_str()));
    restore["backup"]["version"] = 5;
    body = "";
    serializeJson(restore, body);
    assert(run(body.c_str()));
    founderApp::settingsBegin();
    assert(state()["virtual_sensors"]["items"][0]["co2_comparison"]["source"] == local);
    founderApp::loop();
    nowMs += 3000;
    publishCo2();
    assert(state()["virtual_sensors"]["items"][0]["co2_difference_quality"] == "INVALID");
    nowMs += 27000;
    publishCo2();
    founderApp::loop();
    assert(state()["virtual_sensors"]["items"][0]["co2_difference_quality"] == "STALE");
    assert(state()["virtual_sensors"]["items"][0]["co2_difference_ppm"].isNull());
    assert(founderApp::signalsStatus(signalsResponse));
    assert(!deserializeJson(signalsSnapshot, signalsResponse));
    bool staleSignalFound = false;
    const auto staleSignals = signalsSnapshot["virtual_sensors"]["items"][0]["signals"].as<JsonArrayConst>();
    for (JsonObjectConst signal : staleSignals) {
      if (signal["id"] != "climate.co2_difference_ppm") continue;
      assert(signal["quality"] == "STALE" && signal["value"].isNull());
      staleSignalFound = true;
    }
    assert(staleSignalFound);
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    bool matched = false;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["signal"] == "climate.co2_difference_ppm") {
        assert(series["unit"] == "ppm" && series["values"][0] == -185 && series["values"][1].isNull());
        matched = true;
      }
    }
    assert(matched);
    founderDevices::secondCo2Sample = UINT32_MAX;
    nowMs += 250;
    assert(state()["virtual_sensors"]["items"][0]["co2_difference_quality"] == "MISSING");
    assert(save(local, reference, 3));  // Re-saving a disconnected source keeps its identity.
    founderDevices::secondCo2Sample = nowMs;
    nowMs += 250;
    assert(state()["virtual_sensors"]["items"][0]["co2_difference_ppm"] == -185);
    JsonDocument fan;
    assert(!deserializeJson(fan, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"CO2 difference","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"signal":"climate.co2_difference_ppm","direction":"lower","target":-250,"band":400,"hysteresis":0,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
    const auto snapshot = state();
    fan["fan_ports"][0]["automation"]["rules"][0]["source"] =
        snapshot["virtual_sensors"]["items"][0]["source"].as<std::string>();
    body = "";
    serializeJson(fan, body);
    assert(run(body.c_str()));
    founderApp::loop();
    assert(manualFans[0] == 17);
    nowMs += 10250;
    founderApp::loop();
    assert(manualFans[0] == 25);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    founderApp::settingsBegin();
    const auto rebooted = state();
    const auto persistedRule = rebooted["fan_ports"][0]["automation"]["rules"][0];
    assert(persistedRule["signal"] == "climate.co2_difference_ppm");
    assert(persistedRule["target"] == -250);
    assert(persistedRule["source"].as<std::string>() ==
           snapshot["virtual_sensors"]["items"][0]["source"].as<std::string>());
    assert(founderVirtualSensors::backup(exported));
    assert(!deserializeJson(backup, exported));
    restore["expected_revision"] = 4;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["items"][0]["co2_comparison"]["source"] = reference;
    restore["backup"]["items"][0]["co2_comparison"]["reference_source"] = local;
    body = "";
    serializeJson(restore, body);
    String restoreResponse;
    assert(!founderApp::command(body.c_str(), restoreResponse, false));
    assert(strstr(restoreResponse.c_str(), "Backup changes a virtual sensor used by a saved fan rule"));
    assert(state()["virtual_sensors"]["revision"] == 4);
    assert(!save(reference, local, 4));
    assert(!save(nullptr, nullptr, 4));
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"CO2 difference"},{"enabled":false,"name":"Unused"}]})"));
    assert(save(nullptr, nullptr, 4));
    assert(state()["virtual_sensors"]["items"][0]["co2_comparison"].isUnbound());
    std::cout << "CO2 comparison: exact sources, storage, backup, availability and history passed\n";
    return 0;
  }
  if (!strcmp(mode, "--vapor-inputs")) {
    constexpr auto local = "SHT4x@ch0/0x44";
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, local);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, local);
    founderDevices::secondClimateSample = nowMs;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"One",
      "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Two",
      "temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch1/0x44",
      "comparison_reference_id":1,"drying_potential":{"pressure_mode":"standard"}})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"id":1,"name":"One",
      "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44",
      "comparison_reference_id":2,"drying_potential":{"pressure_mode":"standard"}})"));
    const auto check = [](const char* quality) {
      const auto state = statusJson();
      const auto items = state["virtual_sensors"]["items"].as<JsonArrayConst>();
      assert(items.size() == 2);
      for (const auto item : items) {
        assert(item["drying_potential_quality"] == quality);
        assert(item["drying_potential_g_kg"].isNull() == (strcmp(quality, "OK") != 0));
      }
      if (strcmp(quality, "OK")) return 0.f;
      const auto value = items[0]["drying_potential_g_kg"].as<float>();
      assert(value == -items[1]["drying_potential_g_kg"].as<float>());
      return value;
    };
    const auto first = check("OK");
    assert(fabsf(first + 12.890855f) < 0.001f);
    nowMs += 250;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 0, local);
    assert(check("OK") < first);
    nowMs += 250;
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    check("MISSING");
    nowMs += 250;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, local);
    assert(check("OK") == first);
    nowMs += 1251;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, local);
    founderDevices::secondClimateSample = nowMs;
    check("INVALID");
    nowMs += 250;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, local);
    assert(check("OK") == first);
    nowMs += founderAutomation::InputMaxAgeMs;
    check("STALE");
    std::cout << "Named vapor inputs: later slot, reciprocal comparisons, dry air, loss, skew and recovery passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--drying-potential")) {
    constexpr auto climate = "SHT4x@ch0/0x44";
    constexpr auto pressure = "BME280@ch2/0x76";
    auto publishAir = [&](bool updatePressure) {
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, climate);
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, climate);
      founderDevices::secondClimateSample = nowMs;
      if (updatePressure) {
        signalRegistry_publish(SIGNAL_CLIMATE_PRESSURE_HPA, 900, pressure);
      }
    };
    publishAir(true);
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Outside","temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch1/0x44"})"));
    auto& prior = testNvs::data.at("founder-app/virtual-sensors");
    prior.resize(prior.size() - 8 * (sizeof(uint32_t) + 2 * founderDevices::SourceIdBytes));
    prior[0] = 6;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["name"] == "Outside");
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"No reference","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","drying_potential":{"pressure_mode":"standard"}})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Bad pressure","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":1,"drying_potential":{"pressure_mode":"measured","pressure_source":"SHT4x@ch0/0x44","reference_pressure_source":"BME280@ch2/0x76"}})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Inside","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":1,"drying_potential":{"pressure_mode":"standard"}})"));
    auto initial = statusJson();
    auto estimated = initial["virtual_sensors"]["items"][1].as<JsonObjectConst>();
    assert(fabsf(estimated["drying_potential_g_kg"].as<float>() + 12.890855f) < 0.001f);
    bool estimatedFound = false;
    for (JsonObjectConst signal : estimated["signals"].as<JsonArrayConst>()) {
      if (signal["id"] == "climate.drying_potential_estimated_g_kg") {
        assert(signal["unit"] == "g/kg" && signal["quality"] == "OK");
        assert(signal["value"].as<float>() == estimated["drying_potential_g_kg"].as<float>());
        assert(signal["sampled_at_ms"] == nowMs && signal["age_ms"] == 0);
        estimatedFound = true;
      }
    }
    assert(estimatedFound);
    const auto configureDrying = [&](const char* signal, int target) {
      JsonDocument config;
      assert(!deserializeJson(config, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Drying","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"direction":"lower","band":4,"hysteresis":0,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
      auto rule = config["fan_ports"][0]["automation"]["rules"][0];
      rule["source"] = estimated["source"].as<std::string>();
      rule["signal"] = signal;
      rule["target"] = target;
      String request;
      serializeJson(config, request);
      return run(request.c_str());
    };
    const auto clearDryingRule = [&] {
      assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
      assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"Drying"},{"enabled":false,"name":"Unused"}]})"));
    };
    assert(!configureDrying("climate.drying_potential_g_kg", -14));
    assert(configureDrying("climate.drying_potential_estimated_g_kg", -14));
    const auto bound = statusJson();
    const auto locks = bound["virtual_sensors"]["items"][1]["rule_input_locks"];
    assert(locks["comparison"] == true && locks["drying"] == true);
    assert(locks["margin"] == false && locks["leaf_vpd"] == false && locks["co2"] == false);
    assert(bound["virtual_sensors"]["items"][0]["in_use"] == true);
    assert(bound["virtual_sensors"]["items"][0]["rule_input_locks"].isUnbound());
    founderApp::loop();
    assert(manualFans[0] == 28);
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"id":2,"name":"Inside","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","drying_potential":null})"));
    clearDryingRule();
    assert(statusJson()["virtual_sensors"]["items"][1]["rule_input_locks"].isUnbound());
    founderApp::loop();
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"id":2,"name":"Inside","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","drying_potential":{"pressure_mode":"measured","pressure_source":"BME280@ch2/0x76","reference_pressure_source":"BME280@ch2/0x76"}})"));
    String saved, body;
    JsonDocument backup, restore;
    assert(founderVirtualSensors::backup(saved));
    assert(!deserializeJson(backup, saved) && backup["version"] == 6);
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 3;
    restore["backup"].set(backup.as<JsonObject>());
    serializeJson(restore, body);
    assert(run(body.c_str()));
    founderApp::settingsBegin();
    nowMs += 30000;
    publishAir(true);
    founderApp::loop();
    assert(fabsf(statusJson()["virtual_sensors"]["items"][1]["drying_potential_g_kg"].as<float>() + 14.593711f) < 0.001f);

    nowMs += 30000;
    publishAir(false);
    founderApp::loop();
    auto status = statusJson();
    auto item = status["virtual_sensors"]["items"][1].as<JsonObjectConst>();
    assert(item["drying_potential_quality"] == "STALE" && item["drying_potential_g_kg"].isNull());
    assert(item["temperature_difference_quality"] == "OK");
    bool stalePressureFound = false;
    for (JsonObjectConst signal : item["signals"].as<JsonArrayConst>()) {
      assert(signal["id"] != "climate.drying_potential_estimated_g_kg");
      if (signal["id"] == "climate.drying_potential_g_kg") {
        assert(signal["quality"] == "STALE" && signal["value"].isNull() && signal["age_ms"] == 30000);
        stalePressureFound = true;
      }
    }
    assert(stalePressureFound);
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    unsigned matched = 0;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["signal"] == "climate.drying_potential_estimated_g_kg") {
        assert(series["unit"] == "g/kg" && !series["values"][0].isNull() && series["values"][1].isNull());
        ++matched;
      } else if (series["signal"] == "climate.drying_potential_g_kg") {
        assert(series["unit"] == "g/kg" && series["values"][0].isNull() &&
               !series["values"][1].isNull() && series["values"][2].isNull());
        ++matched;
      }
    }
    assert(matched == 2);
    assert(configureDrying("climate.drying_potential_g_kg", -16));
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 25);
    publishAir(true);
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 36);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(founderVirtualSensors::backup(saved) && !deserializeJson(backup, saved));
    restore["expected_revision"] = 4;
    restore["backup"].set(backup.as<JsonObject>());
    auto drying = restore["backup"]["items"][1]["drying_potential"];
    drying.clear();
    drying["pressure_mode"] = "standard";
    body = "";
    serializeJson(restore, body);
    String rejected;
    assert(!founderApp::command(body.c_str(), rejected, false));
    assert(strstr(rejected.c_str(), "Backup changes a virtual sensor used by a saved fan rule"));
    clearDryingRule();
    JsonDocument analog;
    assert(!deserializeJson(analog, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"fan_0_10v","name":"Analog drying","output":"0_10V_OUT_1","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"signal":"climate.drying_potential_g_kg","direction":"lower","target":-16,"band":4,"hysteresis":0,"delay_s":0}]}}]})"));
    auto analogRule = analog["equipment"][0]["automation"]["rules"][0];
    auto saveAnalog = [&](const char* selectedSource) {
      analogRule["source"] = selectedSource;
      body = "";
      serializeJson(analog, body);
      return run(body.c_str());
    };
    assert(!saveAnalog("virtual/000000000000/999"));
    const std::string dryingKey = estimated["source"].as<std::string>();
    assert(saveAnalog(dryingKey.c_str()));
    founderHistory::begin();
    founderWeb::begin();
    const auto getSnapshot = [](const char* route) {
      auto& server = *testWeb::started;
      server.request(route, HTTP_GET);
      JsonDocument document;
      assert(server.code == 200 && !deserializeJson(document, server.body));
      return document;
    };
    nowMs += 250;
    founderApp::loop();
    const auto expectedSetpoint = [&](float percent, float volts) {
      assert(founderOutputs::applied(3) == percent);
      const auto report = getSnapshot("/api/v1/status");
      for (JsonObjectConst output : report["outputs"].as<JsonArrayConst>()) {
        if (output["id"] != "0_10V_OUT_1") continue;
        assert(output["percent"] == percent);
        assert(fabsf(output["voltage_setpoint"].as<float>() - volts) < 0.001f);
        return;
      }
      assert(false);
    };
    expectedSetpoint(36, 3.6f);
    assert(statusJson()["virtual_sensors"]["items"][1]["rule_input_locks"]["drying"] == true);
    assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":4,"id":2})"));
    nowMs += 30000;
    founderApp::loop();
    expectedSetpoint(25, 2.5f);
    const auto fallbackAt = nowMs;
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    expectedSetpoint(0, 0);
    nowMs += 30000;
    founderApp::loop();
    const auto captures = getSnapshot("/api/v1/history");
    bool foundSetpoints = false;
    for (JsonObjectConst series : captures["series"].as<JsonArrayConst>()) {
      if (series["source"] != "0_10V_OUT_1") continue;
      const auto values = series["values"].as<JsonArrayConst>();
      assert(series["signal"] == "actuation.percent" && values.size() == 3);
      assert(values[0] == 36 && values[1] == 25 && values[2] == 0);
      foundSetpoints = true;
    }
    assert(foundSetpoints);
    const auto events = getSnapshot("/api/v1/events");
    bool inputLost = false, fallbackActive = false;
    for (JsonObjectConst event : events["event_log"]["events"].as<JsonArrayConst>()) {
      if (event["device"] != "dev1" || event["uptime_ms"] != fallbackAt) continue;
      if (event["type"] == "INPUT_LOST" && event["source"] == dryingKey.c_str()) inputLost = true;
      if (event["type"] == "FALLBACK_ACTIVE" && event["percent"] == 25) fallbackActive = true;
    }
    assert(inputLost && fallbackActive);
    String analogBackup;
    assert(founderEquipment::backup(analogBackup));
    JsonDocument exportedAnalog, analogRestore;
    assert(!deserializeJson(exportedAnalog, analogBackup));
    const auto equipmentRevision = statusJson()["equipment_revision"].as<unsigned>();
    analogRestore["cmd"] = "restore_equipment";
    analogRestore["expected_revision"] = equipmentRevision;
    analogRestore["backup"].set(exportedAnalog.as<JsonObject>());
    analogRestore["backup"]["configuration"]["equipment"][0]["automation"]["rules"][0]["source"] =
        "virtual/000000000000/999";
    body = "";
    serializeJson(analogRestore, body);
    assert(!run(body.c_str()));
    assert(statusJson()["equipment_revision"] == equipmentRevision);
    analogRestore["backup"].set(exportedAnalog.as<JsonObject>());
    body = "";
    serializeJson(analogRestore, body);
    assert(run(body.c_str()));
    expectedSetpoint(0, 0);
    founderApp::settingsBegin();
    const auto analogRestart = statusJson();
    const auto restartedRule = analogRestart["equipment"][0]["automation"]["rules"][0];
    assert(restartedRule["source"].as<std::string>() == dryingKey);
    assert(restartedRule["signal"] == "climate.drying_potential_g_kg");
    assert(restMode_isEnabled());
    expectedSetpoint(0, 0);
    assert(run(R"({"cmd":"configure_equipment","equipment":[]})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":4,"id":2,"name":"Inside","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":null})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":4,"id":2,"name":"Inside","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":null,"drying_potential":null})"));
    std::cout << "Drying potential: pressure modes, migration, backup, stale pressure and separate history passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--climate-comparison")) {
    constexpr auto local = "SHT4x@ch0/0x44";
    auto publish = [&]() {
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, local);
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, local);
    };
    publish();
    founderDevices::secondClimateSample = nowMs;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Reference","temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch1/0x44"})"));

    // Convert the current blob to the previous layout and load it as on an OTA boot.
    auto& saved = testNvs::data.at("founder-app/virtual-sensors");
    saved.resize(saved.size() - 8 * (2 * sizeof(uint32_t) + 4 * founderDevices::SourceIdBytes));
    uint32_t oldVersion = 4;
    memcpy(saved.data(), &oldVersion, sizeof(oldVersion));
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["name"] == "Reference");

    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Self","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":2})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Missing","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":99})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Text","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":"1"})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Zone","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":1,"leaf_vpd":{"mode":"estimated","offset_k":-2}})"));
    assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":2,"id":1})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"id":1,"name":"Reference","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44"})"));

    String exported, command;
    JsonDocument backup, restore;
    assert(founderVirtualSensors::backup(exported));
    assert(!deserializeJson(backup, exported) && backup["version"] == 4);
    assert(backup["items"][1]["comparison_reference_id"] == 1);
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 2;
    restore["backup"].set(backup.as<JsonObject>());
    serializeJson(restore, command);
    assert(run(command.c_str()));
    founderApp::settingsBegin();
    auto status = statusJson();
    auto zone = status["virtual_sensors"]["items"][1].as<JsonObjectConst>();
    assert(zone["comparison_reference_id"] == 1 && zone["leaf_vpd"]["mode"] == "estimated");
    assert(zone["temperature_difference_quality"] == "OK" && zone["temperature_difference_k"] == -10);
    assert(zone["humidity_difference_quality"] == "OK" && zone["humidity_difference_pp"] == -25);
    const auto reference = status["virtual_sensors"]["items"][0];
    const auto referenceVpd = reference["air_vpd_kpa"].as<float>();
    const auto zoneVpd = zone["air_vpd_kpa"].as<float>();
    assert(reference["temperature_source"] == "SHT4x@ch1/0x44" &&
           reference["humidity_source"] == "SHT4x@ch1/0x44");
    assert(zone["temperature_source"] == local && zone["humidity_source"] == local);
    assert(fabsf(referenceVpd - 1.061f) < 0.002f && fabsf(zoneVpd - 1.16672f) < 0.0001f);
    nowMs += 250;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 40, "SHT4x@ch2/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 20, "SHT4x@ch2/0x44");
    status = statusJson();
    assert(status["virtual_sensors"]["items"][0]["air_vpd_kpa"].as<float>() == referenceVpd);
    assert(status["virtual_sensors"]["items"][1]["quality"] == "MISSING");
    assert(status["virtual_sensors"]["items"][1]["air_vpd_kpa"].isNull());
    nowMs += 250;
    publish();
    assert(statusJson()["virtual_sensors"]["items"][1]["air_vpd_kpa"].as<float>() == zoneVpd);
    founderApp::loop();
    nowMs += 3000;
    publish();
    status = statusJson();
    assert(status["virtual_sensors"]["items"][1]["temperature_difference_quality"] == "INVALID");
    nowMs += 27000;
    publish();
    founderApp::loop();
    status = statusJson();
    zone = status["virtual_sensors"]["items"][1].as<JsonObjectConst>();
    assert(zone["temperature_difference_quality"] == "STALE" && zone["temperature_difference_k"].isNull());
    assert(zone["humidity_difference_quality"] == "STALE" && zone["humidity_difference_pp"].isNull());
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    unsigned matched = 0;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["signal"] == "climate.temperature_difference_k") {
        assert(series["unit"] == "K" && series["values"][0] == -10 && series["values"][1].isNull());
        ++matched;
      } else if (series["signal"] == "climate.humidity_difference_pp") {
        assert(series["unit"] == "pp" && series["values"][0] == -25 && series["values"][1].isNull());
        ++matched;
      }
    }
    assert(matched == 2);
    founderDevices::secondClimateSample = nowMs;
    nowMs += 250;
    assert(statusJson()["virtual_sensors"]["items"][1]["humidity_difference_pp"] == -25);
    JsonDocument fan;
    assert(!deserializeJson(fan, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Climate difference","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"direction":"lower","hysteresis":0,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
    const auto current = statusJson();
    auto rule = fan["fan_ports"][0]["automation"]["rules"][0];
    rule["source"] = current["virtual_sensors"]["items"][1]["source"].as<std::string>();
    const auto selectRule = [&](const char* signal, int target, int band) {
      rule["signal"] = signal;
      rule["target"] = target;
      rule["band"] = band;
      command = "";
      serializeJson(fan, command);
      assert(run(command.c_str()));
      nowMs += 250;
      founderApp::loop();
      assert(manualFans[0] == 50);
    };
    selectRule("climate.temperature_difference_k", -12, 4);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    selectRule("climate.humidity_difference_pp", -30, 10);
    nowMs += 10250;
    founderApp::loop();
    assert(manualFans[0] == 25);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":3,"id":2,"name":"Zone","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":null})"));
    assert(founderVirtualSensors::backup(exported) && !deserializeJson(backup, exported));
    restore["expected_revision"] = 3;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["items"][0]["humidity_source"] = "SHT4x@ch0/0x44";
    command = "";
    serializeJson(restore, command);
    String rejected;
    assert(!founderApp::command(command.c_str(), rejected, false));
    assert(strstr(rejected.c_str(), "Backup changes a virtual sensor used by a saved fan rule"));
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"Climate difference"},{"enabled":false,"name":"Unused"}]})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":3,"id":2,"name":"Zone","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","comparison_reference_id":null})"));
    assert(run(R"({"cmd":"delete_virtual_sensor","expected_revision":4,"id":1})"));
    std::cout << "Climate comparison: exact references, migration, backup, freshness and history passed\n";
    return 0;
  }
  if (!strcmp(mode, "--leaf-air")) {
    const auto publish = [] {
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    };
    publish();
    founderDevices::secondClimateSample = nowMs;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Canopy",
      "temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch1/0x44"})"));
    auto& storage = testNvs::data.at("founder-app/virtual-sensors");
    const auto localBytes = storage.size();
    assert(storage[0] == 7);
    founderApp::settingsBegin();
    JsonDocument leaf;
    assert(!deserializeJson(leaf, R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Leaf",
      "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44",
      "leaf_vpd":{"mode":"measured_named_air","temperature_source":"SHT4x@ch0/0x44",
        "temperature_signal":"climate.temperature_c","vapor_pressure_source_id":1,
        "vapor_pressure_signal":"climate.vapor_pressure_kpa"}})"));
    const auto send = [](const JsonDocument& document) {
      String encoded;
      serializeJson(document, encoded);
      return run(encoded.c_str());
    };
    const auto writes = testNvs::writeAttempts;
    for (auto id : {0, 2, 99}) {
      leaf["leaf_vpd"]["vapor_pressure_source_id"] = id;
      assert(!send(leaf));
    }
    leaf["leaf_vpd"]["vapor_pressure_source_id"] = 1;
    leaf["leaf_vpd"]["vapor_pressure_signal"] = "climate.air_vpd_kpa";
    assert(!send(leaf));
    leaf["leaf_vpd"]["vapor_pressure_signal"] = "climate.vapor_pressure_kpa";
    assert(testNvs::writeAttempts == writes);
    assert(send(leaf));
    assert(storage[0] == 8 && storage.size() == localBytes + 8 * sizeof(uint32_t));
    // A v8 record is only written for named air. Losing its last link
    // must not silently change a measured leaf to use the local air pair.
    const auto linked = storage;
    const auto checkRejected = [&]() {
      const auto before = storage;
      founderApp::settingsBegin();
      auto status = statusJson();
      const auto registry = status["virtual_sensors"];
      assert(registry["settings_ok"] == false && registry["items"].size() == 0);
      String unexpected;
      assert(!founderVirtualSensors::backup(unexpected));
      assert(!founderApp::setRest(false) && restMode_isEnabled());
      assert(storage == before);
      storage = linked;
    };
    memset(storage.data() + localBytes, 0, storage.size() - localBytes);
    checkRejected();
    storage.resize(localBytes);
    checkRejected();
    storage[0] = 7;
    checkRejected();
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][1]["leaf_vpd"]["vapor_pressure_source_id"] == 1);
    assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":2,"id":1})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":2,"name":"Estimate",
      "temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44",
      "margin":{"surface_temperature_source":"SHT4x@ch0/0x44","surface_signal":"climate.temperature_c",
        "dew_point_source_id":2,"dew_point_signal":"climate.dew_point_c"},
      "leaf_vpd":{"mode":"estimated_named_air","offset_k":-2,"vapor_pressure_source_id":1,
        "vapor_pressure_signal":"climate.vapor_pressure_kpa"}})"));
    leaf["expected_revision"] = 3;
    leaf["leaf_vpd"]["vapor_pressure_source_id"] = 3;
    assert(!send(leaf));  // Fourth level across a margin and leaf dependency.
    leaf["id"] = 2;
    assert(!send(leaf));  // Cycle back through the margin of entry 3.
    String exported;
    JsonDocument restore;
    assert(founderVirtualSensors::backup(exported));
    JsonDocument backup;
    assert(!deserializeJson(backup, exported) && backup["version"] == 7);
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 3;
    restore["backup"].set(backup.as<JsonObjectConst>());
    restore["backup"]["version"] = 6;
    assert(!send(restore));
    restore["backup"]["version"] = 7;
    restore["backup"]["items"][1]["leaf_vpd"]["vapor_pressure_source_id"] = 3;
    assert(!send(restore));
    restore["backup"].set(backup.as<JsonObjectConst>());
    assert(send(restore));
    founderApp::settingsBegin();
    auto state = statusJson();
    const auto items = state["virtual_sensors"]["items"].as<JsonArrayConst>();
    const auto vapor = grovaClimate::airValues(30, 75).vaporKpa;
    assert(items[0]["in_use"] == true && items[1]["leaf_vpd"]["vapor_pressure_source_id"] == 1);
    assert(fabsf(items[1]["leaf_vpd_kpa"].as<float>() - grovaClimate::leafVpd(20, vapor)) < 0.0001f);
    assert(fabsf(items[2]["leaf_vpd_kpa"].as<float>() - grovaClimate::leafVpd(18, vapor)) < 0.0001f);
    JsonDocument fan;
    assert(!deserializeJson(fan, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],
      "fan_ports":[{"enabled":true,"name":"Canopy fan","mode":"automatic","automation":{"fallback_percent":17,
      "rules":[{"signal":"climate.leaf_vpd_kpa","direction":"lower","target":-2,"band":4,"hysteresis":0,"delay_s":0}]}},
      {"enabled":false,"name":"Unused"}]})"));
    fan["fan_ports"][0]["automation"]["rules"][0]["source"] = items[1]["source"];
    assert(send(fan));
    founderApp::loop();
    const int demand = manualFans[0];
    assert(demand > 17);
    nowMs += founderAutomation::InputMaxAgeMs;
    publish();
    founderApp::loop();
    assert(manualFans[0] == 17);
    assert(statusJson()["virtual_sensors"]["items"][1]["leaf_vpd_quality"] == "STALE");
    nowMs += 250;
    founderDevices::secondClimateSample = nowMs;
    founderApp::loop();
    assert(manualFans[0] == demand);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    restore["expected_revision"] = 4;
    restore["backup"]["items"][0]["temperature_source"] = "SHT4x@ch0/0x44";
    assert(!send(restore));  // The parent of a bound leaf must retain its inputs.
    leaf["expected_revision"] = 4;
    leaf["leaf_vpd"]["mode"] = "measured";
    leaf["leaf_vpd"].remove("vapor_pressure_source_id");
    leaf["leaf_vpd"].remove("vapor_pressure_signal");
    assert(!send(leaf));
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"One"},{"enabled":false,"name":"Two"}]})"));
    assert(send(leaf));
    assert(run(R"({"cmd":"delete_virtual_sensor","expected_revision":5,"id":3})"));
    assert(storage.size() == localBytes && storage[0] == 7);
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][1]["leaf_vpd"]["mode"] == "measured");
    std::cout << "Named leaf air: mixed graph, measured and offset, backup, storage, rule locks and fallback passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--leaf-vpd")) {
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    founderDevices::secondClimateSample = nowMs;
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Bad offset","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","leaf_vpd":{"mode":"estimated","offset_k":101}})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Wrong quantity","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","leaf_vpd":{"mode":"measured","temperature_source":"SHT4x@ch1/0x44","temperature_signal":"climate.humidity_pct"}})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Measured","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","leaf_vpd":{"mode":"measured","temperature_source":"SHT4x@ch1/0x44","temperature_signal":"climate.temperature_c"}})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"name":"Estimate","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","leaf_vpd":{"mode":"estimated","offset_k":-2},"margin":{"surface_temperature_source":"SHT4x@ch0/0x44","surface_signal":"climate.temperature_c","dew_point_source_id":1,"dew_point_signal":"climate.dew_point_c"}})"));
    auto status = statusJson();
    auto items = status["virtual_sensors"]["items"].as<JsonArrayConst>();
    assert(items[0]["leaf_vpd"]["mode"] == "measured" && items[1]["leaf_vpd"]["mode"] == "estimated");
    assert(items[0]["leaf_vpd_quality"] == "OK" && items[1]["leaf_vpd_quality"] == "OK");
    assert(fabsf(items[0]["leaf_vpd_kpa"].as<float>() - 3.06993f) < 0.0001f);
    assert(fabsf(items[1]["leaf_vpd_kpa"].as<float>() - 0.89301f) < 0.0001f);
    founderApp::loop();
    String exportFile;
    assert(founderVirtualSensors::backup(exportFile));
    JsonDocument backup, restore;
    assert(!deserializeJson(backup, exportFile) && backup["version"] == 3);
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 2;
    restore["backup"].set(backup.as<JsonObject>());
    String command;
    serializeJson(restore, command);
    assert(run(command.c_str()));
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][1]["leaf_vpd"]["offset_k"] == -2);
    assert(statusJson()["virtual_sensors"]["items"][1]["margin"]["dew_point_source_id"] == 1);
    nowMs += 30000;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    founderApp::loop();
    status = statusJson();
    assert(status["virtual_sensors"]["items"][0]["leaf_vpd_quality"] == "STALE");
    assert(status["virtual_sensors"]["items"][0]["leaf_vpd_kpa"].isNull());
    assert(status["virtual_sensors"]["items"][1]["leaf_vpd_quality"] == "OK");
    grovaClimate::AirValues oledSummary;
    founderVirtualSensors::LeafAndCondensation oledDetail;
    assert(!strcmp(founderVirtualSensors::readClimatePage(1, oledSummary, &oledDetail), "Estimate"));
    assert(oledDetail.estimatedLeaf);
    const auto estimate = status["virtual_sensors"]["items"][1];
    assert(fabsf(oledSummary.vaporKpa - estimate["vapor_pressure_kpa"].as<float>()) < 0.0001f);
    assert(fabsf(oledSummary.saturationKpa -
                 estimate["saturation_vapor_pressure_kpa"].as<float>()) < 0.0001f);
    assert(fabsf(oledDetail.leafVpd - estimate["leaf_vpd_kpa"].as<float>()) < 0.0001f);
    assert(fabsf(oledDetail.dewPointMargin - estimate["dew_point_margin_k"].as<float>()) < 0.0001f);
    assert(!strcmp(founderVirtualSensors::readClimatePage(0, oledSummary, &oledDetail), "Measured"));
    assert(!oledDetail.estimatedLeaf && isnan(oledDetail.leafVpd) && isnan(oledDetail.dewPointMargin));
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    bool measured = false, estimated = false;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["signal"] == "climate.leaf_vpd_kpa") {
        assert(series["values"][1].isNull());
        measured = true;
      } else if (series["signal"] == "climate.leaf_vpd_estimated_kpa") {
        assert(!series["values"][1].isNull());
        estimated = true;
      }
    }
    assert(measured && estimated);
    auto configureLeafRule = [&](const char* signal, unsigned sourceSlot) {
      JsonDocument fan;
      assert(!deserializeJson(fan, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Leaf","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"direction":"lower","target":0.5,"band":4,"hysteresis":0.01,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
      auto rule = fan["fan_ports"][0]["automation"]["rules"][0];
      rule["signal"] = signal;
      rule["source"] = status["virtual_sensors"]["items"][sourceSlot]["source"].as<std::string>();
      String body;
      serializeJson(fan, body);
      String response;
      const bool ok = founderApp::command(body.c_str(), response, false);
      if (!ok) std::cerr << response.c_str() << std::endl;
      return ok;
    };
    assert(!configureLeafRule("climate.leaf_vpd_estimated_kpa", 0));
    assert(configureLeafRule("climate.leaf_vpd_kpa", 0));
    founderApp::loop();
    assert(manualFans[0] == 25);
    founderDevices::secondClimateSample = nowMs;
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 65);
    const auto measuredRuleStatus = statusJson();
    assert(measuredRuleStatus["fan_ports"][0]["automation_status"]["rules"][0]["signal"] ==
           "climate.leaf_vpd_kpa");

    const auto revision = status["virtual_sensors"]["revision"].as<unsigned>();
    JsonDocument edit;
    assert(!deserializeJson(edit, R"({"cmd":"save_virtual_sensor","id":1,"name":"Measured","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","leaf_vpd":null})"));
    edit["expected_revision"] = revision;
    command = "";
    serializeJson(edit, command);
    assert(!run(command.c_str()));
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(configureLeafRule("climate.leaf_vpd_estimated_kpa", 1));
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 10);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(founderVirtualSensors::backup(exportFile) && !deserializeJson(backup, exportFile));
    restore["expected_revision"] = revision;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["items"][1]["leaf_vpd"]["offset_k"] = -3;
    command = "";
    serializeJson(restore, command);
    assert(!run(command.c_str()));
    std::cout << "Leaf VPD: measured and estimated results, persistence, history and stale input passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--dew-graph")) {
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    founderDevices::secondClimateSample = nowMs;
    auto save = [](unsigned revision, unsigned id, const char* name, unsigned dependency,
                   const char* surfaceQuantity) {
      JsonDocument req;
      req["cmd"] = "save_virtual_sensor";
      req["expected_revision"] = revision;
      req["name"] = name;
      req["temperature_source"] = "SHT4x@ch0/0x44";
      req["humidity_source"] = "SHT4x@ch0/0x44";
      if (id) req["id"] = id;
      if (dependency) {
        req["margin"]["surface_temperature_source"] = "SHT4x@ch1/0x44";
        req["margin"]["surface_signal"] = surfaceQuantity;
        req["margin"]["dew_point_source_id"] = dependency;
        req["margin"]["dew_point_signal"] = "climate.dew_point_c";
      }
      String json;
      serializeJson(req, json);
      return run(json.c_str());
    };
    const char* temperature = "climate.temperature_c";
    assert(save(0, 0, "Air", 0, temperature));
    assert(!save(1, 0, "Wrong unit", 1, "climate.humidity_pct"));
    assert(!save(1, 0, "Missing source", 9, temperature));
    assert(save(1, 0, "Glass", 1, temperature));
    assert(save(2, 0, "Frame", 2, temperature));
    assert(!save(3, 0, "Too deep", 3, temperature));
    assert(!save(3, 1, "Indirect cycle", 3, temperature));
    assert(!save(3, 1, "Self cycle", 1, temperature));
    assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":3,"id":1})"));
    auto state = statusJson();
    assert(state["virtual_sensors"]["items"][0]["in_use"] == true);
    assert(state["virtual_sensors"]["items"][1]["dew_point_margin_quality"] == "OK");
    assert(fabsf(state["virtual_sensors"]["items"][1]["dew_point_margin_k"].as<float>() -
                 20.73889f) < 0.001f);
    assert(state["virtual_sensors"]["revision"] == 3);
    const auto key = state["virtual_sensors"]["items"][1]["source"].as<std::string>();
    founderApp::loop();

    String exported;
    assert(founderVirtualSensors::backup(exported));
    JsonDocument backup, restore;
    assert(!deserializeJson(backup, exported));
    assert(backup["version"] == 2);
    assert(backup["items"][1]["margin"]["dew_point_source_id"] == 1);
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 3;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["items"][1]["margin"]["dew_point_source_id"] = 3;
    String request;
    serializeJson(restore, request);
    assert(!run(request.c_str()));  // Imported edges must pass the same graph validator.
    const auto beforeImport = testNvs::writeAttempts;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["next_id"] = 5;
    auto fourth = restore["backup"]["items"].add<JsonObject>();
    fourth.set(backup["items"][2].as<JsonObjectConst>());
    fourth["name"] = "Fourth";
    fourth["id"] = 4;
    fourth["source"] = std::string("virtual/") + backup["controller"].as<const char*>() + "/4";
    fourth["token_high"] = fourth["token_low"] = 0;
    fourth["margin"]["dew_point_source_id"] = 3;
    String message;
    assert(!founderVirtualSensors::restoreBackup(restore.as<JsonObjectConst>(), message, true));
    assert(message.indexOf("nesting limit") >= 0);
    request = "";
    serializeJson(restore, request);
    assert(!run(request.c_str()));
    assert(testNvs::writeAttempts == beforeImport && founderVirtualSensors::localRevision() == 3);
    fourth["margin"]["dew_point_source_id"] = 2;
    assert(founderVirtualSensors::restoreBackup(restore.as<JsonObjectConst>(), message, true));
    assert(testNvs::writeAttempts == beforeImport);
    restore["backup"].set(backup.as<JsonObject>());
    request = "";
    serializeJson(restore, request);
    assert(run(request.c_str()));
    auto& version3 = testNvs::data["founder-app/virtual-sensors"];
    version3.resize(version3.size() - 8 * (2 * sizeof(uint32_t) + 4 * founderDevices::SourceIdBytes));
    version3.resize(version3.size() - 8 * (40 + sizeof(uint32_t) + sizeof(float)));
    version3[0] = 3;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][1]["dew_point_margin_quality"] == "OK");

    nowMs += 3000;
    founderDevices::secondClimateSample = nowMs;
    state = statusJson();
    assert(state["virtual_sensors"]["items"][1]["dew_point_margin_quality"] == "INVALID");
    assert(state["virtual_sensors"]["items"][1]["dew_point_margin_k"].isNull());
    nowMs += 7000;
    state = statusJson();
    assert(state["virtual_sensors"]["items"][1]["dew_point_margin_quality"] == "STALE");
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    nowMs += 250;
    state = statusJson();
    assert(state["virtual_sensors"]["items"][1]["dew_point_margin_quality"] == "MISSING");
    nowMs += 30000;
    founderApp::loop();
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    bool found = false;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["source"].as<std::string>() == key && series["signal"] == "climate.dew_point_margin_k") {
        assert(series["unit"] == "K" && series["values"][0].as<float>() > 20 &&
               series["values"][1].isNull());
        found = true;
      }
    }
    assert(found);
    JsonDocument fanRequest;
    assert(!deserializeJson(fanRequest,
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Drying","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"signal":"climate.dew_point_margin_k","direction":"lower","target":19,"band":4,"hysteresis":0.1,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
    auto rule = fanRequest["fan_ports"][0]["automation"]["rules"][0];
    rule["source"] = state["virtual_sensors"]["items"][0]["source"].as<std::string>();
    request = "";
    serializeJson(fanRequest, request);
    assert(!run(request.c_str()));  // Named source has no margin configured.
    rule["source"] = key;
    request = "";
    serializeJson(fanRequest, request);
    assert(run(request.c_str()));
    founderApp::loop();
    assert(manualFans[0] == 25);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    founderDevices::secondClimateSample = nowMs;
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 44);
    const auto current = statusJson();
    assert(current["fan_ports"][0]["automation_status"]["rules"][0]["unit"] == "K");
    const auto currentRevision = current["virtual_sensors"]["revision"].as<unsigned>();
    JsonDocument marginEdit;
    assert(!deserializeJson(marginEdit,
        R"({"cmd":"save_virtual_sensor","id":2,"name":"Glass","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44","margin":{"surface_temperature_source":"SHT4x@ch0/0x44","surface_signal":"climate.temperature_c","dew_point_source_id":1,"dew_point_signal":"climate.dew_point_c"}})"));
    marginEdit["expected_revision"] = currentRevision;
    request = "";
    serializeJson(marginEdit, request);
    assert(!run(request.c_str()));
    assert(founderVirtualSensors::backup(exported) && !deserializeJson(backup, exported));
    restore["expected_revision"] = currentRevision;
    restore["backup"].set(backup.as<JsonObject>());
    restore["backup"]["items"][0]["temperature_source"] = "SHT4x@ch1/0x44";
    request = "";
    serializeJson(restore, request);
    assert(!run(request.c_str()));  // A bound margin's dew point cannot be silently rebound.
    const auto marginSource = current["virtual_sensors"]["items"][1]["source"].as<std::string>();
    const auto margin = [&] {
      return founderVirtualSensors::readSample(marginSource.c_str(),
          founderVirtualSensors::Quantity::DewPointMargin, uint32_t(nowMs));
    };
    const char* climateSource = "SHT4x@ch0/0x44";
    nowMs = UINT32_MAX - 99;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, climateSource);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, climateSource);
    founderDevices::secondClimateSample = nowMs;
    const auto baseline = margin();
    assert(baseline.quality == grovaSignal::Quality::Valid);
    for (unsigned elapsed = 1; elapsed < 250; ++elapsed) {
      nowMs = uint32_t(UINT32_MAX - 99 + elapsed);
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, elapsed % 2 ? 75 : 70, climateSource);
      const auto cached = margin();
      assert(cached.value == baseline.value && cached.sampledAtMs == baseline.sampledAtMs &&
             cached.ageMs == elapsed);
    }
    ++nowMs;
    const auto changed = margin();
    assert(changed.quality == grovaSignal::Quality::Valid && fabsf(changed.value - baseline.value) > 1);
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 25 && margin().quality == grovaSignal::Quality::Missing);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, climateSource);
    nowMs += 250;
    founderApp::loop();
    assert(manualFans[0] == 44 && margin().quality == grovaSignal::Quality::Valid);
    // Both air readings are individually close to the older dew point timestamp.
    // The surface and the newest air reading still have to fit the same window.
    const auto checkSpan = [&](bool humidityLast, uint32_t span) {
      founderDevices::secondClimateSample = nowMs;
      nowMs += 1000;
      signalRegistry_publish(humidityLast ? SIGNAL_CLIMATE_TEMPERATURE_C : SIGNAL_CLIMATE_HUMIDITY_PCT,
                             humidityLast ? 20 : 50, climateSource);
      nowMs += span - 1000;
      signalRegistry_publish(humidityLast ? SIGNAL_CLIMATE_HUMIDITY_PCT : SIGNAL_CLIMATE_TEMPERATURE_C,
                             humidityLast ? 50 : 20, climateSource);
      founderApp::loop();
      const auto snapshot = statusJson();
      const auto items = snapshot["virtual_sensors"]["items"];
      assert(items[0]["dew_point_c"].is<float>());
      if (span == 2000) {
        assert(manualFans[0] == 44 && margin().quality == grovaSignal::Quality::Valid);
        assert(margin().ageMs == span && items[1]["dew_point_margin_quality"] == "OK");
      } else {
        assert(manualFans[0] == 25 && margin().quality == grovaSignal::Quality::Invalid);
        assert(items[1]["dew_point_margin_quality"] == "INVALID" && items[1]["dew_point_margin_k"].isNull());
      }
    };
    for (bool humidityLast : {true, false}) {
      checkSpan(humidityLast, 2000);
      checkSpan(humidityLast, 2001);
    }
    checkSpan(true, 2000);
    std::cout << "Virtual dew point graph: cycles, depth, three-input skew, 249 burst updates over wrap, fallback and recovery passed\n";
    return 0;
  }
  if (sensorSave || !strcmp(mode, "--virtual-recovery") || !strcmp(mode, "--virtual-scope-reset") ||
      !strcmp(mode, "--virtual-readback")) {
    const char* physical = "SHT4x@ch0/0x44";
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, physical);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, physical);
    const auto create = ventSensor;
    assert(run(create));
    String backup;
    assert(founderVirtualSensors::backup(backup));
    JsonDocument definition;
    assert(!deserializeJson(definition, backup));
    const std::string original = definition["items"][0]["source"].as<std::string>();
    assert(original.size() == 26 && definition["wifi"].isUnbound() && definition["rules"].isUnbound());
    const auto store = testNvs::data["founder-app/virtual-sensors"];
    if (!strcmp(mode, "--virtual-readback")) {
      const auto* key = "founder-app/virtual-sensors";
      const auto* reset = R"({"cmd":"reset_virtual_sensors","expected_revision":1})";
      testNvs::afterWrite = [&](const std::string& written) {
        if (written == key) testNvs::data.at(key) = store;  // Old but valid record.
      };
      assert(!run(reset));
      testNvs::afterWrite = {};
      auto status = statusJson();
      assert(status["virtual_sensors"]["settings_ok"] == false);
      assert(status["virtual_sensors"]["revision"] == 1);
      assert(status["virtual_sensors"]["write_unverified"] == true);
      assert(status["virtual_sensors"]["items"][0]["source"] == original);
      String prior;
      assert(founderVirtualSensors::backup(prior) && !strcmp(prior.c_str(), backup.c_str()));
      assert(!founderApp::setRest(false) && restMode_isEnabled());
      assert(run(reset));
      assert(statusJson()["virtual_sensors"]["settings_ok"] == true);
      JsonDocument next;
      assert(!deserializeJson(next, create));
      next["expected_revision"] = 2;
      String body;
      serializeJson(next, body);
      testNvs::failReadKey = key;
      assert(!run(body.c_str()));
      testNvs::failReadKey.clear();
      assert(!founderApp::setRest(false) && restMode_isEnabled());
      assert(statusJson()["virtual_sensors"]["items"].size() == 0);
      // An explicit reset must repair even a registry that is empty in RAM.
      assert(run(R"({"cmd":"reset_virtual_sensors","expected_revision":2})"));
      founderApp::settingsBegin();
      status = statusJson();
      assert(status["virtual_sensors"]["revision"] == 3 && status["virtual_sensors"]["settings_ok"] == true);
      assert(status["virtual_sensors"]["items"].size() == 0);
      assert(founderApp::setRest(false) && founderApp::setRest(true));
      std::cout << "Verified named sensor registry: " << store.size() << " bytes and empty reset repair passed\n";
      return 0;
    }
    if (!strcmp(mode, "--virtual-scope-reset")) {
      assert(run(R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":61})"));
      const auto before = testNvs::data;
      const char* reset = R"({"cmd":"reset_virtual_sensors","expected_revision":1})";
      assert(!run(reset, true) && testNvs::data == before);
      assert(!run(R"({"cmd":"reset_virtual_sensors","expected_revision":0})") && testNvs::data == before);
      testNvs::failKey = "founder-app/virtual-sensors";
      assert(!run(reset) && testNvs::data == before);
      testNvs::failKey = "";
      assert(run(reset) && restMode_isEnabled());
      const auto after = testNvs::data;
      assert(after.size() == before.size());
      for (const auto& item : before) {
        if (item.first != "founder-app/virtual-sensors") assert(after.at(item.first) == item.second);
      }
      founderApp::settingsBegin();
      const auto empty = statusJson();
      assert(empty["virtual_sensors"]["reset_available"] == true &&
             empty["virtual_sensors"]["items"].size() == 0 && empty["virtual_sensors"]["revision"] == 2);
      assert(!run(reset) && testNvs::data == after);
      assert(run(R"({"cmd":"reset_virtual_sensors","expected_revision":2})") && testNvs::data == after);
      JsonDocument replacement;
      assert(!deserializeJson(replacement, create));
      replacement["expected_revision"] = 2;
      String body;
      serializeJson(replacement, body);
      assert(run(body.c_str()));
      const auto replaced = statusJson();
      assert(replaced["virtual_sensors"]["items"][0]["id"] == 2 &&
             replaced["virtual_sensors"]["items"][0]["source"].as<std::string>() != original);
      assert(getTargetTemp() == 27 && getTargetHum() == 61);
      std::cout << "Scoped virtual reset survives reload, preserves unrelated storage and never reuses an ID\n";
      return 0;
    }
    auto version3 = store;
    version3.resize(version3.size() - 8 * (2 * sizeof(uint32_t) + 4 * founderDevices::SourceIdBytes));
    version3.resize(version3.size() - 8 * (40 + sizeof(uint32_t) + sizeof(float)));
    version3[0] = 3;
    testNvs::data["founder-app/virtual-sensors"] = version3;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>() == original);
    auto version2 = version3;
    version2.resize(version2.size() - 8 * (40 + sizeof(uint32_t)));
    version2[0] = 2;
    testNvs::data["founder-app/virtual-sensors"] = version2;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>() == original);
    auto legacy = version2;
    legacy.resize(legacy.size() - 8 * 2 * sizeof(uint32_t));
    legacy[0] = 1;
    testNvs::data["founder-app/virtual-sensors"] = legacy;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>().size() == 22);
    assert(run(R"({"cmd":"save_virtual_sensor","id":1,"expected_revision":1,"name":"Legacy rename","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    founderApp::settingsBegin();
    assert(statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>().size() == 22);
    testNvs::data["founder-app/virtual-sensors"] = store;
    founderApp::settingsBegin();
    JsonDocument fans;
    assert(!deserializeJson(fans, R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Vent","mode":"automatic","automation":{"fallback_percent":20,"rules":[{"source":"placeholder","signal":"climate.air_vpd_kpa","direction":"lower","target":0.5,"band":1,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
    fans["fan_ports"][0]["automation"]["rules"][0]["source"] = original.c_str();
    auto submit = [](const JsonDocument& req) {
      String body;
      serializeJson(req, body);
      return run(body.c_str());
    };
    assert(submit(fans));
    founderApp::loop();
    assert(manualFans[0] > 60);
    if (sensorSave) {
      saveNvs(argv[2]);
      return 0;
    }
    JsonDocument restore;
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 1;
    restore["backup"].set(definition.as<JsonObject>());
    restore["backup"]["items"][0]["temperature_source"] = "SHT4x@ch2/0x44";
    assert(!submit(restore) && !restMode_isEnabled());
    restore["backup"].set(definition.as<JsonObject>());
    restore["backup"]["items"][0]["humidity_source"] = "SHT4x@ch8/0x44";
    assert(!submit(restore) && !restMode_isEnabled());
    restore["backup"].set(definition.as<JsonObject>());
    restore["backup"]["controller"] = "BAD";
    assert(!submit(restore) && !restMode_isEnabled());
    restore["backup"].set(definition.as<JsonObject>());
    assert(founderApp::setRest(true));
    String equipmentExport, previewBody;
    JsonDocument savedEquipment, preview;
    assert(founderEquipment::backup(equipmentExport) && !deserializeJson(savedEquipment, equipmentExport));
    preview["backup"].set(savedEquipment.as<JsonObjectConst>());
    preview["expected_revision"] = founderEquipment::localRevision();
    serializeJson(preview, previewBody);
    const auto previewSavedEquipment = [&](bool valid) {
      const auto stored = testNvs::data;
      const auto storageWrites = testNvs::writeAttempts;
      const auto driverWrites = outputDriverWrites;
      const bool paused = restMode_isEnabled();
      String response;
      assert(founderApp::previewRestore(previewBody, response) == (valid ? 200 : 400));
      JsonDocument reply;
      assert(!deserializeJson(reply, response) && reply["valid"] == valid);
      if (valid) {
        assert(reply["boot_session_id"] == founderApp::bootSession());
        assert(reply["expected_revision"] == founderEquipment::localRevision());
      } else {
        assert(reply["message"].as<std::string>().find(original) != std::string::npos);
      }
      assert(testNvs::data == stored && testNvs::writeAttempts == storageWrites);
      assert(outputDriverWrites == driverWrites && restMode_isEnabled() == paused);
    };
    testNvs::data.erase("founder-app/virtual-sensors");
    founderApp::settingsBegin();
    assert(run(create));  // Same numeric ID after erase, different source identity.
    const auto newSource = statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>();
    assert(newSource != original);
    previewSavedEquipment(false);
    assert(!submit(fans));  // Old binding cannot attach to the new entry.
    testNvs::failKey = "founder-app/virtual-sensors";
    assert(!submit(restore) && restMode_isEnabled());
    assert(statusJson()["virtual_sensors"]["items"][0]["source"].as<std::string>() == newSource);
    previewSavedEquipment(false);
    testNvs::failKey = "";
    testNvs::data["founder-app/virtual-sensors"] = {1, 2, 3};
    founderApp::settingsBegin();
    assert(!statusJson()["virtual_sensors"]["settings_ok"].as<bool>());
    restore["expected_revision"] = 0;
    signalRegistry_invalidate(SIGNAL_CLIMATE_TEMPERATURE_C);
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    assert(submit(restore) && restMode_isEnabled());
    founderApp::settingsBegin();
    const auto restoredStatus = statusJson();
    assert(restoredStatus["virtual_sensors"]["items"][0]["source"].as<std::string>() == original);
    assert(restoredStatus["virtual_sensors"]["items"][0]["signals"][0]["quality"] == "MISSING");
    previewSavedEquipment(true);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, physical);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, physical);
    assert(submit(fans));
    nowMs += 250;  // Let the virtual sensor cache refresh after the physical signal returns.
    founderApp::loop();
    assert(manualFans[0] > 60);
    JsonDocument clear;
    clear["cmd"] = "reset_virtual_sensors";
    clear["expected_revision"] = restoredStatus["virtual_sensors"]["revision"].as<unsigned>();
    String reset;
    serializeJson(clear, reset);
    const auto running = testNvs::data;
    assert(!run(reset.c_str()) && testNvs::data == running && !restMode_isEnabled());
    assert(founderApp::setRest(true));
    const auto bound = testNvs::data;
    assert(!run(reset.c_str()) && testNvs::data == bound && restMode_isEnabled());
    std::cout << "Virtual sensor recovery: migration, guarded restore and bound reset protection passed\n";
    return 0;
  }
  if (!strcmp(mode, "--ha-signals")) {
    assert(argc == 3);
    using founderVirtualSensors::Quantity;
    static_assert(static_cast<unsigned>(Quantity::Count) == 14, "Extend discovery coverage for new signals");
    configureNamedClimate();
    std::ofstream capture(argv[2]);
    for (unsigned pass = 0; pass < 3; ++pass) {
      if (pass) nowMs += founderAutomation::InputMaxAgeMs;
      if (pass == 2) publishNamedClimate();
      String packet;
      JsonDocument mqtt;
      assert(founderVirtualSensors::telemetry(packet) && !deserializeJson(mqtt, packet));
      const auto http = statusJson();
      assert(mqtt["items"].size() == 3);
      for (unsigned slot = 0; slot < 3; ++slot) {
        const auto item = http["virtual_sensors"]["items"][slot];
        assert(mqtt["items"][slot]["source"] == item["source"]);
        assert(mqtt["items"][slot]["signals"].as<JsonArrayConst>() == item["signals"].as<JsonArrayConst>());
      }
      capture << packet.c_str() << '\n';
      assert(capture);
    }
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--named-vpd-fan")) {
    const char* first = "SHT4x@ch0/0x44";
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, first);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
    founderDevices::secondClimateSample = nowMs;
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":0,"name":"Cross port","temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    auto status = statusJson();
    const std::string source = status["virtual_sensors"]["items"][0]["source"].as<std::string>();
    assert(source.find("virtual/") == 0 && source.size() == 26);
    JsonDocument request;
    assert(!deserializeJson(request,
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Vent","mode":"automatic","automation":{"fallback_percent":25,"rules":[{"source":"virtual/000000000000/777","signal":"climate.air_vpd_kpa","direction":"lower","target":1.5,"band":1,"delay_s":0}]}},{"enabled":false,"name":"Unused"}]})"));
    auto saveFan = [&] {
      String body;
      serializeJson(request, body);
      return run(body.c_str());
    };
    {
      JsonDocument envelope, native;
      String exported;
      assert(founderEquipment::backup(exported) && !deserializeJson(native, exported));
      envelope["backup"].set(native.as<JsonObjectConst>());
      envelope["expected_revision"] = founderEquipment::localRevision();
      envelope["backup"]["configuration"]["fan_ports"].set(request["fan_ports"]);
      auto rule = envelope["backup"]["configuration"]["fan_ports"][0]["automation"]["rules"][0];
      const auto stored = testNvs::data;
      const auto nvsWrites = testNvs::writeAttempts;
      const auto writes = outputDriverWrites;
      const bool paused = restMode_isEnabled();
      const auto check = [&](int code, const char* message, const char* missing = nullptr,
                             const char* signal = "climate.air_vpd_kpa", const char* kind = "sensor") {
        String body, response;
        serializeJson(envelope, body);
        assert(founderApp::previewRestore(body, response) == code);
        JsonDocument reply;
        assert(!deserializeJson(reply, response) && reply["valid"] == (code == 200));
        if (message) assert(reply["message"].as<std::string>().find(message) != std::string::npos);
        const auto issue = reply["missing_virtual_reference"];
        if (!missing) assert(issue.isUnbound());
        else {
          assert(issue.size() == 3 && issue["source"] == missing);
          assert(issue["signal"] == signal && issue["kind"] == kind);
        }
        assert(testNvs::writeAttempts == nvsWrites);
        assert(testNvs::data == stored && outputDriverWrites == writes && restMode_isEnabled() == paused);
      };
      const char* legacy = "virtual/000000000000/777";
      const char* modern = "virtual/1312111017161514/777";
      check(400, "virtual/000000000000/777. Zuerst die virtuellen Sensoren wiederherstellen", legacy);
      rule["source"] = modern;
      check(400, "virtual/1312111017161514/777. Zuerst die virtuellen Sensoren wiederherstellen", modern);
      envelope["expected_revision"] = founderEquipment::localRevision() + 1;
      check(400, "Configuration changed");
      envelope["expected_revision"] = founderEquipment::localRevision();
      rule["source"] = source.c_str();
      check(200, nullptr);
      rule["signal"] = "climate.dew_point_margin_k";
      check(400, "The selected virtual signal is not configured", source.c_str(), "climate.dew_point_margin_k", "signal");
      auto fans = envelope["backup"]["configuration"]["fan_ports"].as<JsonArray>();
      auto rules = fans[0]["automation"]["rules"].as<JsonArray>();
      rules.add(request["fan_ports"][0]["automation"]["rules"][0]);
      check(400, "virtual/000000000000/777. Zuerst die virtuellen Sensoren wiederherstellen", legacy);
      rules.remove(1);
      fans[1].set(request["fan_ports"][0]);
      fans[1]["name"] = "Second fan";
      check(400, "virtual/000000000000/777. Zuerst die virtuellen Sensoren wiederherstellen", legacy);
    }
    assert(!saveFan());  // A foreign or unknown named sensor cannot be assigned.
    request["fan_ports"][0]["automation"]["rules"][0]["source"] = source.c_str();
    assert(saveFan());
    founderApp::loop();
    assert(manualFans[0] >= 60 && manualFans[0] <= 64);
    assert(statusJson()["virtual_sensors"]["items"][0]["in_use"] == true);
    assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":1,"id":1})"));
    assert(!run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"id":1,"name":"Change","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    assert(run(R"({"cmd":"save_virtual_sensor","expected_revision":1,"id":1,"name":"Renamed","temperature_source":"SHT4x@ch1/0x44","humidity_source":"SHT4x@ch0/0x44"})"));
    std::ofstream vpdCapture;
    if (argc == 3) {
      vpdCapture.open(argv[2]);
      assert(vpdCapture);
    }
    const auto checkVpdConsumers = [&](bool available) {
      auto state = statusJson();
      const auto item = state["virtual_sensors"]["items"][0];
      const auto decision = state["fan_ports"][0]["automation_status"]["rules"][0];
      String packet;
      JsonDocument telemetry, history;
      assert(founderVirtualSensors::telemetry(packet) && !deserializeJson(telemetry, packet));
      assert(!deserializeJson(history, readLiveHistory()));
      const auto published = telemetry["items"][0];
      assert(item["source"] == source && published["source"] == source && decision["source"] == source);
      if (vpdCapture.is_open()) {
        vpdCapture << packet.c_str() << '\n';
        assert(vpdCapture);
      }
      const auto value = item["air_vpd_kpa"];
      assert(value.isNull() == !available && decision["value"].isNull() == !available);
      if (available) assert(fabsf(decision["value"].as<float>() - value.as<float>()) < 0.001f);
      unsigned signalCount = 0, seriesCount = 0;
      const auto publishedSignals = published["signals"].as<JsonArrayConst>();
      for (const auto signal : publishedSignals) {
        if (signal["id"] != "climate.air_vpd_kpa") continue;
        ++signalCount;
        assert(signal["unit"] == "kPa" && signal["quality"] == item["quality"] &&
               signal["sampled_at_ms"] == item["sampled_at_ms"] && signal["value"] == value);
      }
      for (const auto series : history["series"].as<JsonArrayConst>()) {
        if (series["source"] != source || series["signal"] != "climate.air_vpd_kpa") continue;
        ++seriesCount;
        const auto values = series["values"].as<JsonArrayConst>();
        assert(series["unit"] == "kPa" && values.size());
        const auto latest = values[values.size() - 1];
        assert(latest.isNull() == !available);
        if (available) assert(fabsf(latest.as<float>() - value.as<float>()) < 0.01f);
      }
      assert(signalCount == 1 && seriesCount == 1);
    };
    checkVpdConsumers(true);
    status = statusJson();
    assert(status["virtual_sensors"]["items"][0]["source"].as<std::string>() == source);
    assert(status["fan_ports"][0]["automation"]["rules"][0]["source"].as<std::string>() == source);

    nowMs += 30000;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
    founderApp::loop();
    assert(manualFans[0] == 25);
    status = statusJson();
    assert(status["virtual_sensors"]["items"][0]["quality"] == "STALE");
    assert(status["fan_ports"][0]["automation_status"]["rules"][0]["input_state"] == "STALE");
    checkVpdConsumers(false);
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    unsigned foundHistory = 0;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["source"].as<std::string>() != source) {
        continue;
      }
      assert(series["values"][1].isNull());
      if (series["signal"] == "climate.air_vpd_kpa") {
        assert(series["unit"] == "kPa" && series["values"][0].as<float>() > 2.1f);
        foundHistory |= 1;
      } else if (series["signal"] == "climate.dew_point_c") {
        assert(series["unit"] == "C" && !series["values"][0].isNull());
        foundHistory |= 2;
      } else if (series["signal"] == "climate.absolute_humidity_g_m3") {
        assert(series["unit"] == "g/m³" && !series["values"][0].isNull());
        foundHistory |= 4;
      } else if (series["signal"] == "climate.wet_bulb_estimated_c") {
        assert(series["unit"] == "C" && fabsf(series["values"][0].as<float>() - 22.297f) < 0.002f);
        foundHistory |= 8;
      }
    }
    assert(foundHistory == 15);
    String dailyJson;
    JsonDocument dailyReport;
    assert(founderHistory::dailyJson("", "", dailyJson) == 200);
    assert(!deserializeJson(dailyReport, dailyJson));
    assert(dailyReport["available"] == true && dailyReport["series"].size() > 0);
    assert(founderHistory::dailyJson(source.c_str(), "climate.dew_point_c", dailyJson) == 200);
    assert(!deserializeJson(dailyReport, dailyJson));
    assert(dailyReport["buckets"].size() == 1 && dailyReport["buckets"][0]["valid"] == 1);
    assert(dailyReport["buckets"][0]["captures"] == 2);
    assert(founderHistory::dailyJson(source.c_str(), "", dailyJson) == 400);
    assert(founderHistory::dailyJson("absent", "climate.dew_point_c", dailyJson) == 404);
    assert(founderHistory::weeklyJson(source.c_str(), "climate.dew_point_c", dailyJson) == 200);
    assert(!deserializeJson(dailyReport, dailyJson));
    assert(dailyReport["capacity"] == 336 && dailyReport["interval_s"] == 1800);
    assert(dailyReport["buckets"].size() == 1 && dailyReport["buckets"][0]["valid"] == 1);
    assert(dailyReport["buckets"][0]["captures"] == 2);
    String monthlyResult;
    JsonDocument monthlyReport;
    assert(founderHistory::monthlyJson("", "", monthlyResult) == 200);
    assert(!deserializeJson(monthlyReport, monthlyResult));
    assert(monthlyReport["available"] == true && monthlyReport["series"].size() > 0);
    assert(founderHistory::monthlyJson(source.c_str(), "climate.dew_point_c", monthlyResult) == 200);
    assert(!deserializeJson(monthlyReport, monthlyResult));
    assert(monthlyReport["capacity"] == 720 && monthlyReport["interval_s"] == 3600);
    assert(monthlyReport["buckets"].size() == 1 && monthlyReport["buckets"][0]["valid"] == 1);
    assert(monthlyReport["buckets"][0]["captures"] == 2);
    assert(founderHistory::monthlyJson(source.c_str(), "", monthlyResult) == 400);
    assert(founderHistory::monthlyJson("absent", "climate.dew_point_c", monthlyResult) == 404);
    String summaryResult;
    assert(founderHistory::summaryJson(source.c_str(), "climate.dew_point_c", "5", "0", "20", summaryResult) == 200);
    JsonDocument report;
    assert(!deserializeJson(report, summaryResult));
    assert(report["signal"] == "climate.dew_point_c" && report["unit"] == "C");
    assert(report["samples_expected"] == 10 && report["samples_valid"] == 1);
    assert(report["current"] == true && report["complete_window"] == false && report["mean"].isNull());
    assert(report["median"].isNull() && report["standard_deviation"].isNull());
    assert(report["target"]["inside_s"] == 0 && report["target"]["unknown_s"] == 300);
    assert(report["rate_per_minute"].isNull() && report["change_span_s"].isNull());
    assert(founderHistory::summaryJson(source.c_str(), "climate.dew_point_c", "2", "", "", summaryResult) == 400);
    assert(founderHistory::summaryJson(source.c_str(), "climate.dew_point_c", "5", "20", "0", summaryResult) == 400);
    assert(founderHistory::summaryJson(source.c_str(), "climate.dew_point_c", "5", "inf", "20", summaryResult) == 400);
    assert(founderHistory::summaryJson(source.c_str(), "climate.dew_point_c", "5", "5", "", summaryResult) == 400);
    assert(founderHistory::summaryJson("not-a-source", "climate.dew_point_c", "5", "", "", summaryResult) == 404);
    nowMs += 30000;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
    founderDevices::secondClimateSample = nowMs;
    founderApp::loop();
    assert(manualFans[0] >= 60 && manualFans[0] <= 64);
    checkVpdConsumers(true);
    for (const auto& test : {std::make_pair("climate.dew_point_c", "dew_point_c"),
                            std::make_pair("climate.absolute_humidity_g_m3", "absolute_humidity_g_m3"),
                            std::make_pair("climate.saturation_vapor_pressure_kpa", "saturation_vapor_pressure_kpa"),
                            std::make_pair("climate.vapor_pressure_kpa", "vapor_pressure_kpa"),
                            std::make_pair("climate.wet_bulb_estimated_c", "wet_bulb_estimated_c")}) {
      assert(founderApp::setRest(true));
      const bool temperatureQuantity = !strcmp(test.second, "dew_point_c") ||
                                       !strcmp(test.second, "wet_bulb_estimated_c");
      const bool vaporPressure = strstr(test.first, "vapor_pressure") != nullptr;
      auto rule = request["fan_ports"][0]["automation"]["rules"][0];
      rule["signal"] = test.first;
      rule["target"] = temperatureQuantity ? 61 : -1;
      assert(!saveFan());
      const float value = statusJson()["virtual_sensors"]["items"][0][test.second].as<float>();
      rule["target"] = value - (vaporPressure ? 0.25f : 1.0f);
      rule["band"] = vaporPressure ? 0.5f : 2.0f;
      rule["hysteresis"] = vaporPressure ? 0.05f : 0.5f;
      rule["source"] = first;
      assert(!saveFan());
      rule["source"] = source.c_str();
      assert(saveFan());
      founderApp::loop();
      assert(manualFans[0] >= 50 && manualFans[0] <= 51);
      auto report = statusJson();
      const auto diagnostic = report["fan_ports"][0]["automation_status"]["rules"][0];
      assert(diagnostic["signal"] == test.first && diagnostic["input_state"] == "OK");
      assert(diagnostic["unit"] == (temperatureQuantity ? "C" : vaporPressure ? "kPa" : "g/m³"));
      assert(fabsf(diagnostic["value"].as<float>() - value) < 0.001f);
      assert(report["virtual_sensors"]["items"][0]["in_use"] == true);
      assert(!run(R"({"cmd":"delete_virtual_sensor","expected_revision":2,"id":1})"));
      nowMs += 10000;
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
      founderApp::loop();
      assert(manualFans[0] == 25);
      assert(statusJson()["fan_ports"][0]["automation_status"]["rules"][0]["input_state"] == "STALE");
      founderDevices::secondClimateSample = nowMs;
      nowMs += 250;
      founderApp::loop();
      assert(manualFans[0] >= 50 && manualFans[0] <= 51);
    }
    assert(founderApp::setRest(true));
    assert(statusJson()["missing_virtual_rule_references"] == 0);
    auto storedVirtualSensors = testNvs::data["founder-app/virtual-sensors"];
    testNvs::data["founder-app/virtual-sensors"] = {1, 2, 3};
    founderApp::settingsBegin();
    assert(statusJson()["missing_virtual_rule_references"] == 1);
    testNvs::data["founder-app/virtual-sensors"] = storedVirtualSensors;
    founderApp::settingsBegin();
    assert(statusJson()["missing_virtual_rule_references"] == 0);
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"Vent"},{"enabled":false,"name":"Unused"}]})"));
    assert(run(R"({"cmd":"delete_virtual_sensor","expected_revision":2,"id":1})"));
    assert(statusJson()["virtual_sensors"]["items"].size() == 0);
    assert(!saveFan());  // Deleted keys cannot be reattached.
    assert(restMode_isEnabled() && manualFans[0] == 0);
    std::cout << "Named climate fan rules: VPD, dew point, absolute humidity, stable source, bounds, stale fallback and recovery passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--named-virtual")) {
    auto save = [](unsigned revision, unsigned id, const char* name, const char* temperature,
                   const char* humidity) {
      JsonDocument request;
      request["cmd"] = "save_virtual_sensor";
      request["expected_revision"] = revision;
      if (id) request["id"] = id;
      request["name"] = name;
      request["temperature_source"] = temperature;
      request["humidity_source"] = humidity;
      String body;
      serializeJson(request, body);
      return run(body.c_str());
    };
    const char* first = "SHT4x@ch0/0x44";
    const char* second = "SHT4x@ch1/0x44";
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, first);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
    founderDevices::secondClimateSample = nowMs;
    assert(save(0, 0, "Lower", first, first));
    assert(!save(0, 0, "Revision conflict", first, first));
    assert(!save(1, 0, "Lower", first, first));
    assert(!save(1, 0, "Bad input", first, "virtual/1"));
    assert(!save(1, 99, "Unknown ID", first, first));
    assert(save(1, 0, "Upper", second, first));
    auto snapshot = statusJson();
    auto items = snapshot["virtual_sensors"]["items"].as<JsonArrayConst>();
    assert(items.size() == 2 && items[0]["id"] == 1 && items[1]["id"] == 2);
    assert(items[0]["quality"] == "OK" && items[1]["quality"] == "OK");
    assert(fabsf(items[0]["air_vpd_kpa"].as<float>() - 1.16672f) < 0.0001f);
    assert(items[1]["air_vpd_kpa"].as<float>() > 2.1f);
    grovaClimate::AirValues oledClimate;
    assert(founderVirtualSensors::namedCount() == 2);
    assert(!strcmp(founderVirtualSensors::readClimatePage(1, oledClimate), "Upper"));
    assert(fabsf(oledClimate.vpdKpa - items[1]["air_vpd_kpa"].as<float>()) < 0.0001f);
    assert(!founderVirtualSensors::readClimatePage(2, oledClimate));

    nowMs += 9999;
    snapshot = statusJson();
    assert(snapshot["virtual_sensors"]["items"][0]["quality"] == "OK");
    ++nowMs;
    snapshot = statusJson();
    assert(snapshot["virtual_sensors"]["items"][0]["quality"] == "STALE");
    assert(snapshot["virtual_sensors"]["items"][0]["air_vpd_kpa"].isNull());
    assert(!strcmp(founderVirtualSensors::readClimatePage(0, oledClimate), "Lower"));
    assert(isnan(oledClimate.vpdKpa) && isnan(oledClimate.dewPointC));
    founderDevices::secondClimateSample = UINT32_MAX;
    testNvs::failKey = "founder-app/virtual-sensors";
    assert(!save(2, 2, "Failed write", second, first));
    testNvs::failKey = "";
    founderApp::settingsBegin();
    snapshot = statusJson();
    assert(snapshot["virtual_sensors"]["revision"] == 2);
    assert(snapshot["virtual_sensors"]["items"][1]["quality"] == "MISSING");
    assert(save(2, 2, "Upper renamed", second, first));  // Keep the missing input assigned.
    assert(run(R"({"cmd":"delete_virtual_sensor","expected_revision":3,"id":1})"));
    assert(save(4, 0, "Lower recreated", first, first));
    founderApp::settingsBegin();
    snapshot = statusJson();
    items = snapshot["virtual_sensors"]["items"].as<JsonArrayConst>();
    assert(items.size() == 2 && items[0]["id"] == 3 && items[1]["id"] == 2);
    assert(items[1]["name"] == "Upper renamed" && items[1]["temperature_source"] == second);
    for (unsigned revision = 5; revision < 11; ++revision) {
      const auto name = std::string("Slot ") + std::to_string(revision);
      assert(save(revision, 0, name.c_str(), first, first));
    }
    assert(!save(11, 0, "Ninth", first, first));
    String exported, payload;
    JsonDocument backup, restore, telemetry;
    assert(founderVirtualSensors::backup(exported));
    assert(!deserializeJson(backup, exported));
    backup["version"] = 6;
    const auto reference = backup["items"][0]["id"].as<uint32_t>();
    for (JsonObject row : backup["items"].as<JsonArray>()) {
      row["leaf_vpd"]["mode"] = "estimated";
      row["leaf_vpd"]["offset_k"] = -2;
      row["co2_comparison"]["source"] = "SCD41@ch1/0x62";
      row["co2_comparison"]["reference_source"] = "SCD41@ch2/0x62";
      if (row["id"] != reference) {
        row["comparison_reference_id"] = reference;
        row["drying_potential"]["pressure_mode"] = "standard";
        row["margin"]["surface_temperature_source"] = first;
        row["margin"]["surface_signal"] = "climate.temperature_c";
        row["margin"]["dew_point_source_id"] = reference;
        row["margin"]["dew_point_signal"] = "climate.dew_point_c";
      }
    }
    restore["cmd"] = "restore_virtual_sensors";
    restore["expected_revision"] = 11;
    restore["backup"].set(backup.as<JsonObject>());
    String request;
    serializeJson(restore, request);
    assert(run(request.c_str()));
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, first);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, first);
    assert(founderVirtualSensors::telemetry(payload));
    assert(payload.length() < 16 * 1024 && !deserializeJson(telemetry, payload));
    assert(telemetry["version"] == 1 && telemetry["settings_ok"] == true && telemetry["revision"] == 12);
    assert(telemetry["items"].size() == 8);
    auto completeStatus = statusJson();
    for (unsigned slot = 0; slot < 8; ++slot) {
      const auto published = telemetry["items"][slot];
      const auto http = completeStatus["virtual_sensors"]["items"][slot];
      assert(published["source"].as<std::string>() == http["source"].as<std::string>());
      assert(published["signals"].as<JsonArrayConst>() == http["signals"].as<JsonArrayConst>());
      assert(published["signals"].size() == (slot == 0 ? 8 : 12));
      assert(published["air_vpd_kpa"].isUnbound() && published["temperature_source"].isUnbound());
    }
    const char* profile = R"({"format":"grova-application-profile","schema_version":1,
      "id":"bench-vpd","version":"1.0.0","name":"Bench VPD","description":"Named sensor check",
      "category":"bench","author":"GROVA","license":"GPL-3.0-only","safety_notes":["Preview only"],
      "sensor_roles":{"vpd":{"label":"VPD","quantity":"climate.air_vpd_kpa","required":true}},
      "device_roles":{},"automation":{}})";
    String bindings;
    assert(founderProfile::previewBindings(profile, bindings) == 200);
    JsonDocument candidates;
    assert(!deserializeJson(candidates, bindings));
    const auto sources = candidates["sensor_roles"]["vpd"]["candidates"].as<JsonArrayConst>();
    assert(sources.size() == 8);
    for (unsigned slot = 0; slot < sources.size(); ++slot) {
      assert(sources[slot]["source"] == telemetry["items"][slot]["source"]);
      assert(sources[slot]["quality"] == telemetry["items"][slot]["signals"][0]["quality"]);
    }
    founderWeb::begin();
    assert(testWeb::started);
    auto& server = *testWeb::started;
    static unsigned writtenVirtualRows;
    for (const auto* path : {"/api/v1/status", "/api/status", "/api/v1/signals"}) {
      const bool compact = !strcmp(path, "/api/v1/signals");
      writtenVirtualRows = 0;
      testString::rejectConcat = [](const char* bytes, size_t length) {
        constexpr char VirtualRow[] = "{\"source\":\"virtual/";
        return length >= sizeof(VirtualRow) - 1 &&
               !memcmp(bytes, VirtualRow, sizeof(VirtualRow) - 1) && ++writtenVirtualRows == 8;
      };
      server.request(path, HTTP_GET);
      testString::rejectConcat = nullptr;
      assert(writtenVirtualRows == 8 && server.code == 503);
      assert(server.body == (compact ? R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})"
                                     : R"({"error":"STATUS_MEMORY"})"));
      server.request(path, HTTP_GET);
      JsonDocument recovered;
      assert(server.code == 200 && !deserializeJson(recovered, server.body));
      assert(recovered["virtual_sensors"].as<JsonObjectConst>() ==
             (compact ? telemetry.as<JsonObjectConst>() : completeStatus["virtual_sensors"].as<JsonObjectConst>()));
    }
    assert(telemetry["items"][0]["signals"][0]["quality"] == "OK");
    const auto pressureSource = completeStatus["virtual_sensors"]["items"][0]["source"].as<const char*>();
    using Quantity = founderVirtualSensors::Quantity;
    const auto saturation = founderVirtualSensors::readSignal(pressureSource, Quantity::SaturationVaporPressure);
    const auto vapor = founderVirtualSensors::readSignal(pressureSource, Quantity::VaporPressure);
    const auto pressureStatus = completeStatus["virtual_sensors"]["items"][0];
    assert(saturation.valid && vapor.valid && vapor.value > 0 && vapor.value < saturation.value);
    assert(founderVirtualSensors::knowsSignal(pressureSource, Quantity::VaporPressure));
    assert(!founderVirtualSensors::knowsSignal(pressureSource, Quantity::DewPointMargin));
    const auto unavailable = completeStatus["virtual_sensors"]["items"][1]["source"].as<const char*>();
    assert(founderVirtualSensors::knowsSignal(unavailable, Quantity::VaporPressure));
    assert(!founderVirtualSensors::readSignal(unavailable, Quantity::VaporPressure).valid);
    assert(fabs(saturation.value - pressureStatus["saturation_vapor_pressure_kpa"].as<float>()) < 1e-5);
    assert(fabs(vapor.value - pressureStatus["vapor_pressure_kpa"].as<float>()) < 1e-5);
    assert(telemetry["items"][1]["signals"][0]["quality"] == "MISSING");
    const std::string removed = telemetry["items"][1]["source"].as<std::string>();
    assert(run(R"({"cmd":"delete_virtual_sensor","expected_revision":12,"id":2})"));
    assert(founderVirtualSensors::telemetry(payload) && !deserializeJson(telemetry, payload));
    assert(telemetry["items"].size() == 7 && telemetry["revision"] == 13);
    for (JsonObjectConst row : telemetry["items"].as<JsonArrayConst>()) {
      assert(row["source"].as<std::string>() != removed);
    }
    testNvs::data["founder-app/virtual-sensors"] = {1, 2, 3};
    founderApp::settingsBegin();
    snapshot = statusJson();
    assert(!snapshot["virtual_sensors"]["settings_ok"].as<bool>());
    assert(snapshot["virtual_sensors"]["items"].size() == 0 && !save(0, 0, "Corrupt", first, first));
    assert(founderVirtualSensors::telemetry(payload) && !deserializeJson(telemetry, payload));
    assert(telemetry["settings_ok"] == false && telemetry["items"].size() == 0);
    assert(restMode_isEnabled());
    std::cout << "Named virtual sensors: exact pairs, limits, freshness, persistence and stable IDs passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--vpd-fan")) {
    const char* rule =
        R"({"source":"SHT4x@ch0/0x44","signal":"climate.air_vpd_kpa","direction":"lower","target":0.5,"band":1,"hysteresis":0.05,"delay_s":0})";
    JsonDocument request;
    assert(!deserializeJson(request,
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[],"fan_ports":[{"enabled":true,"name":"Ventilation","mode":"automatic","automation":{"fallback_percent":20,"rules":[]}},{"enabled":false,"name":"Unused"}]})"));
    JsonDocument input;
    assert(!deserializeJson(input, rule));
    request["fan_ports"][0]["automation"]["rules"].as<JsonArray>().add(input.as<JsonObjectConst>());
    String body;
    serializeJson(request, body);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    assert(run(body.c_str()));
    founderApp::loop();
    assert(manualFans[0] >= 65 && manualFans[0] <= 68 && manualFans[1] == 0);
    auto state = statusJson();
    auto decision = state["fan_ports"][0]["automation_status"]["rules"][0];
    assert(decision["signal"].as<std::string>() == "climate.air_vpd_kpa" &&
           decision["unit"].as<std::string>() == "kPa" &&
           fabsf(decision["value"].as<float>() - 1.16672f) < 0.00005f);
    nowMs += 30000;
    founderApp::loop();
    assert(manualFans[0] == 20);
    JsonDocument history;
    assert(!deserializeJson(history, readLiveHistory()));
    bool foundVpd = false, foundFan = false;
    for (JsonObjectConst series : history["series"].as<JsonArrayConst>()) {
      if (series["source"] == "SHT4x@ch0/0x44" && series["signal"] == "climate.air_vpd_kpa") {
        const auto values = series["values"].as<JsonArrayConst>();
        assert(series["kind"] == "sensor" && series["unit"] == "kPa" && values.size() == 2);
        assert(fabsf(values[0].as<float>() - 1.167f) < 0.001f && values[1].isNull());
        foundVpd = true;
      }
      if (series["source"] == "FAN1") {
        assert(series["kind"] == "output" && series["signal"] == "actuation.percent" &&
               series["unit"] == "%");
        foundFan = true;
      }
    }
    assert(foundVpd && foundFan);
    state = statusJson();
    assert(state["fan_ports"][0]["automation_status"]["rules"][0]["input_state"].as<std::string>() ==
           "STALE");
    bool recorded = false;
    const auto events = state["event_log"]["events"].as<JsonArrayConst>();
    for (JsonObjectConst event : events) {
      if (event["type"] == "INPUT_LOST" && event["signal"] == "climate.air_vpd_kpa" &&
          event["unit"] == "kPa") {
        recorded = true;
      }
    }
    assert(recorded);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch1/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch1/0x44");
    founderApp::loop();
    assert(manualFans[0] == 20);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    founderEquipment::begin();  // Load the saved configuration through the production parser.
    founderApp::loop();
    assert(manualFans[0] >= 65 && manualFans[0] <= 68);
    assert(founderApp::setRest(true));
    founderApp::loop();
    assert(manualFans[0] == 0);
    assert(!run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":1000,"mode":"automatic","automation":{"rules":[{"source":"SHT4x@ch0/0x44","signal":"climate.air_vpd_kpa","direction":"lower","target":1}]}}]})"));
    assert(statusJson()["unsupported_physical_rule_references"] == 0);
    request["fan_ports"][0]["automation"]["rules"][0]["source"] = "SHT4x@ch8/0x44";
    body = "";
    serializeJson(request, body);
    assert(run(body.c_str()));
    founderEquipment::begin();
    assert(statusJson()["unsupported_physical_rule_references"] == 1);
    std::cout << "Exact air VPD fan rule, stale fallback, event metadata, recovery and Pause passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--virtual-climate")) {
    auto state = statusJson();
    assert(state["virtual_climate"]["air_vpd_kpa"].isNull());
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch1/0x44");
    state = statusJson();
    assert(state["virtual_climate"]["quality"].as<std::string>() == "MISSING");
    assert(state["virtual_climate"]["source"].isNull());
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    state = statusJson();
    auto climate = state["virtual_climate"];
    assert(climate["source"].as<std::string>() == "SHT4x@ch0/0x44");
    assert(climate["quality"].as<std::string>() == "OK");
    assert(fabsf(climate["air_vpd_kpa"].as<float>() - 1.16672f) < 0.00005f);
    assert(fabsf(climate["wet_bulb_estimated_c"].as<float>() - 13.699342f) < 0.0001f);
    assert(fabsf(founderApp::climatePreviewValues().vpdKpa - 1.16672f) < 0.00005f);
    assert(climate["sampled_at_ms"].as<unsigned>() == nowMs);
    const uint32_t originalSample = nowMs;
    nowMs += 7999;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 0, "SHT4x@ch0/0x44");
    state = statusJson();
    assert(state["virtual_climate"]["sampled_at_ms"] == originalSample);
    assert(state["virtual_climate"]["age_ms"] == 7999);
    assert(fabsf(founderApp::climatePreviewValues().vpdKpa - 1.16672f) < 0.00005f);
    ++nowMs;
    state = statusJson();
    assert(state["virtual_climate"]["absolute_humidity_g_m3"].is<float>() &&
           state["virtual_climate"]["absolute_humidity_g_m3"].as<float>() == 0);
    assert(state["virtual_climate"]["dew_point_c"].isNull());
    assert(state["virtual_climate"]["wet_bulb_estimated_c"].isNull());
    nowMs += 100;
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    state = statusJson();
    assert(state["virtual_climate"]["quality"] == "MISSING" && state["virtual_climate"]["air_vpd_kpa"].isNull());
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch0/0x44");
    assert(fabsf(founderApp::climatePreviewValues().vpdKpa - 1.16672f) < 0.00005f);
    nowMs += 10000;
    state = statusJson();
    assert(state["virtual_climate"]["quality"].as<std::string>() == "STALE");
    assert(state["virtual_climate"]["air_vpd_kpa"].isNull());

    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "SHT4x@ch0/0x44");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "SHT4x@ch1/0x44");
    const char* fixed =
        R"({"cmd":"set_climate_inputs","mode":"fixed","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44"})";
    const char* autoInputs = R"({"cmd":"set_climate_inputs","mode":"auto"})";
    assert(!run(R"({"cmd":"set_climate_inputs","mode":"fixed","temperature_source":"SHT4x@ch0/0x44","humidity_source":"unknown"})"));
    assert(!run(R"({"cmd":"set_climate_inputs","mode":"fixed","temperature_source":"SHT4x@ch0/0x44","humidity_source":"SHT4x@ch1/0x44\u0000other"})"));
    testNvs::failReadKey = "founder-app/climate-inputs";
    assert(!run(fixed));
    state = statusJson();
    assert(state["virtual_climate"]["input_mode"] == "auto");
    assert(state["optional_settings_checks"]["climate_inputs"] == false);
    testNvs::failReadKey.clear();
    assert(run(autoInputs));
    assert(statusJson()["optional_settings_checks"]["climate_inputs"] == true);
    assert(run(fixed));
    state = statusJson();
    assert(state["virtual_climate"]["input_mode"].as<std::string>() == "fixed");
    assert(state["virtual_climate"]["quality"].as<std::string>() == "OK");
    assert(state["virtual_climate"]["source"].isNull());
    auto& record = testNvs::data["founder-app/climate-inputs"];
    const auto checked = record;
    assert(checked.size() == 88 && checked.front() == 2);
    testNvs::missKeyOnce = "founder-app/climate-inputs";
    founderApp::settingsBegin();
    assert(statusJson()["optional_settings_checks"]["climate_inputs"] == false);
    assert(statusJson()["settings_ok"] == true && record == checked);
    founderApp::settingsBegin();
    assert(statusJson()["virtual_climate"]["input_mode"] == "fixed");
    for (size_t i = 0; i < checked.size(); ++i) {
      record = checked;
      record[i] ^= 1;
      const auto damaged = record;
      founderApp::settingsBegin();
      state = statusJson();
      assert(state["optional_settings_checks"]["climate_inputs"] == false);
      assert(state["virtual_climate"]["input_mode"] == "auto" && record == damaged);
    }
    record = checked;
    record.resize(84);
    founderApp::settingsBegin();
    assert(statusJson()["optional_settings_checks"]["climate_inputs"] == false);
    record.front() = 1;
    const auto legacy = record;
    founderApp::settingsBegin();
    assert(statusJson()["virtual_climate"]["input_mode"] == "fixed");
    assert(run(fixed) && record == legacy);
    testNvs::failKey = "founder-app/climate-inputs";
    assert(!run(autoInputs) && record == legacy);
    testNvs::failKey = "";
    assert(run(autoInputs) && record.size() == 88 && record.front() == 2);
    assert(run(fixed) && record == checked);
    testNvs::failKey = "founder-app/climate-inputs";
    assert(!run(autoInputs));
    assert(run(fixed));  // An unchanged pair needs no write.
    testNvs::failKey = "";
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 40, "SHT4x@ch0/0x44");
    founderApp::settingsBegin();
    state = statusJson();
    assert(state["virtual_climate"]["input_mode"].as<std::string>() == "fixed");
    assert(state["virtual_climate"]["humidity_source"].as<std::string>() == "SHT4x@ch1/0x44");
    assert(state["virtual_climate"]["quality"].as<std::string>() == "MISSING");
    assert(state["virtual_climate"]["air_vpd_kpa"].isNull());
    assert(run(autoInputs));
    state = statusJson();
    assert(state["virtual_climate"]["input_mode"].as<std::string>() == "auto");
    assert(state["virtual_climate"]["quality"].as<std::string>() == "OK");
    std::cout << "Virtual climate status: exact pair, finite and missing values, dry air and expiry passed\n";
    return 0;
  }
  if (argc > 1 && !strncmp(argv[1], "--backup-", 9)) {
    if (!strcmp(argv[1], "--backup-load")) {
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(3) == 0 &&
             founderEquipment::fanEnabled(1));
      return 0;
    }
    if (!strcmp(mode, "--backup-integration")) {
      const auto initialStore = testNvs::data;
      const auto initialRevision = founderEquipment::localRevision();
      for (const char* field : {"expected_revision", "pause_before_save", "start_plans"}) {
        JsonDocument draft;
        assert(!deserializeJson(draft, rebootConfig));
        draft[field] = nullptr;
        String body, reply;
        serializeJson(draft, body);
        assert(!founderApp::command(body, reply, false));
        assert(founderEquipment::localRevision() == initialRevision && testNvs::data == initialStore);
        assert(restMode_isEnabled() && founderOutputs::applied(3) == 0);
      }
    }
    assert(run(rebootConfig));
    assert(founderApp::setRest(false));
    nowMs = 600000;
    assert(run(R"({"cmd":"set_device","id":"dev2","percent":60})"));
    assert(founderOutputs::applied(3) == 60);
    if (!strcmp(mode, "--backup-integration")) {
      const std::string marker = "synthetic-private-network-value";
      for (const char* key : {"founder-mqtt/config", "grova-wifi/credentials", "grova-wifi/setup-key"}) {
        testNvs::data[key].assign(marker.begin(), marker.end());
      }
      founderWeb::begin();
      auto& server = *testWeb::started;
      for (const char* path : {"/api/v1/configuration", "/api/v1/virtual-sensors/configuration",
                               "/api/v1/dashboard/layout", "/api/v1/history", "/api/v1/events",
                               "/api/v1/signals", "/api/v1/profiles/catalog"}) {
        server.request(path, HTTP_GET);
        JsonDocument exported;
        assert(server.code == 200 && !deserializeJson(exported, server.body));
        assert(!strstr(server.body.c_str(), marker.c_str()));
        assert(!strstr(server.body.c_str(), "bench-broker.example"));
      }
    }
    const auto before = testNvs::data;
    String file;
    assert(founderEquipment::backup(file));
    if (!strcmp(mode, "--backup-integration")) {
      assert(testWeb::started);
      checkBackupHttpWriteFailures(*testWeb::started);
      const auto storedSize = before.at("founder-devices/configuration").size();
      testString::appendLimit = storedSize - 1;
      assert(!run(rebootConfig));
      testString::appendLimit = testString::NoLimit;
      assert(!restMode_isEnabled() && founderEquipment::localRevision() == 1);
    }
    assert(before == testNvs::data && founderOutputs::applied(3) == 60);
    JsonDocument b;
    assert(!deserializeJson(b, file));
    assert(b["format"].as<std::string>() == "grova-core-equipment" &&
           b["version"].as<unsigned>() == 1);
    assert(!strstr(file.c_str(), "password") && !strstr(file.c_str(), "plan-ledger") &&
           !strstr(file.c_str(), "since_token"));
    JsonDocument req;
    req["cmd"] = "restore_equipment";
    req["expected_revision"] = 1;
    req["backup"].set(b.as<JsonObject>());
    auto send = [&](bool remote = false) {
      String text;
      serializeJson(req, text);
      return run(text.c_str(), remote);
    };
    JsonDocument legacyMetadata;
    legacyMetadata["expected_revision"] = 1;
    auto originalBackup = legacyMetadata["backup"].to<JsonObject>();
    originalBackup.set(b.as<JsonObjectConst>());
    originalBackup.remove("created_at_s");
    originalBackup.remove("firmware_version");
    String legacyBody, legacyReply;
    serializeJson(legacyMetadata, legacyBody);
    assert(founderApp::previewRestore(legacyBody, legacyReply) == 200);
    for (unsigned fault = 0; fault < 5; ++fault) {
      req["backup"].set(b.as<JsonObject>());
      auto damaged = req["backup"].as<JsonObject>();
      switch (fault) {
        case 0: damaged["extra"] = true; break;
        case 1: damaged["configuration"]["extra"] = true; break;
        case 2: damaged["created_at_s"] = -1; break;
        case 3: damaged["firmware_version"].to<JsonObject>()["extra"] = true; break;
        case 4: damaged["configuration"]["revision"] = "1"; break;
      }
      JsonDocument preview;
      preview["expected_revision"] = 1;
      preview["backup"].set(damaged);
      String body, response;
      serializeJson(preview, body);
      assert(founderApp::previewRestore(body, response) == 400 && !send());
      assert(before == testNvs::data && !restMode_isEnabled() && founderOutputs::applied(3) == 60);
    }
    req["backup"].set(b.as<JsonObject>());
    req["backup"]["hardware_profile"] = "wrong-board";
    assert(!send());
    assert(before == testNvs::data && !restMode_isEnabled());
    for (const char* key : {"format", "hardware_profile"}) {
      req["backup"].set(b.as<JsonObject>());
      auto field = req["backup"][key];
      auto text = field.as<std::string>();
      text.append("\0suffix", 7);
      field = text;
      assert(!send());
      assert(before == testNvs::data && !restMode_isEnabled() && founderOutputs::applied(3) == 60);
    }
    for (const char* key : {"id", "profile", "name", "output"}) {
      req["backup"].set(b.as<JsonObject>());
      auto field = req["backup"]["configuration"]["equipment"][0][key];
      auto text = field.as<std::string>();
      assert(!text.empty());
      text.append("\0suffix", 7);
      field = text;
      assert(!send());
      assert(before == testNvs::data && !restMode_isEnabled() && founderOutputs::applied(3) == 60);
    }
    req["backup"].set(b.as<JsonObject>());
    auto backupFan = req["backup"]["configuration"]["fan_ports"][0];
    backupFan["mode"] = "automatic";
    auto backupRule = backupFan["automation"]["rules"].to<JsonArray>().add<JsonObject>();
    backupRule["source"] = "SHT4x@ch8/0x44";
    backupRule["signal"] = "climate.temperature_c";
    backupRule["direction"] = "lower";
    backupRule["target"] = 24;
    String invalidRequest, invalidResponse;
    serializeJson(req, invalidRequest);
    assert(!founderApp::command(invalidRequest, invalidResponse, false));
    JsonDocument rejection;
    assert(!deserializeJson(rejection, invalidResponse));
    assert(rejection["message"] == "Unsupported physical rule reference in device backup");
    assert(before == testNvs::data && !restMode_isEnabled() && founderOutputs::applied(3) == 60);
    req["backup"].set(b.as<JsonObject>());
    req["backup"]["configuration"]["equipment"][0]["voltage"] = 12;
    assert(!send());
    assert(before == testNvs::data && !restMode_isEnabled() && founderOutputs::applied(3) == 60);
    req["backup"].set(b.as<JsonObject>());
    req["expected_revision"] = 0;
    assert(!send());
    assert(before == testNvs::data);
    req["expected_revision"] = 1;
    req["cmd_id"] = "remote-restore";
    req["expires_at_s"] = getEpochSeconds() + 10;
    assert(!send(true));
    req.remove("cmd_id");
    req.remove("expires_at_s");
    req["start_plans"] = true;
    req["backup"]["configuration"]["start_plans"] = true;
    assert(send());
    assert(restMode_isEnabled() && founderOutputs::applied(3) == 0 && manualFans[0] == 0);
    assert(statusJson()["equipment_revision"].as<unsigned>() == 2);
    const auto persisted = testNvs::data;
    founderHistory::loop();
    String plot = readLiveHistory();
    JsonDocument series;
    assert(!deserializeJson(series, plot));
    assert(series["volatile"].as<bool>() && series["samples"].size() == 1 &&
           series["series"].size() >= 7);
    founderHistory::loop();
    assert(persisted == testNvs::data);
    if (!strcmp(argv[1], "--backup-save")) {
      saveNvs(argv[2]);
      return 0;
    }
    req["expected_revision"] = 2;
    testNvs::failKey = "founder-devices/configuration";
    assert(!send());
    testNvs::failKey = "";
    assert(statusJson()["equipment_revision"].as<unsigned>() == 2 && restMode_isEnabled());
    assert(testNvs::data["founder-devices/configuration"] ==
           persisted.at("founder-devices/configuration"));
    assert(founderEquipment::backup(file));
    std::cout << "Backup/history API: secret-free export, validation before pause/write, "
                 "hardware/revision/voltage checks, remote denial, paused restore, restart, write "
                 "failure and RAM-only history passed\n";
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--small-pulse")) {
    assert(run(
        R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Small pulse","output":"OUT5_1","voltage":5,"max_runtime_ms":100}]})"));
    founderEquipment::begin();
    assert(founderEquipment::settingsReady());
    assert(statusJson()["equipment"][0]["automation"]["pulse_ms"].as<unsigned>() == 100);
    return 0;
  }
  if (argc > 1 && !strncmp(argv[1], "--auto-", 7)) {
    const char* cfg =
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"pump","name":"Water","output":"OUT5_1","voltage":5,"max_runtime_ms":1000,"mode":"automatic","automation":{"pulse_ms":500,"cooldown_s":60,"rules":[{"source":"test-sensor","signal":"climate.humidity_pct","direction":"raise","target":60,"band":10,"hysteresis":1,"delay_s":0}]}},{"id":"dev2","profile":"light_0_10v","name":"Light","output":"0_10V_OUT_1","mode":"automatic","automation":{"rules":[{"source":"test-sensor","signal":"light.lux","direction":"raise","target":1000,"band":1000,"hysteresis":10,"delay_s":0}]}}],"fan_ports":[{"enabled":true,"name":"Climate","mode":"automatic","fan_role":"exhaust","automation":{"rules":[{"source":"test-sensor","signal":"climate.temperature_c","direction":"lower","target":24,"band":4,"hysteresis":0.5,"delay_s":0,"maximum":30,"above_percent":100}]}},{"enabled":true,"name":"Circulation","mode":"scheduled","fan_role":"circulation","plan":{"enabled":true,"slots":[],"interval":{"anchor_minute":0,"every_minutes":180,"duration_minutes":10,"percent":40}}}]})";
    const char* profile = R"({"format":"grova-application-profile","schema_version":1,
      "id":"test-fan","version":"1.0.0",
      "name":"Test fan","description":"Test ventilation rule.","category":"example",
      "author":"GROVA","license":"GPL-3.0-only",
      "safety_notes":["Check the configured fallback."],
      "automation":{},
      "sensor_roles":{"air":{"label":"Air","quantity":"climate.temperature_c","required":true}},
      "device_roles":{"fan":{"label":"Fan","capability":"variable","required":true}}})";
    bool loading = !strcmp(argv[1], "--auto-load");
    const bool clockLoss = !strcmp(mode, "--auto-clock-loss");
    if (!strcmp(mode, "--auto-policy-capacity")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      auto automation = config["fan_ports"][0]["automation"];
      auto rules = automation["rules"].as<JsonArray>();
      auto first = rules[0].as<JsonObject>();
      first["source"] = "SHT4x@ch0/0x44";
      auto policy = first["source_policy"].to<JsonObject>();
      policy["signal"] = first["signal"];
      for (unsigned i = 0; i < founderAutomation::MaxPolicySources; ++i)
        policy["sources"].add("SHT4x@ch" + std::to_string(i) + "/0x44");
      policy["quorum"] = 1;
      policy["max_spread"] = 5;
      for (unsigned n = 1; n < founderAutomation::MaxRules; ++n) rules.add(first);
      rules[3]["source_policy"]["quorum"] = 2;
      rules[4]["source_policy"]["max_spread"] = 4;
      rules[5]["source_policy"]["sources"][1] = "SHT4x@ch2/0x44";
      rules[5]["source_policy"]["sources"][2] = "SHT4x@ch1/0x44";
      String error;
      founderAutomation::Config parsed;
      assert(founderAutomation::parse(automation, parsed, true, false, 0, error));
      assert(parsed.count == 6 && parsed.rules[0].sourcePolicy.use_count() == 3);
      for (unsigned n = 0; n < parsed.count; ++n) {
        assert(parsed.rules[n].sourcePolicy->count == 8);
        for (unsigned k = 0; k < n; ++k)
          assert((parsed.rules[n].sourcePolicy == parsed.rules[k].sourcePolicy) == (n < 3));
      }
      // Exercise both public status aliases with the same configuration after persistence and reload.
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()) && founderApp::setRest(true));
      founderEquipment::begin();
      founderWeb::begin();
      for (const auto path : {"/api/status", "/api/v1/status"}) {
        auto& server = *testWeb::started;
        server.request(path, HTTP_GET);
        JsonDocument status;
        assert(server.code == 200 && !deserializeJson(status, server.body));
        auto fan = status["fan_ports"][0];
        assert(fan["automation_status"]["rules"].size() == parsed.count);
        for (unsigned n = 0; n < parsed.count; ++n)
          assert(fan["automation"]["rules"][n]["source_policy"] == rules[n]["source_policy"]);
      }
      std::cout << "Six eight-source rules retained four distinct tables; both HTTP aliases survived reload\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-exact-history")) {
      constexpr char bound[] = "SHT4x@ch1/0x44";
      constexpr char other[] = "SHT4x@ch0/0x44";
      constexpr char signal[] = "climate.temperature_c";
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      auto automation = config["fan_ports"][0]["automation"];
      automation["fallback_percent"] = 17;
      automation["rules"][0]["source"] = bound;
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()));
      founderHistory::begin();
      founderWeb::begin();
      auto& server = *testWeb::started;
      nowMs = 600000;
      for (unsigned frame = 0; frame < 3; ++frame) {
        nowMs += 30000;
        const bool fresh = frame != 1;
        if (fresh) founderDevices::secondClimateSample = nowMs - 123;
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, other);
        founderApp::loop();
        server.arguments.clear();
        server.request("/api/v1/status", HTTP_GET);
        JsonDocument state;
        assert(server.code == 200 && !deserializeJson(state, server.body));
        const auto decision = state["fan_ports"][0]["automation_status"]["rules"][0];
        assert(decision["source"] == bound && decision["signal"] == signal && decision["unit"] == "C");
        assert(decision["input_state"] == (fresh ? "OK" : "STALE"));
        assert(decision["age_ms"] == nowMs - founderDevices::secondClimateSample);
        assert(fresh ? decision["value"] == 30 : decision["value"].isNull());
        assert(manualFans[0] == (fresh ? 100 : 17));
        for (const char* source : {bound, other}) {
          const bool available = fresh || source == other;
          const unsigned value = source == bound ? 30 : 26;
          server.arguments = {{"source", source}, {"signal", signal}, {"sample_ages", "1"}};
          server.request("/api/v1/signals", HTTP_GET);
          JsonDocument sample;
          assert(server.code == 200 && !deserializeJson(sample, server.body));
          assert(sample["source"] == source && sample["signal"] == signal && sample["unit"] == "C");
          assert(sample["quality"] == (available ? "OK" : "STALE"));
          assert(available ? sample["value"] == value : sample["value"].isNull());
          assert(sample["sampled_at_ms"] == (source == bound ? founderDevices::secondClimateSample : nowMs));
          server.request("/api/v1/history", HTTP_GET);
          JsonDocument history;
          assert(server.code == 200 && !deserializeJson(history, server.body));
          auto series = history["series"][0];
          assert(history["series"].size() == 1 && series["values"].size() == frame + 1);
          assert(series["source"] == source && series["signal"] == signal && series["unit"] == "C");
          assert(history["samples"][frame]["uptime_ms"] == nowMs);
          assert(available ? series["values"][frame] == value : series["values"][frame].isNull());
          auto age = series["sample_age_ms"][frame];
          if (available) {
            assert(age.is<unsigned>() && nowMs - age.as<unsigned>() == sample["sampled_at_ms"].as<unsigned>());
          } else {
            assert(age.isNull());
          }
          if (frame == 2 && source == bound) assert(series["values"][1].isNull());
        }
      }
      std::cout << "Exact temperature rule, status and retained history passed loss and return\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-source-policy")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      const char* primary = "SHT4x@ch0/0x44";
      const char* reserve = "SHT4x@ch1/0x44";
      auto rule = config["fan_ports"][0]["automation"]["rules"][0].as<JsonObject>();
      rule["source"] = primary;
      auto policy = rule["source_policy"].to<JsonObject>();
      policy["signal"] = rule["signal"];
      policy["sources"].add(primary);
      policy["sources"].add(reserve);
      policy["quorum"] = 1;
      policy["max_spread"] = 5;
      const auto save = [&] {
        String body;
        serializeJson(config, body);
        assert(run(body.c_str()));
      };
      save();
      {
        assert(founderApp::setRest(true));
        String before, after, error;
        assert(founderEquipment::backup(before));
        const auto probe = std::make_shared<founderAutomation::SourcePolicy>();
        failAllocationSize = lastAllocationSize;
        assert(!founderEquipment::configure(config.as<JsonObjectConst>(), error));
        assert(!failAllocationSize && error == "Not enough memory for sensor source policy");
        assert(founderEquipment::backup(after) && before == after.c_str());
        save();
      }
      nowMs = 600000;
      minuteOfDay = 540;
      std::ofstream trace;
      if (argc == 3) {
        trace.open(argv[2], std::ios::binary);
        assert(trace);
      }
      const auto tick = [&](unsigned primaryAge, unsigned reserveAge, const char* selected,
                            const char* reason, int demand) {
        nowMs += 10;
        signalRegistry_publishAt(SIGNAL_CLIMATE_TEMPERATURE_C, 26, primary, uint32_t(nowMs - primaryAge));
        founderDevices::secondClimateSample = uint32_t(nowMs - reserveAge);
        founderApp::loop();
        auto snapshot = statusJson();
        if (trace.is_open()) {
          String json;
          serializeJson(snapshot, json);
          assert(trace << json.c_str() << '\n');
        }
        auto status = snapshot["fan_ports"][0]["automation_status"];
        auto input = status["rules"][0];
        assert(status["execution_block"] == "NONE" && manualFans[0] == demand);
        assert(input["selection_reason"] == reason && input["primary_quality"] == (primaryAge >= 10000 ? "STALE" : "OK"));
        assert(selected ? input["selected_source"] == selected : input["selected_source"].isNull());
        return snapshot;
      };
      tick(0, 0, primary, "primary", 50);
      tick(10000, 0, reserve, "fallback", 100);
      tick(10001, 0, reserve, "fallback", 100);
      tick(0, 0, primary, "primary", 50);
      tick(10000, 10000, nullptr, "below_quorum", 0);
      tick(0, 0, primary, "primary", 50);
      auto snapshot = statusJson();
      unsigned changes = 0;
      const auto events = snapshot["event_log"]["events"].as<JsonArrayConst>();
      for (auto event : events) {
        if (event["device"] != "FAN1" || event["type"] != "SOURCE_CHANGED") continue;
        if (event["selection_reason"] == "fallback") {
          assert(event["source"] == reserve && event["primary_quality"] == "STALE");
          ++changes;
        }
      }
      assert(changes == 1);
      String backup;
      assert(founderEquipment::backup(backup));
      JsonDocument exported;
      assert(!deserializeJson(exported, backup));
      assert(exported["configuration"]["schema"] == 8);
      assert(exported["configuration"]["fan_ports"][0]["automation"]["rules"][0]["source_policy"] == policy);
      assert(founderApp::setRest(true));
      policy["quorum"] = 2;
      save();
      tick(10000, 0, nullptr, "below_quorum", 0);
      tick(0, 0, primary, "primary", 50);
      if (trace.is_open()) trace.close();
      assert(founderApp::setRest(true));
      policy["quorum"] = 1;
      auto rules = config["fan_ports"][0]["automation"]["rules"].as<JsonArray>();
      assert(rules.add(rule));
      auto independent = rules[1].as<JsonObject>();
      independent.remove("source_policy");
      independent["source"] = reserve;
      independent["target"] = 20;
      save();
      for (unsigned age : {0u, 10000u, 0u}) {
        const bool fallback = age != 0;
        auto observed = tick(age, 0, fallback ? reserve : primary, fallback ? "fallback" : "primary", 100);
        auto fan = observed["fan_ports"][0];
        auto decision = fan["automation_status"];
        assert(fan["automation"]["rules"][1]["source_policy"].isNull());
        assert(decision["winning_rule"].as<int>() == (fallback ? 0 : 1));
        auto assigned = decision["rules"][0];
        assert(assigned["selected"] == fallback && assigned["requested_percent"] == (fallback ? 100 : 50));
        auto exact = decision["rules"][1];
        assert(exact["source"] == reserve && exact["requested_percent"] == 100 && exact["selected"] == !fallback);
      }
      std::cout << "Running fan rule: reserve, quorum, recovery and competing exact-source demand passed\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-cooldown-wrap")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      config["equipment"][0]["automation"]["cooldown_s"] = 86400;
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()));
      nowMs = UINT32_MAX - 1000;
      minuteOfDay = 540;
      const auto demand = [] {
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
        founderApp::loop();
      };
      demand();
      assert(founderOutputs::remainingMs(1) == 500);
      nowMs += 100;
      assert(founderApp::setRest(true));
      assert(!founderOutputs::applied(1));
      assert(founderApp::setRest(false));
      const auto ledger = testNvs::data.at("founder-devices/plan-ledger");
      testEpoch += 86401;
      ++minuteOfDay;
      nowMs = uint32_t(nowMs + 86399999);
      simulatedTimerOffsetUs += (int64_t{1} << 32) * 1000;
      demand();
      assert(highWrites[founder::OUT5_1] == 1 && !founderOutputs::applied(1));
      assert(statusJson()["equipment"][0]["automation_status"]["cooldown_remaining_s"] == 1);
      assert(testNvs::data.at("founder-devices/plan-ledger") == ledger);
      ++nowMs;
      demand();
      assert(highWrites[founder::OUT5_1] == 2 && founderOutputs::remainingMs(1) == 500);
      std::cout << "Sensor pump: interrupted 24-hour cooldown across millis wrap passed\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-pulse-arbitration")) {
      assert(run(cfg));
      nowMs = 600000;
      minuteOfDay = 540;
      const uint32_t start = testEpoch;
      const auto observe = [&](uint32_t epoch, unsigned minute, const char* block, bool on) {
        testEpoch = epoch;
        minuteOfDay = minute;
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
        founderApp::loop();
        auto status = statusJson();
        const auto row = status["equipment"][0];
        const auto decision = row["automation_status"];
        assert(decision["winning_rule"] == 0 && decision["demand_percent"] == 100);
        assert(decision["execution_block"] == block);
        assert(decision["rules"][0]["selected"] == on);
        assert(row["applied_percent"] == (on ? 100 : 0));
        assert(row["reason"] == (on ? "AUTO" : block));
        assert(founderOutputs::applied(1) == (on ? 100 : 0));
      };
      observe(start, 540, "NONE", true);
      assert(!founderEquipment::setLocalLevel(0, 100));
      assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":250,"event_id":"contended"})"));
      nowMs += 500;
      testTimer::fire();
      observe(start, 540, "PUMP_COOLDOWN", false);
      const auto stopped = testNvs::data;
      observe(start - 1, 539, "PUMP_CLOCK_REVERSED", false);
      // Advancing the RTC by an hour must not shorten the real off interval.
      observe(start + 3600, 600, "PUMP_COOLDOWN", false);
      assert(statusJson()["equipment"][0]["automation_status"]["cooldown_remaining_s"] == 60);
      nowMs += 59000;
      observe(start + 59, 541, "PUMP_COOLDOWN", false);
      assert(statusJson()["equipment"][0]["automation_status"]["cooldown_remaining_s"] == 1);
      nowMs += 999;
      observe(start + 3600, 600, "PUMP_COOLDOWN", false);
      assert(statusJson()["equipment"][0]["automation_status"]["cooldown_remaining_s"] == 1);
      ++nowMs;
      observe(start + 60, 540, "PUMP_MINUTE_USED", false);
      observe(start + 61, 539, "PUMP_MINUTE_USED", false);
      assert(testNvs::data == stopped && highWrites[founder::OUT5_1] == 1);
      observe(start + 62, 541, "NONE", true);
      assert(highWrites[founder::OUT5_1] == 2);
      assert(founderApp::setRest(true));
      assert(statusJson()["equipment"][0]["automation_status"]["execution_block"] == "REST");
      assert(founderOutputs::applied(1) == 0);
      std::cout << "Automatic pump arbitration: ownership, cooldown, UTC reversal, local replay and Pause passed\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-exclusive-events")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      auto pump = config["equipment"][0]["automation"].as<JsonObject>();
      auto fan = config["fan_ports"][0]["automation"].as<JsonObject>();
      pump["demand_policy"] = "exclusive";
      fan["demand_policy"] = "exclusive";
      pump["rules"].as<JsonArray>().add(fan["rules"][0].as<JsonObjectConst>());
      fan["rules"].as<JsonArray>().add(pump["rules"][0].as<JsonObjectConst>());
      String request;
      serializeJson(config, request);
      assert(run(request.c_str()));
      nowMs = 600000;
      minuteOfDay = 540;
      const auto tick = [&](float temperature) {
        nowMs += 10;
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, temperature, "test-sensor");
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
        founderApp::loop();
      };
      tick(24);
      assert(manualFans[0] == 100 && founderOutputs::applied(1) == 100);
      assert(statusJson()["equipment"][0]["last_run"]["state"] == "STARTED");
      tick(26);
      assert(manualFans[0] == 0 && founderOutputs::applied(1) == 0);
      auto blocked = statusJson();
      assert(blocked["equipment"][0]["last_run"]["state"] == "INTERRUPTED");
      assert(blocked["fan_ports"][0]["automation_status"]["reason"] == "NORMAL_CONFLICT");
      assert(blocked["equipment"][0]["automation_status"]["winning_rule"] == -1);
      tick(26);
      tick(24);
      assert(manualFans[0] == 100 && founderOutputs::applied(1) == 0);
      tick(24);
      auto recovered = statusJson();
      const auto events = recovered["event_log"]["events"].as<JsonArrayConst>();
      for (const char* device : {"FAN1", "dev1"}) {
        unsigned warnings = 0, endings = 0;
        for (const auto event : events) {
          if (event["device"] != device) continue;
          if (event["type"] == "NORMAL_CONFLICT") { ++warnings; assert(event["severity"] == "warning"); }
          if (event["type"] == "NORMAL_CONFLICT_ENDED") { ++endings; assert(event["severity"] == "info"); }
        }
        assert(warnings == 1 && endings == 1);
      }
      // Both warning records survive recovery. Neither is an active panel fault.
      assert(recovered["active_faults"].size() == 0 && founderApp::activeFaultMask() == 0);
      std::cout << "Exclusive demand: PWM recovery, interrupted timed output, cooldown and paired events passed\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-curve-outputs")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      auto devices = config["equipment"].as<JsonArray>();
      devices.remove(0);
      const auto setCurve = [](JsonObject port, bool rising) {
        auto automation = port["automation"].as<JsonObject>();
        automation["fallback_percent"] = 15;
        auto rules = automation["rules"].to<JsonArray>();
        auto rule = rules.add<JsonObject>();
        rule["source"] = "test-sensor";
        rule["signal"] = "climate.temperature_c";
        rule["direction"] = "lower";
        rule["target"] = 25;
        rule["band"] = 5;
        rule["delay_s"] = 0;
        rule["curve_slew_pct_s"] = 20;
        for (unsigned n = 0; n < 3; ++n) {
          auto point = rule["curve"].add<JsonObject>();
          point["input"] = 20 + 5 * n;
          point["percent"] = rising ? 20 + 30 * n : 80 - 30 * n;
        }
      };
      setCurve(devices[0].as<JsonObject>(), false);
      setCurve(config["fan_ports"][0].as<JsonObject>(), true);
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()));
      const auto tick = [&](float temperature, unsigned elapsed, int pwm, int analog) {
        nowMs += elapsed;
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, temperature, "test-sensor");
        founderApp::loop();
        assert(manualFans[0] == pwm && founderOutputs::applied(3) == analog);
      };
      tick(15, 250, 20, 80);
      tick(35, 500, 30, 70);
      tick(35, 500, 40, 60);
      tick(35, 2000, 80, 20);
      signalRegistry_invalidate(SIGNAL_CLIMATE_TEMPERATURE_C);
      nowMs += 250;
      founderApp::loop();
      assert(manualFans[0] == 15 && founderOutputs::applied(3) == 15);
      tick(25, 250, 50, 50);
      assert(founderApp::setRest(true));
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 0);
      std::cout << "Rising PWM and falling 0-10 V command curves: clamps, slew, fallback and Pause passed\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-override-diagnostics")) {
      assert(run(cfg));
      const auto tick = [&] {
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, "test-sensor");
        founderApp::loop();
      };
      tick();
      assert(manualFans[0] == 50);
      assert(founderEquipment::setLocalLevel(5, 55));
      tick();
      assert(manualFans[0] == 55);
      auto status = statusJson();
      const auto decision = status["fan_ports"][0]["automation_status"];
      assert(decision["execution_block"] == "MANUAL_OVERRIDE" && decision["demand_percent"] == 50);
      assert(decision["evaluated_at_ms"] == uint32_t(nowMs));
      const auto countEvents = [](const char* kind, int percent = -1) {
        auto snapshot = statusJson();
        unsigned count = 0;
        const auto events = snapshot["event_log"]["events"].as<JsonArrayConst>();
        for (const auto event : events) {
          if (event["device"] == "FAN1" && event["type"] == kind &&
              (percent < 0 || event["percent"] == percent)) ++count;
        }
        return count;
      };
      tick();
      assert(countEvents("OVERRIDE_ACTIVE", 55) == 1);
      assert(founderEquipment::setLocalLevel(5, 0));
      tick();
      assert(manualFans[0] == 0 && countEvents("OVERRIDE_ACTIVE", 0) == 1);
      nowMs += 900001;
      tick();
      assert(manualFans[0] == 50 && countEvents("OVERRIDE_ENDED") == 1);
      assert(statusJson()["fan_ports"][0]["automation_status"]["execution_block"] == "NONE");
      tick();
      assert(countEvents("OVERRIDE_ENDED") == 1);
      assert(founderEquipment::setLocalLevel(5, 85));
      tick();
      assert(manualFans[0] == 85);
      simulatedFanFault = true;
      tick();
      assert(manualFans[0] == 0 && !founderEquipment::setLocalLevel(5, 100));
      auto tripped = statusJson();
      assert(tripped["fan_ports"][0]["override_remaining_s"] == 0);
      assert(tripped["fan_ports"][0]["automation_status"]["execution_block"] == "TACHO_FAULT");
      simulatedFanFault = false;
      tick();
      assert(manualFans[0] == 50);  // A cleared fault cannot replay the override.
      assert(founderEquipment::setLocalLevel(5, 80));
      assert(founderApp::setRest(true));
      tick();
      assert(manualFans[0] == 0 && !founderEquipment::setLocalLevel(5, 100));
      assert(statusJson()["fan_ports"][0]["automation_status"]["execution_block"] == "REST");
      return 0;
    }
    if (!strcmp(mode, "--auto-simple-safety") || !strcmp(mode, "--auto-advanced-safety")) {
      const bool advanced = !strcmp(mode, "--auto-advanced-safety");
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      config.remove("start_plans");
      if (advanced) {
        auto gate = config["equipment"][0]["automation"]["condition"].to<JsonObject>();
        gate["op"] = "lt";
        gate["rule"] = 0;
        gate["value"] = 40;
      }
      String encoded;
      serializeJson(config, encoded);
      assert(run(encoded.c_str()));
      founderEquipment::begin();
      String backup;
      assert(founderEquipment::backup(backup));
      JsonDocument saved;
      assert(!deserializeJson(saved, backup));
      assert(saved["configuration"]["schema"] == (advanced ? 2 : 1));
      assert(founderApp::setRest(false));
      const auto sample = [&](float humidity) {
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, humidity, "test-sensor");
        founderApp::loop();
      };
      nowMs = 1000;
      sample(30);
      assert(founderOutputs::applied(1) == 0);
      nowMs = 600000;
      sample(30);
      assert(founderOutputs::applied(1) == 100);
      assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":250,"event_id":"manual-owned"})"));
      assert(founderApp::setRest(true) && founderOutputs::applied(1) == 0);
      assert(founderApp::setRest(false));
      sample(30);
      assert(founderOutputs::applied(1) == 0);
      nowMs += 61000;
      ++minuteOfDay;
      testEpoch += 61;
      sample(45);
      assert(founderOutputs::applied(1) == (advanced ? 0 : 100));
      nowMs += 500;
      testTimer::fire();
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(mode, "--auto-reuse-damaged")) {
      assert(restMode_isEnabled() && !founderEquipment::settingsReady());
      const auto damaged = statusJson();
      const auto record = damaged["pump_records"]["scheduled_runs"];
      assert(!record.isUnbound() && record.isNull());
      assert(!founderApp::setRest(false) && !highWrites[founder::OUT5_1]);
      return 0;
    }
    if (!strcmp(mode, "--auto-reuse-save") || !strcmp(mode, "--auto-reuse-load")) {
      assert(argc == 3);
      nowMs = 600000;
      minuteOfDay = 540;
      const auto demand = [] {
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
        founderApp::loop();
      };
      if (!strcmp(mode, "--auto-reuse-save")) {
        JsonDocument next;
        assert(!deserializeJson(next, cfg));
        auto pump = next["equipment"][0];
        const auto assign = [&](unsigned revision) {
          if (revision) {
            assert(founderApp::setRest(true));
            next["expected_revision"] = revision;
          }
          String body;
          serializeJson(next, body);
          assert(run(body.c_str()));
        };
        pump["automation"]["cooldown_s"] = 120;
        assign(0);
        demand();
        assert(founderOutputs::remainingMs(1) == 500);
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        // Reuse the first slot on a different output after the short cooldown.
        pump["output"] = "OUT12_1";
        pump["voltage"] = 12;
        pump["automation"]["cooldown_s"] = 60;
        assign(1);
        testEpoch += 60;
        ++minuteOfDay;
        demand();
        assert(!highWrites[founder::OUT12_1]);
        assert(statusJson()["equipment"][0]["automation_status"]["cooldown_remaining_s"] == 60);
        nowMs += 60000;
        demand();
        assert(founderOutputs::remainingMs(0) == 500);
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        pump["output"] = "OUT5_1";
        pump["voltage"] = 5;
        pump["id"] = "dev3";
        pump["automation"]["cooldown_s"] = 120;
        assign(2);
        saveNvs(argv[2]);
      } else {
        testEpoch += 60;
        ++minuteOfDay;
      }
      const auto writes = highWrites[founder::OUT5_1];
      demand();
      assert(!restMode_isEnabled());
      assert(highWrites[founder::OUT5_1] == writes && founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][1]["automation_status"]["cooldown_remaining_s"] == 60);
      checkPumpRecord("scheduled_runs", "plan-ledger", 3);
      assert(founderApp::requiresExtendedPlanLedger());
      testEpoch += 60;
      ++minuteOfDay;
      if (!strcmp(mode, "--auto-reuse-save")) {
        demand();
        assert(statusJson()["equipment"][1]["automation_status"]["execution_block"] == "PUMP_COOLDOWN");
        assert(highWrites[founder::OUT5_1] == writes);
        nowMs += 60000;
      }
      demand();
      assert(founderOutputs::remainingMs(1) == 500);
      // Both outputs now have their own last_run again.
      const auto& compact = testNvs::data.at("founder-devices/plan-ledger");
      assert(compact.size() == (6 + 5 * 17 + 1) * sizeof(uint32_t) && compact[0] == 2);
      checkPumpRecord("scheduled_runs", "plan-ledger", 2);
      assert(!founderApp::requiresExtendedPlanLedger());
      return 0;
    }
    if (!strcmp(mode, "--auto-remap-save") || !strcmp(mode, "--auto-remap-load")) {
      assert(argc == 3);
      nowMs = 600000;
      minuteOfDay = 540;
      const auto demand = [] {
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
        founderApp::loop();
      };
      const bool save = !strcmp(mode, "--auto-remap-save");
      if (save) {
        assert(run(cfg));
        demand();
        assert(founderOutputs::remainingMs(1) == 500);
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        assert(founderApp::setRest(true));
        JsonDocument next;
        assert(!deserializeJson(next, cfg));
        next["expected_revision"] = 1;
        next["equipment"][0]["id"] = "dev2";
        next["equipment"][1]["id"] = "dev1";
        String body;
        serializeJson(next, body);
        assert(run(body.c_str()));
        saveNvs(argv[2]);
      }
      const auto ledger = testNvs::data.at("founder-devices/plan-ledger");
      const auto writes = highWrites[founder::OUT5_1];
      testEpoch += 59;
      nowMs += 59000;
      demand();
      assert(!restMode_isEnabled());
      assert(founderOutputs::applied(1) == 0 && highWrites[founder::OUT5_1] == writes);
      const auto status = statusJson();
      const auto decision = status["equipment"][1]["automation_status"];
      assert(decision["execution_block"] == "PUMP_COOLDOWN" && decision["cooldown_remaining_s"] == 1);
      ++testEpoch;
      nowMs += 1000;
      demand();
      assert(statusJson()["equipment"][1]["reason"] == "PUMP_MINUTE_USED");
      assert(testNvs::data.at("founder-devices/plan-ledger") == ledger && highWrites[founder::OUT5_1] == writes);
      ++minuteOfDay;
      demand();
      assert(founderOutputs::remainingMs(1) == 500 && highWrites[founder::OUT5_1] == writes + 1);
      return 0;
    }
    if (!strcmp(mode, "--auto-pump-started")) {
      assert(argc == 3 && run(cfg));
      nowMs = 600000;
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
      founderApp::loop();
      assert(founderOutputs::remainingMs(1) == 500);
      saveNvs(argv[2]);
      return 0;
    }
    if (!strcmp(mode, "--auto-reset-equipment") || !strcmp(mode, "--auto-reset-load")) {
      assert(argc == 4);
      const std::string fault = argv[3];
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      config["equipment"][0]["max_daily_runtime_ms"] = 500;
      String body;
      serializeJson(config, body);
      nowMs = 600000;
      if (!strcmp(mode, "--auto-reset-load")) {
        nowMs += 60000;
        testEpoch += 60;
        ++minuteOfDay;
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
        founderApp::loop();
        assert(restMode_isEnabled() && founderEquipment::settingsReady());
        const auto after = statusJson();
        assert(after["equipment_revision"] == (fault == "write" ? 1 : 2));
        assert(after["equipment"].size() == (fault == "write" ? 2 : 0));
        for (auto fan : after["fan_ports"].as<JsonArrayConst>()) {
          assert(fan["enabled"] == (fault == "write"));
          if (fault != "write") assert(fan["mode"] == "manual" && !fan["automation_ready"].as<bool>());
        }
        for (const auto& port : founder::OUTPUTS) assert(!highWrites[port.pin]);
        assert(!positiveFanWrites);
        assert(run(body.c_str()));  // Reassignment cannot refund today's reservation.
        founderApp::loop();
        assert(statusJson()["equipment"][0]["reason"] == "PUMP_DAILY_LIMIT");
        assert(!highWrites[founder::OUT5_1]);
        return 0;
      }
      assert(run(body.c_str()));
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
      founderApp::loop();
      assert(founderOutputs::applied(1) == 100);
      const std::string head = std::string(R"({"cmd":"reset_equipment","boot_session_id":")") +
                               founderApp::bootSession() + R"(",)";
      const std::string fields = R"("expected_revision":1,"confirm":true)";
      const std::string reset = head + fields + "}";
      assert(!run(reset.c_str()) && founderOutputs::applied(1) == 100);
      assert(founderApp::setRest(true));
      assert(testNvs::data.count("founder-devices/pump-budget") && testNvs::data.count("founder-devices/plan-ledger"));
      const auto before = testNvs::data;
      const unsigned attempts = testNvs::writeAttempts;
      for (auto invalid : {R"("confirm":true)", R"("expected_revision":1)", R"("expected_revision":0,"confirm":true)",
                           R"("expected_revision":1,"confirm":false)", R"("expected_revision":1,"confirm":1)",
                           R"("expected_revision":1,"confirm":true,"start_plans":false)"})
        assert(!run((head + invalid + "}").c_str()));
      assert(!run(R"({"cmd":"reset_equipment","expected_revision":1,"confirm":true})"));
      assert(!run(R"({"cmd":"reset_equipment","boot_session_id":"0000000000000000","expected_revision":1,"confirm":true})"));
      assert(!run((head + fields + R"(,"cmd_id":"remote-reset","expires_at_s":1800000030})").c_str(), true));
      String result;
      assert(!founderApp::httpCommand(reset.c_str(), result, founderApp::operationGeneration() - 1));
      assert(founderOutputTest::start(2, 100));
      assert(!run(reset.c_str()) && founderOutputTest::running());
      founderOutputTest::stop();
      assert(testNvs::data == before && testNvs::writeAttempts == attempts);
      const std::string key = "founder-devices/configuration";
      if (fault == "write") testNvs::failKey = key;
      if (fault == "commit") testNvs::failCommitKey = key;
      if (fault == "read") testNvs::failReadKey = key;
      testNvs::afterWrite = [&](const std::string& name) {
        assert(name == key && restMode_isEnabled());
        for (unsigned i = 0; i < 5; ++i) assert(founderOutputs::applied(i) == 0);
      };
      assert(run(reset.c_str()) == (fault == "normal"));
      testNvs::afterWrite = {};
      testNvs::failKey.clear();
      testNvs::failCommitKey.clear();
      testNvs::failReadKey.clear();
      assert(testNvs::writeAttempts == attempts + 1 && restMode_isEnabled());
      assert(founderEquipment::localRevision() == (fault == "normal" ? 2 : 1));
      if (fault == "normal") assert(!run(reset.c_str()));
      if (fault == "read" || fault == "commit") {
        assert(!founderEquipment::settingsReady() && !founderApp::setRest(false));
        assert(!run(reset.c_str()));
      }
      auto expected = before;
      if (fault != "write") expected[key] = testNvs::data.at(key);
      assert(testNvs::data == expected && testNvs::writeAttempts == attempts + 1);
      saveNvs(argv[2]);
      return 0;
    }
    if (!strcmp(mode, "--auto-pulse-freshness")) {
      assert(argc == 3);
      const std::string scenario = argv[2];
      const bool redundant = scenario == "quorum" || scenario == "fallback";
      const bool fresh = scenario == "fresh";
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      auto pump = config["equipment"][0];
      if (scenario != "ledger") pump["max_daily_runtime_ms"] = 500;
      auto rule = pump["automation"]["rules"][0];
      const char* primary = "SHT4x@ch0/0x44";
      rule["source"] = primary;
      rule["target"] = 90;
      if (redundant) {
        auto policy = rule["source_policy"].to<JsonObject>();
        policy["signal"] = rule["signal"];
        policy["sources"].add(primary);
        policy["sources"].add("SHT4x@ch1/0x44");
        policy["quorum"] = scenario == "quorum" ? 2 : 1;
        policy["max_spread"] = 5;
      }
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()));
      const uint32_t at = scenario == "wrap" ? UINT32_MAX - 1 : 600000;
      nowMs = at - (scenario == "quorum" ? 9000 : 9997);
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 75, primary);
      if (redundant) founderDevices::secondClimateSample = at - (scenario == "quorum" ? 9997 : 9000);
      nowMs = at;
      const auto before = highWrites[founder::OUTPUTS[1].pin];
      bool injected = false;
      testNvs::afterWrite = [&](const std::string& key) {
        if (injected || key != (scenario == "ledger" ? "founder-devices/plan-ledger" : "founder-devices/pump-budget"))
          return;
        injected = true;
        nowMs = uint32_t(nowMs + (fresh ? 2 : 3));
        // Only the 32-bit millisecond clock wraps on the target.
        if (scenario == "wrap") simulatedTimerOffsetUs += (int64_t{1} << 32) * 1000;
        if (scenario == "changed") signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 99, primary);
      };
      founderApp::loop();
      testNvs::afterWrite = {};
      assert(injected);
      assert(highWrites[founder::OUTPUTS[1].pin] == before + unsigned(fresh));
      const auto status = statusJson();
      assert(status["equipment"][0]["last_run"]["state"] == (fresh ? "STARTED" : "START_FAILED"));
      if (!fresh) {
        assert(!founderOutputs::applied(1));
        assert(status["equipment"][0]["automation_status"]["execution_block"] == "PUMP_INPUT_CHANGED");
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 75, primary);
        if (redundant) founderDevices::secondClimateSample = nowMs;
        founderApp::loop();
        assert(highWrites[founder::OUTPUTS[1].pin] == before);
      }
      return 0;
    }
    if (!strcmp(mode, "--auto-pump-budget")) {
      JsonDocument limited;
      assert(!deserializeJson(limited, cfg));
      const bool noBudget = argc == 3 && (!strcmp(argv[2], "--clock-loss") || !strcmp(argv[2], "--clock-reverse-free"));
      if (!noBudget) limited["equipment"][0]["max_daily_runtime_ms"] = 500;
      String body;
      serializeJson(limited, body);
      assert(run(body.c_str()));
      nowMs = 600000;
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
      if (argc == 3 && !strncmp(argv[2], "--clock-", 8)) {
        checkScheduledClockChange(0, !noBudget, argv[2]);
        return 0;
      }
      if (argc == 3) {
        capturePumpReservations(argv[2], "founder-devices/plan-ledger", [] { founderApp::loop(); });
      } else {
        founderApp::loop();
      }
      assert(founderOutputs::remainingMs(1) == 500);
      nowMs += 500;
      testTimer::fire();
      founderApp::loop();
      nowMs += 60000;
      testEpoch += 60;
      ++minuteOfDay;
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 30, "test-sensor");
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][0]["runtime_budget_reserved_ms"] == 500);
      assert(statusJson()["equipment"][0]["automation_status"]["execution_block"] == "PUMP_DAILY_LIMIT");
      return 0;
    }
    if (!strcmp(mode, "--auto-clock-loss-config")) {
      constexpr char Flag[] = "continue_on_clock_loss";
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      config.remove("start_plans");
      auto pump = config["equipment"][0];
      auto light = config["equipment"][1];
      auto fan = config["fan_ports"][0];
      auto scheduled = config["fan_ports"][1];
      pump["automation"]["rules"][0]["source"] = "SHT4x@ch0/0x44";
      auto lightRule = light["automation"]["rules"][0];
      lightRule["signal"] = "climate.temperature_c";
      lightRule["source"] = "SHT4x@ch0/0x44";
      lightRule["target"] = 24;
      lightRule["band"] = 4;
      lightRule["hysteresis"] = 0.5;
      fan["automation"]["rules"][0]["source"] = "SHT4x@ch0/0x44";
      const auto save = [&] {
        String body;
        serializeJson(config, body);
        return run(body.c_str());
      };
      const auto storedBefore = testNvs::data;
      const auto revisionBefore = founderEquipment::localRevision();
      pump[Flag] = true;
      assert(!save());
      pump.remove(Flag);
      scheduled[Flag] = true;
      assert(!save());
      scheduled.remove(Flag);
      fan[Flag] = "true";
      assert(!save());
      fan[Flag] = true;
      JsonDocument condition;
      assert(!deserializeJson(condition, R"({"op":"time_window","start_minute":0,"end_minute":1})"));
      fan["automation"]["condition"].set(condition.as<JsonObjectConst>());
      assert(!save());
      fan["automation"].remove("condition");
      assert(testNvs::data == storedBefore && founderEquipment::localRevision() == revisionBefore);

      light[Flag] = true;
      assert(save());
      assert(restMode_isEnabled());
      String exported;
      assert(founderEquipment::backup(exported));
      JsonDocument backup;
      assert(!deserializeJson(backup, exported));
      const auto payload = backup["configuration"];
      assert(payload["schema"] == 6 && payload["fan_ports"][0][Flag] == true &&
             payload["equipment"][1][Flag] == true);
      founderEquipment::begin();
      assert(founderEquipment::settingsReady());
      const auto loaded = statusJson();
      assert(loaded["fan_ports"][0][Flag] == true && loaded["equipment"][1][Flag] == true);
      assert(loaded["equipment"][0][Flag].isUnbound() && loaded["fan_ports"][1][Flag].isUnbound());
      fan.remove(Flag);
      light.remove(Flag);
      assert(save());
      JsonDocument restore;
      restore["cmd"] = "restore_equipment";
      restore["expected_revision"] = founderEquipment::localRevision();
      restore["backup"].set(backup.as<JsonObjectConst>());
      String request;
      serializeJson(restore, request);
      assert(run(request.c_str()));
      const auto restored = statusJson();
      assert(restMode_isEnabled() && restored["fan_ports"][0][Flag] == true &&
             restored["equipment"][1][Flag] == true);
      std::cout << "Clock-loss opt-in validates, reloads and restores while paused\n";
      return 0;
    }
    if (!strcmp(mode, "--auto-clock-loss-enabled")) {
      JsonDocument config;
      assert(!deserializeJson(config, cfg));
      config["fan_ports"][0]["continue_on_clock_loss"] = true;
      config["fan_ports"][0]["automation"]["fallback_percent"] = 25;
      config["equipment"][1]["continue_on_clock_loss"] = true;
      String request;
      serializeJson(config, request);
      clockReady = false;
      assert(run(request.c_str()));
      assert(!restMode_isEnabled());
      nowMs = 600000;
      minuteOfDay = 540;
      const auto publishReadings = [] {
        signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, "test-sensor");
        signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
        signalRegistry_publish(SIGNAL_LIGHT_LUX, 500, "test-sensor");
      };
      publishReadings();
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 0 && founderOutputs::applied(1) == 0);
      clockReady = true;
      founderApp::loop();
      assert(manualFans[0] == 50 && manualFans[1] == 40);
      assert(founderOutputs::applied(3) == 50 && founderOutputs::applied(1) == 100);

      clockReady = false;
      founderApp::loop();
      assert(manualFans[0] == 50 && manualFans[1] == 0);
      assert(founderOutputs::applied(3) == 50 && founderOutputs::applied(1) == 0);
      const auto continuing = statusJson();
      assert(continuing["fan_ports"][0]["automation_status"]["continuing_without_clock"] == true);
      assert(continuing["fan_ports"][0]["automation_status"]["execution_block"] == "NONE");
      assert(continuing["equipment"][1]["automation_status"]["continuing_without_clock"] == true);
      assert(continuing["equipment"][0]["automation_status"]["execution_block"] == "WAIT_TIME");
      assert(continuing["equipment"][0]["last_run"]["state"] == "INTERRUPTED");
      const auto ledger = testNvs::data.at("founder-devices/plan-ledger");
      nowMs += founderAutomation::InputMaxAgeMs;
      founderApp::loop();
      assert(manualFans[0] == 25 && founderOutputs::applied(3) == 0);
      publishReadings();
      founderApp::loop();
      assert(manualFans[0] == 50 && founderOutputs::applied(3) == 50);
      assert(testNvs::data.at("founder-devices/plan-ledger") == ledger);

      simulatedFanFault = true;
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 50);
      assert(statusJson()["fan_ports"][0]["automation_status"]["execution_block"] == "TACHO_FAULT");
      simulatedFanFault = false;
      founderApp::loop();
      assert(manualFans[0] == 0);
      clockReady = true;
      founderApp::loop();
      assert(manualFans[0] == 50 && founderOutputs::applied(1) == 0);

      assert(founderEquipment::setLocalLevel(5, 0));
      clockReady = false;
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 50);
      assert(statusJson()["fan_ports"][0]["override_remaining_s"] == 0);
      setupPortalActive = true;
      directWifi = true;
      founderApp::loop();
      assert(founderOutputs::applied(3) == 50);
      directWifi = false;
      founderApp::loop();
      assert(founderOutputs::applied(3) == 0);
      setupPortalActive = false;
      founderApp::loop();
      assert(founderOutputs::applied(3) == 0);

      clockReady = true;
      founderApp::loop();
      assert(manualFans[0] == 50 && founderOutputs::applied(3) == 50);
      assert(founderApp::setRest(true));
      clockReady = false;
      assert(founderApp::setRest(false));
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 0);
      assert(gpio[founder::OUTPUTS[1].pin] == LOW);
      clockReady = true;
      founderApp::loop();
      assert(manualFans[0] == 50 && founderOutputs::applied(3) == 50);
      founderOutputs::inhibit();
      clockReady = false;
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 0);
      std::cout << "Clock-loss opt-in honors prior release, sensor fallback, time gates and stop interlocks\n";
      return 0;
    }
    if (clockLoss) {
      JsonDocument config, expression;
      assert(!deserializeJson(config, cfg));
      assert(!deserializeJson(expression, R"({"op":"or","args":[{"op":"lt","rule":0,"value":750},{"op":"time_window","start_minute":0,"end_minute":1}]})"));
      config["equipment"][1]["automation"]["condition"].set(expression.as<JsonObjectConst>());
      config["fan_ports"][0]["automation"]["fallback_percent"] = 25;
      String body;
      serializeJson(config, body);
      assert(run(body.c_str()));
    } else if (!loading) {
      assert(run(cfg));
    }
    nowMs = 600000;
    minuteOfDay = 540;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, "test-sensor");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
    signalRegistry_publish(SIGNAL_LIGHT_LUX, 500, "test-sensor");
    if (loading) {
      assert(statusJson()["equipment"][0]["last_run"]["state"].as<std::string>() ==
             "INTERRUPTED_UNKNOWN");
    }
    founderApp::loop();
    assert(!restMode_isEnabled());
    assert(manualFans[0] == 50 && manualFans[1] == 40);
    if (clockLoss) {
      assert(founderOutputs::applied(3) == 50 && founderOutputs::applied(1) == 100);
      clockReady = false;
      unsigned interruptedWrites = 0;
      testNvs::afterWrite = [&](const std::string& key) {
        if (key == "founder-devices/plan-ledger") {
          ++interruptedWrites;
          assert(founderOutputs::applied(1) == 0 && gpio[founder::OUTPUTS[1].pin] == LOW);
        }
      };
      founderApp::loop();
      testNvs::afterWrite = {};
      assert(interruptedWrites == 1);
      const unsigned priorStatusReads = calendarReads;
      const auto blocked = statusJson();
      assert(calendarReads == priorStatusReads + 1);
      assert(blocked["time_synced"] == false && blocked["epoch_s"] == 0);
      assert(manualFans[0] == 0 && manualFans[1] == 0);
      assert(founderOutputs::applied(3) == 0 && founderOutputs::applied(1) == 0);
      assert(blocked["fan_ports"][0]["automation_status"]["execution_block"] == "WAIT_TIME");
      assert(blocked["equipment"][1]["automation_status"]["execution_block"] == "WAIT_TIME");
      assert(blocked["fan_ports"][0]["automation_status"]["condition_requires_calendar"] == false);
      assert(blocked["equipment"][1]["automation_status"]["condition_requires_calendar"] == true);
      assert(blocked["fan_ports"][0]["automation_status"]["clock_loss_candidate"] == true);
      assert(blocked["equipment"][1]["automation_status"]["clock_loss_candidate"] == false);
      assert(blocked["equipment"][0]["automation_status"]["clock_loss_candidate"] == false);
      assert(blocked["fan_ports"][1]["automation_status"].isUnbound());
      assert(blocked["equipment"][0]["last_run"]["state"] == "INTERRUPTED");

      nowMs += founderAutomation::InputMaxAgeMs;
      founderApp::loop();
      assert(manualFans[0] == 0 && founderOutputs::applied(3) == 0);
      clockReady = true;
      founderApp::loop();
      assert(manualFans[0] == 25 && manualFans[1] == 40);
      assert(founderOutputs::applied(1) == 0 && founderOutputs::applied(3) == 0);
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, "test-sensor");
      signalRegistry_publish(SIGNAL_LIGHT_LUX, 500, "test-sensor");
      signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
      founderApp::loop();
      assert(manualFans[0] == 50 && founderOutputs::applied(3) == 50);
      assert(founderOutputs::applied(1) == 0);
      std::cout << "Clock loss: outputs blocked and interrupted pulse not replayed on recovery\n";
      return 0;
    }
    String bindings;
    assert(founderProfile::previewBindings(profile, bindings) == 200);
    JsonDocument unavailable;
    assert(!deserializeJson(unavailable, bindings.c_str()));
    assert(unavailable["missing_required_candidates"].as<bool>());
    const auto previousCatalog = founderDevices::signalCatalog;
    founderDevices::signalCatalog = R"("devices":[
       {"source":"SHT4x@ch0/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]},
       {"source":"VEML7700@ch2/0x10","signals":[{"id":"light.lux","quality":"OK"}]}])";
    assert(founderProfile::previewBindings(profile, bindings) == 200);
    founderDevices::signalCatalog = previousCatalog;
    JsonDocument availableBindings;
    assert(!deserializeJson(availableBindings, bindings.c_str()));
    assert(availableBindings["device_roles"]["fan"]["candidates"].size() == 3);
    assert(!availableBindings["missing_required_candidates"].as<bool>());
    assert(availableBindings["sensor_roles"]["air"]["candidates"].size() == 1);
    assert(availableBindings["sensor_roles"]["air"]["candidates"][0]["source"].as<std::string>() == "SHT4x@ch0/0x44");
    assert(availableBindings["equipment_revision"].as<unsigned>() == founderEquipment::localRevision());
    assert(founderProfile::previewBindings("{}", bindings) == 400);
    founderAutomation::Config tieConfig;
    tieConfig.count = 2;
    founderAutomation::Decision tie;
    tie.evaluated = true;
    tie.evaluatedAt = millis();
    tie.percent = 50;
    tie.winner = 0;
    tie.reason = "TARGET_CONTROL";
    for (unsigned n = 0; n < 2; ++n) {
      strcpy(tieConfig.rules[n].source, "test-sensor");
      tie.rules[n].input = {26, true, 0};
      tie.rules[n].normalPercent = 50;
      tie.rules[n].requestedPercent = 50;
    }
    testConditionTree();
    JsonDocument tieJson;
    founderAutomation::appendDecision(tieJson.to<JsonObject>(), tie, tieConfig);
    assert(tieJson["automation_status"]["rules"][1]["decision"].as<std::string>() == "SAME_DEMAND");
    {
      auto exclusive = tieConfig;
      exclusive.demandPolicy = founderAutomation::DemandPolicy::Exclusive;
      founderAutomation::State state;
      exclusive.rules[0].delaySeconds = exclusive.rules[1].delaySeconds = 0;
      auto conflict = founderAutomation::evaluate(exclusive, state, millis(), true,
          [](unsigned, const char*) { return founderAutomation::Reading{26, true, 0}; });
      JsonDocument diagnostic;
      founderAutomation::appendDecision(diagnostic.to<JsonObject>(), conflict, exclusive);
      auto status = diagnostic["automation_status"];
      assert(status["demand_policy"] == "exclusive" && status["reason"] == "NORMAL_CONFLICT");
      assert(status["winning_rule"] == -1 && status["demand_percent"] == 0);
      const auto ruleRows = status["rules"].as<JsonArray>();
      for (auto row : ruleRows) {
        assert(row["decision"] == "NORMAL_CONFLICT" && row["normal_demand_percent"].as<unsigned>() > 0);
        assert(!row["selected"].as<bool>());
      }
    }
    const auto truth = [&](const char* json) {
      JsonDocument expression;
      assert(!deserializeJson(expression, json));
      const char* value = founderAutomation::previewCondition(expression.as<JsonObjectConst>(), tieConfig, tie);
      return value ? std::string(value) : std::string();
    };
    tie.rules[1].input = {};
    assert(truth(R"({"op":"or","args":[{"op":"above_target","rule":0},{"op":"above_target","rule":1}]})") == "TRUE");
    assert(truth(R"({"op":"and","args":[{"op":"above_target","rule":0},{"op":"above_target","rule":1}]})") == "UNKNOWN");
    assert(truth(R"({"op":"not","args":[{"op":"above_target","rule":1}]})") == "UNKNOWN");
    assert(truth(R"({"op":"or","args":[{"op":"above_target","rule":0},{"op":"unknown"}]})").empty());
    assert(truth(R"({"op":"eq","rule":0,"value":26.00001})") == "TRUE");
    assert(truth(R"({"op":"gt","rule":0,"value":26.00001})") == "FALSE");
    assert(truth(R"({"op":"ge","rule":0,"value":26.00001})") == "TRUE");
    assert(truth(R"({"op":"lt","rule":0,"value":27})") == "TRUE");
    assert(truth(R"({"op":"le","rule":0,"value":25})") == "FALSE");
    assert(truth(R"({"op":"ne","rule":0,"value":25})") == "TRUE");
    assert(truth(R"({"op":"within","rule":0,"lower":26,"upper":30})") == "TRUE");
    assert(truth(R"({"op":"outside","rule":0,"lower":27,"upper":30})") == "TRUE");
    assert(truth(R"({"op":"within","rule":0,"lower":30,"upper":27})").empty());
    assert(truth(R"({"op":"outside","rule":1,"lower":20,"upper":30})") == "UNKNOWN");
    assert(truth(R"({"op":"is_valid","rule":0})") == "TRUE");
    assert(truth(R"({"op":"is_invalid","rule":1})") == "TRUE");
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1})") == "UNKNOWN");
    const auto previousTarget = tieConfig.rules[1].target;
    tieConfig.rules[1].target = 25;
    assert(truth(R"({"op":"eq","rule":0,"right_target_rule":1,"offset":1})") == "TRUE");
    assert(truth(R"({"op":"gt","rule":0,"right_target_rule":1,"right_rule":1})").empty());
    assert(truth(R"({"op":"gt","rule":0,"right_target_rule":1,"lookback_minutes":5})").empty());
    tieConfig.rules[1].target = 27;
    assert(truth(R"({"op":"gt","rule":0,"right_target_rule":1})") == "FALSE");
    tieConfig.rules[1].target = previousTarget;
    tieConfig.rules[1].signal = 1;
    assert(truth(R"({"op":"gt","rule":0,"right_target_rule":1})").empty());
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1})").empty());
    tieConfig.rules[1].signal = tieConfig.rules[0].signal;
    tie.rules[1].input = {25, true, 0};
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1})") == "TRUE");
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1,"value":25})").empty());
    assert(truth(R"({"op":"eq","rule":0,"right_rule":1,"offset":1})") == "TRUE");
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1,"offset":2})") == "FALSE");
    JsonDocument comparisonTree;
    assert(!deserializeJson(comparisonTree,
           R"({"op":"or","args":[{"op":"gt","rule":0,"right_rule":1,"offset":2},{"op":"within","rule":1,"lower":25,"upper":27}]})"));
    founderAutomation::Condition compiled, restored;
    assert(founderAutomation::parseCondition(comparisonTree.as<JsonObjectConst>(), tieConfig, compiled));
    JsonDocument roundtrip;
    founderAutomation::appendCondition(roundtrip.to<JsonObject>(), compiled);
    assert(founderAutomation::parseCondition(roundtrip.as<JsonObjectConst>(), tieConfig, restored));
    assert(restored.count == 3 && restored.nodes[0].end == 3);
    assert(restored.nodes[1].rightRule == 1 && restored.nodes[1].value == 2);
    assert(restored.nodes[2].rule == 1 && restored.nodes[2].value == 25 && restored.nodes[2].upper == 27);
    assert(founderAutomation::evaluateCondition(restored, tieConfig, tie) ==
           founderAutomation::evaluateCondition(compiled, tieConfig, tie));
    JsonDocument overnight;
    assert(!deserializeJson(overnight,R"({"op":"time_window","start_minute":1320,"end_minute":360})"));
    assert(founderAutomation::parseCondition(overnight.as<JsonObjectConst>(), tieConfig, compiled));
    using founderAutomation::ConditionResult;
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {1319, 4})==ConditionResult::False);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {1320, 4})==ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {0, 5})==ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {360, 5})==ConditionResult::False);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie)==ConditionResult::Unknown);
    // Friday, 13 November 2026, in the same local timezone as the production evaluator.
    tm friday{};
    friday.tm_year = 126;
    friday.tm_mon = 10;
    friday.tm_mday = 13;
    friday.tm_isdst = -1;
    const uint32_t midnight = mktime(&friday);
    auto checkCalendarPreview = [&](const char* expression, uint32_t now, uint32_t expected, const char* result) {
      JsonDocument expr, response;
      founderAutomation::Condition evaluated;
      assert(!deserializeJson(expr, expression));
      assert(founderAutomation::parseCondition(expr.as<JsonObjectConst>(), tieConfig, evaluated));
      const auto current = founderAutomation::evaluateCondition(evaluated, tieConfig, tie,
                                                                 founderAutomation::conditionTimeAt(now));
      founderAutomation::appendCalendarPreview(response.to<JsonObject>(), evaluated, tieConfig, tie, now, current);
      const auto timing = response["calendar_preview"];
      if (!now || !founderAutomation::conditionRequiresCalendar(evaluated)) {
        assert(timing.isUnbound());
      } else {
        assert(timing["inputs"] == "fixed" && timing["until_epoch_s"] == now + 86400);
        if (expected) assert(timing["next_epoch_s"] == expected && timing["result"] == result);
        else assert(!timing["next_epoch_s"].isUnbound() && timing["next_epoch_s"].isNull());
      }
    };
    const char* fridayNight = R"({"op":"time_window","start_minute":1320,"end_minute":360,"weekdays":16})";
    checkCalendarPreview(fridayNight, midnight + 21 * 3600 + 3599, midnight + 22 * 3600, "TRUE");
    checkCalendarPreview(fridayNight, midnight + 23 * 3600, midnight + 30 * 3600, "FALSE");
    checkCalendarPreview(fridayNight, midnight + 32 * 3600, 0, nullptr);
    checkCalendarPreview(fridayNight, 0, 0, nullptr);
    checkCalendarPreview(R"({"op":"date_range","start_date":20261114,"end_date":20261114})",
                         midnight + 86399, midnight + 86400, "TRUE");
    checkCalendarPreview(R"({"op":"is_valid","rule":0})", midnight, 0, nullptr);
    checkCalendarPreview(R"({"op":"or","args":[{"op":"is_valid","rule":0},{"op":"time_window","start_minute":0,"end_minute":360}]})",
                         midnight, 0, nullptr);
    roundtrip.clear();
    founderAutomation::appendCondition(roundtrip.to<JsonObject>(),compiled);
    assert(roundtrip["start_minute"].as<unsigned>()==1320 && roundtrip["end_minute"].as<unsigned>()==360);
    overnight["weekdays"] = 1U << 4;
    assert(founderAutomation::parseCondition(overnight.as<JsonObjectConst>(), tieConfig, compiled));
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {1320, 4}) == ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {0, 5}) == ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {1320, 5}) == ConditionResult::False);
    assert(founderAutomation::evaluateCondition(compiled, tieConfig, tie, {1320, -1}) == ConditionResult::Unknown);
    overnight["weekdays"] = 0;
    assert(!founderAutomation::parseCondition(overnight.as<JsonObjectConst>(), tieConfig, compiled));
    overnight.remove("weekdays");
    JsonDocument dateRange;
    assert(!deserializeJson(dateRange,R"({"op":"date_range","start_date":20280229,"end_date":20280301})"));
    assert(founderAutomation::parseCondition(dateRange.as<JsonObjectConst>(),tieConfig,compiled));
    assert(founderAutomation::evaluateCondition(compiled,tieConfig,tie,{0,0,20280228})==ConditionResult::False);
    assert(founderAutomation::evaluateCondition(compiled,tieConfig,tie,{0,0,20280229})==ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled,tieConfig,tie,{0,0,20280301})==ConditionResult::True);
    assert(founderAutomation::evaluateCondition(compiled,tieConfig,tie,{0,0,20280302})==ConditionResult::False);
    assert(founderAutomation::evaluateCondition(compiled,tieConfig,tie)==ConditionResult::Unknown);
    roundtrip.clear();
    founderAutomation::appendCondition(roundtrip.to<JsonObject>(),compiled);
    assert(roundtrip["start_date"].as<unsigned>()==20280229 && roundtrip["end_date"].as<unsigned>()==20280301);
    dateRange["start_date"]=20270229;
    assert(!founderAutomation::parseCondition(dateRange.as<JsonObjectConst>(),tieConfig,compiled));
    overnight["end_minute"]=1320;
    assert(!founderAutomation::parseCondition(overnight.as<JsonObjectConst>(),tieConfig,compiled));
    tie.rules[1].input.ageMs = 2000;
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1})") == "TRUE");
    tie.rules[1].input.ageMs++;
    assert(truth(R"({"op":"gt","rule":0,"right_rule":1})") == "UNKNOWN");
    tie.rules[1].input = tie.rules[0].input;
    tie.reason = "ABOVE_MAXIMUM";
    tieJson.clear();
    founderAutomation::appendDecision(tieJson.to<JsonObject>(), tie, tieConfig);
    assert(tieJson["automation_status"]["rules"][1]["decision"].as<std::string>() ==
           "LOWER_PRIORITY");
    auto diagnostic = statusJson();
    auto detail = diagnostic["fan_ports"][0]["automation_status"]["rules"][0];
    assert(detail["value"].as<float>() == 26 && detail["unit"].as<std::string>() == "C" &&
           detail["valid"].as<bool>());
    assert(detail["requested_percent"].as<unsigned>() == 50 && detail["selected"].as<bool>());
    assert(diagnostic["fan_ports"][0]["automation_status"]["execution_block"].as<std::string>() ==
           "NONE");
    assert(founderOutputs::applied(3) == 50);
    const auto checkPreview = [&](auto request, int expectedCode, bool http = false) {
      const String beforeStatus = founderApp::status();
      const auto beforeNvs = testNvs::data;
      const unsigned beforeDriverWrites = outputDriverWrites;
      unsigned nvsWrites = 0;
      testNvs::afterWrite = [&](const std::string&) { ++nvsWrites; };
      const int code = request();
      testNvs::afterWrite = {};
      assert(code == expectedCode);
      assert(outputDriverWrites == beforeDriverWrites);
      assert(nvsWrites == 0 && testNvs::data == beforeNvs);
      // Includes output duties, the equipment revision, the event ring and the timed run state.
      const String afterStatus = founderApp::status();
      if (http) {
        JsonDocument before, after;
        assert(!deserializeJson(before, beforeStatus) && !deserializeJson(after, afterStatus));
        before.remove("preview_http_timing");
        after.remove("preview_http_timing");
        assert(before.as<JsonObjectConst>() == after.as<JsonObjectConst>());
      } else {
        assert(afterStatus == beforeStatus.c_str());
      }
    };
    String preview;
    const auto checkSavedPreview = [&](unsigned slot, int expectedCode) {
      checkPreview([&] { return founderEquipment::previewAutomation(slot, preview); }, expectedCode);
    };
    founderWeb::begin();
    assert(testWeb::started);
    auto& previewServer = *testWeb::started;
    previewServer.requestHeaders["Content-Type"] = "application/json";
    const auto checkUnavailablePreview = [&](int method, const String& body, const char* error) {
      previewServer.arguments = {{"slot", "5"}};
      previewServer.setRequestBody(body);
      checkPreview([&] {
        testString::rejectConcat = [](const char* data, size_t size) {
          constexpr char Prefix[] = "{\"slot\":";
          return size >= sizeof(Prefix) - 1 && !memcmp(data, Prefix, sizeof(Prefix) - 1);
        };
        previewServer.request("/api/v1/automation/preview", method);
        testString::rejectConcat = nullptr;
        return previewServer.code;
      }, 503, true);
      assert(previewServer.body == error && previewServer.responseHeaders.at("Cache-Control") == "no-store");
    };
    checkSavedPreview(5, 200);
    checkUnavailablePreview(HTTP_GET, "", R"({"message":"Automation preview unavailable","error":"AUTOMATION_UNAVAILABLE"})");
    assert(previewServer.usedSendP);
    JsonDocument simulated;
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["simulation"].as<bool>() && simulated["slot"].as<unsigned>() == 5);
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 50);
    assert(simulated["automation_status"]["execution_block"].isNull());
    checkSavedPreview(0, 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["timed"].as<bool>());
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 100);
    checkSavedPreview(6, 404);
    JsonDocument draft, proposed;
    assert(!deserializeJson(proposed, cfg));
    const uint32_t revision = founderEquipment::localRevision();
    proposed["expected_revision"] = revision;
    proposed["fan_ports"][0]["automation"]["rules"][0]["target"] = 27;
    draft["slot"] = 5;
    draft["configuration"].set(proposed.as<JsonObject>());
    String draftBody;
    const auto checkDraftPreview = [&](int expectedCode) {
      checkPreview([&] { return founderEquipment::previewAutomationDraft(draftBody, preview); }, expectedCode);
    };
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    const String validDraft = draftBody;
    draftBody = R"({"slot":0,)";
    assert(draftBody.concat(validDraft.c_str() + 1));
    previewServer.setRequestBody(draftBody);
    checkPreview([&] {
      previewServer.request("/api/v1/automation/preview", HTTP_POST);
      return previewServer.code;
    }, 400, true);
    assert(previewServer.body == R"({"message":"Invalid preview draft","error":"AUTOMATION_VALIDATION"})");
    draftBody = validDraft;
    checkUnavailablePreview(HTTP_POST, draftBody, R"({"message":"Automation preview unavailable","error":"AUTOMATION_UNAVAILABLE"})");
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 0);
    assert(founderEquipment::localRevision() == revision);
    auto readings = draft["test_readings"].to<JsonArray>();
    readings.add(35);
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["has_test_readings"].as<bool>());
    assert(simulated["automation_status"]["rules"][0]["value"].as<float>() == 35);
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 100);
    const char* group = R"({"op":"and","args":[{"op":"above_target","rule":0},{"op":"not","args":[{"op":"below_target","rule":0}]}]})";
    JsonDocument expression;
    assert(!deserializeJson(expression, group));
    draft["condition"].set(expression.as<JsonObjectConst>());
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["condition"]["result"].as<std::string>() == "TRUE");
    assert(simulated["condition"]["gated_demand_percent"].as<unsigned>() == 100);
    const auto verdicts = simulated["condition"]["nodes"].as<JsonArrayConst>();
    assert(verdicts.size() == 4);
    assert(verdicts[0].as<std::string>() == "TRUE" && verdicts[3].as<std::string>() == "FALSE");
    const auto canonical = simulated["condition"]["expression"].as<JsonObjectConst>();
    assert(canonical["op"].as<std::string>() == "and");
    assert(canonical["args"][1]["args"][0]["op"].as<std::string>() == "below_target");
    draft["condition"].set(canonical);
    JsonDocument clockDraft = draft;
    const auto minuteNow = founderAutomation::conditionTimeAt(getEpochSeconds()).minute;
    assert(minuteNow >= 0);
    auto window = clockDraft["condition"].to<JsonObject>();
    window["op"] = "time_window";
    window["start_minute"] = (minuteNow + 1) % 1440;
    window["end_minute"] = (minuteNow + 2) % 1440;
    clockDraft["configuration"]["fan_ports"][0]["automation"]["condition"].set(window);
    draftBody = "";
    serializeJson(clockDraft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    const JsonObjectConst timings[] = {simulated["calendar_preview"].as<JsonObjectConst>(),
                                       simulated["condition"]["calendar_preview"].as<JsonObjectConst>()};
    for (const auto timing : timings) {
      assert(timing["next_epoch_s"] == getEpochSeconds() - getEpochSeconds() % 60 + 60);
      assert(timing["result"] == "TRUE" && timing["inputs"] == "fixed");
    }
    readings[0] = 20;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["condition"]["result"].as<std::string>() == "FALSE");
    const auto falseVerdicts = simulated["condition"]["nodes"].as<JsonArrayConst>();
    assert(falseVerdicts[1].as<std::string>() == "FALSE" && falseVerdicts[3].as<std::string>() == "TRUE");
    draft["condition"]["args"][0]["rule"] = 6;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(400);
    draft.remove("condition");
    readings[0] = "35";
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(400);
    draft.remove("test_readings");
    draft["replay_minutes"] = 5;
    draft["condition"].set(expression.as<JsonObjectConst>());
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    checkUnavailablePreview(HTTP_POST, draftBody, R"({"message":"History replay unavailable","error":"AUTOMATION_UNAVAILABLE"})");
    assert(!deserializeJson(simulated, preview.c_str()));
    const auto frames = simulated["history_replay"]["frames"].as<JsonArrayConst>();
    assert(frames.size() > 0 && simulated["history_replay"]["source_policy"].isUnbound());
    assert(frames[frames.size() - 1]["missing_mask"].as<unsigned>() == 0);
    assert(frames[frames.size() - 1]["demand_percent"].as<unsigned>() == 0);
    assert(frames[frames.size() - 1]["condition_result"].as<std::string>() == "FALSE");
    auto historicalRule = draft["configuration"]["fan_ports"][0]["automation"]["rules"][0];
    historicalRule["target"] = 20;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    const auto loadedFrames = simulated["history_replay"]["frames"].as<JsonArrayConst>();
    assert(loadedFrames[loadedFrames.size() - 1]["demand_percent"].as<unsigned>() == 100);
    assert(loadedFrames[loadedFrames.size() - 1]["condition_result"].as<std::string>() == "TRUE");
    assert(loadedFrames[loadedFrames.size() - 1]["gated_demand_percent"].as<unsigned>() == 100);
    historicalRule["source"] = "missing-sensor";
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    const auto missingFrames = simulated["history_replay"]["frames"].as<JsonArrayConst>();
    assert(missingFrames[missingFrames.size() - 1]["missing_mask"].as<unsigned>() == 1);
    assert(missingFrames[missingFrames.size() - 1]["condition_result"].as<std::string>() == "UNKNOWN");
    assert(missingFrames[missingFrames.size() - 1]["gated_demand_percent"].isNull());
    draft["replay_rule_priority"] = 1;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(400);
    historicalRule["source"] = "SHT4x@ch0/0x44";
    auto assigned = historicalRule["source_policy"].to<JsonObject>();
    assigned["signal"] = historicalRule["signal"];
    assigned["sources"].add("SHT4x@ch0/0x44");
    assigned["sources"].add("SHT4x@ch1/0x44");
    assigned["quorum"] = 1;
    assigned["max_spread"] = 5;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["history_replay"]["source_policy"]["priority"] == 1);
    assert(simulated["history_replay"]["frames"][0]["source_selection"].size() == 3);
    draft.remove("replay_minutes");
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(400);
    draft.remove("replay_rule_priority");
    draft["configuration"]["expected_revision"] = revision + 1;
    draftBody = "";
    serializeJson(draft, draftBody);
    checkDraftPreview(400);
    checkSavedPreview(5, 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 50);
    assert(founderOutputs::applied(3) == 50);
    if (loading) {
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    assert(founderOutputs::applied(1) == 100);
    assert(statusJson()["equipment"][0]["last_run"]["state"].as<std::string>() == "STARTED");
    if (!strcmp(argv[1], "--auto-save")) {
      saveNvs(argv[2]);
      return 0;
    }
    assert(!run(R"({"cmd":"set_device","id":"dev2","percent":90})"));
    signalRegistry_invalidate(SIGNAL_CLIMATE_HUMIDITY_PCT);
    unsigned sensorInterrupts = 0;
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == "founder-devices/plan-ledger") {
        ++sensorInterrupts;
        assert(founderOutputs::applied(1) == 0 && gpio[founder::OUTPUTS[1].pin] == LOW);
      }
    };
    founderApp::loop();
    assert(founderOutputs::applied(1) == 0 && sensorInterrupts == 1);
    assert(statusJson()["equipment"][0]["last_run"]["state"].as<std::string>() == "INTERRUPTED");
    founderApp::loop();
    testNvs::afterWrite = {};
    assert(sensorInterrupts == 1);
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
    founderApp::loop();
    assert(founderOutputs::applied(1) == 0);
    testEpoch += 61;
    minuteOfDay++;
    founderApp::loop();
    assert(founderOutputs::applied(1) == 0);
    assert(statusJson()["equipment"][0]["automation_status"]["execution_block"] == "PUMP_COOLDOWN");
    nowMs += 61000;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
    founderApp::loop();
    assert(founderOutputs::applied(1) == 100);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 35, "different-sensor");
    founderApp::loop();
    assert(manualFans[0] == 0);
    assert(statusJson()["fan_ports"][0]["automation_status"]["reason"].as<std::string>() ==
           "SENSOR_MISSING");
    assert(founderApp::setRest(true));
    founderApp::loop();
    assert(manualFans[0] == 0 && manualFans[1] == 0 && founderOutputs::applied(1) == 0);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 35, "test-sensor");
    const auto savedData = testNvs::data;
    auto paused = statusJson();
    assert(savedData == testNvs::data && manualFans[0] == 0);
    founderEquipment::recordEvents(founderClock::calendar());
    auto logged = statusJson();
    const auto logCount = logged["event_log"]["total"].as<unsigned>();
    for (unsigned n = 0; n < 1000; ++n) {
      founderEquipment::recordEvents(founderClock::calendar());
    }
    assert(savedData == testNvs::data && manualFans[0] == 0 &&
           statusJson()["event_log"]["total"].as<unsigned>() == logCount);
    assert(logged["event_log"]["volatile"].as<bool>() &&
           logged["event_log"]["capacity"].as<unsigned>() == 64);
    bool named = false;
    const auto loggedEvents = logged["event_log"]["events"].as<JsonArray>();
    for (JsonObject row : loggedEvents) {
      if (row["device"].as<std::string>() == "FAN1") {
        named = true;
      }
    }
    assert(named);
    auto pausedRule = paused["fan_ports"][0]["automation_status"]["rules"][0];
    assert(pausedRule["value"].as<float>() == 35 && pausedRule["requested_percent"].isNull());
    assert(pausedRule["decision"].as<std::string>() == "REST" &&
           pausedRule["observed_limit"].as<std::string>() == "ABOVE_MAXIMUM");
    JsonDocument bad;
    assert(!deserializeJson(bad, cfg));
    bad["equipment"][0]["automation"]["fallback_percent"] = 100;
    String request;
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    assert(!deserializeJson(bad, cfg));
    bad["fan_ports"][0]["automation"]["rules"][0]["maximum"] = 20;
    request = "";
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    assert(!deserializeJson(bad, cfg));
    bad["equipment"][0]["automation"]["rules"][0]["signal"] = "unknown";
    request = "";
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    testNvs::failKey = "founder-devices/configuration";
    assert(!run(cfg));
    testNvs::failKey = "";
    assert(statusJson()["fan_ports"][0]["fan_role"].as<std::string>() == "exhaust");
    assert(run(cfg));
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"Bench fan","mode":"manual"},{"enabled":false,"name":"Unused","mode":"manual"}]})"));
    founderDevices::signalCatalog = R"("devices":[
       {"source":"SHT4x@ch0/0x44","signals":[{"id":"climate.temperature_c","quality":"OK"}]}])";
    JsonDocument import;
    assert(!deserializeJson(import, R"({
       "profile":{"format":"grova-application-profile","schema_version":1,
         "id":"test-fan","version":"1.0.0",
         "name":"Test fan","description":"Test ventilation rule.","category":"example",
         "author":"GROVA","license":"GPL-3.0-only",
         "safety_notes":["Check the configured fallback."],
         "sensor_roles":{"air":{"label":"Air","quantity":"climate.temperature_c","required":true}},
         "device_roles":{"fan":{"label":"Fan","capability":"variable","required":true}},
         "automation":{"fan":{"fallback_percent":0,"rules":[{"sensor_role":"air","direction":"lower",
           "target":25,"band":5,"hysteresis":0.5,"delay_s":0}]}}},
       "sensor_bindings":{"air":"SHT4x@ch0/0x44"},"device_bindings":{"fan":5}})"));
    const uint32_t importRevision = founderEquipment::localRevision();
    import["expected_revision"] = importRevision;
    request = "";
    serializeJson(import, request);
    assert(founderProfile::previewImport(request, preview) == 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    const auto plannedRule = simulated["configuration"]["fan_ports"][0]["automation"]["rules"][0];
    assert(plannedRule["signal"].as<std::string>() == "climate.temperature_c");
    assert(plannedRule["source"].as<std::string>() == "SHT4x@ch0/0x44");
    assert(simulated["configuration"]["start_plans"].as<bool>() == false);
    assert(restMode_isEnabled() && founderEquipment::localRevision() == importRevision);
    assert(statusJson()["fan_ports"][0]["mode"].as<std::string>() == "manual");

    {
      const auto originalStore = testNvs::data;
      auto& inputs = founderMqttInputs::bank();
      JsonDocument definitions;
      assert(!deserializeJson(definitions, R"([{"id":"room","signal":"climate.temperature_c"},
                                             {"id":"humid","signal":"climate.humidity_pct"}])"));
      assert(inputs.parse(definitions.as<JsonVariantConst>()));
      String package;
      serializeJson(import["profile"], package);
      const auto checkQuality = [&](const char* quality) {
        String body;
        JsonDocument response;
        assert(founderProfile::previewBindings(package, body) == 200 && !deserializeJson(response, body));
        unsigned found = 0;
        const auto candidates = response["sensor_roles"]["air"]["candidates"].as<JsonArrayConst>();
        for (JsonObjectConst candidate : candidates) {
          assert(candidate["source"] != "mqtt/humid");
          if (candidate["source"] == "mqtt/room") {
            assert(candidate["quality"] == quality);
            ++found;
          }
        }
        assert(found == 1);
      };
      checkQuality("MISSING");
      constexpr char measurement[] = R"({"v":1,"epoch_s":100,"unit":"C","value":0})";
      assert(inputs.accept(0, measurement, sizeof(measurement) - 1, 100, nowMs));
      checkQuality("OK");
      JsonDocument selected = import;
      selected["sensor_bindings"]["air"] = "mqtt/room";
      String selectedBody;
      serializeJson(selected, selectedBody);
      String draft;
      assert(founderProfile::previewImport(selectedBody, draft) == 200);
      JsonDocument result;
      assert(!deserializeJson(result, draft));
      assert(result["configuration"]["fan_ports"][0]["automation"]["rules"][0]["source"] == "mqtt/room");
      const auto savedNow = nowMs;
      nowMs += founderAutomation::InputMaxAgeMs;
      checkQuality("STALE");
      nowMs = savedNow;
      inputs = {};
      assert(founderProfile::previewImport(selectedBody, draft) == 400);
      assert(testNvs::data == originalStore && restMode_isEnabled());
    }

    String beforeImport;
    assert(founderEquipment::backup(beforeImport));
    auto portable = import["profile"].as<JsonObject>();
    auto optionalDevice = portable["device_roles"]["water"].to<JsonObject>();
    optionalDevice["label"] = "Water";
    optionalDevice["capability"] = "timed_pulse";
    optionalDevice["required"] = false;
    auto optionalSensor = portable["sensor_roles"]["moisture"].to<JsonObject>();
    optionalSensor["label"] = "Moisture";
    optionalSensor["quantity"] = "climate.humidity_pct";
    optionalSensor["required"] = false;
    auto optional = portable["automation"]["water"].to<JsonObject>();
    optional.set(portable["automation"]["fan"].as<JsonObjectConst>());
    auto rule = optional["rules"][0].as<JsonObject>();
    rule["sensor_role"] = "moisture";
    optional["pulse_ms"] = 1;
    optional["cooldown_s"] = 60;
    const auto previewProfile = [&] {
      request = "";
      serializeJson(import, request);
      return founderProfile::previewImport(request, preview);
    };
    const auto checkProfilePreviews = [&](int expected, const char* identifier = "PROFILE_VALIDATION") {
      String package;
      serializeJson(portable, package);
      assert(founderProfile::previewBindings(package, bindings) == expected);
      assert(previewProfile() == expected);
      if (expected == 400) {
        JsonDocument bindingError;
        assert(!deserializeJson(bindingError, bindings.c_str()) && bindingError["error"] == identifier);
        assert(!deserializeJson(simulated, preview.c_str()));
        assert(simulated["error"] == identifier);
        assert(simulated["configuration"].isUnbound());
      }
    };
    {
      const auto singleSensorCatalog = founderDevices::signalCatalog;
      JsonDocument fixtures;
      auto fullCatalog = fixtures.to<JsonArray>();
      for (unsigned channel = 0; channel < 8; ++channel) {
        for (const auto& [type, address] : std::initializer_list<std::pair<const char*, const char*>>{
                 {"SHT4x", "0x44"}, {"SHT4x", "0x45"}, {"AHT20", "0x38"},
                 {"BME280", "0x76"}, {"BME280", "0x77"}, {"SCD41", "0x62"}}) {
          auto device = fullCatalog.add<JsonObject>();
          device["source"] = std::string(type) + "@ch" + std::to_string(channel) + "/" + address;
          auto signal = device["signals"].to<JsonArray>().add<JsonObject>();
          signal["id"] = "climate.temperature_c";
          signal["quality"] = "OK";
        }
      }
      String catalogBody;
      serializeJson(fixtures, catalogBody);
      const auto catalog = std::string("\"devices\":") + catalogBody.c_str();
      founderDevices::signalCatalog = catalog.c_str();

      checkProfilePreviews(200);
      JsonDocument catalogResponse;
      assert(!deserializeJson(catalogResponse, bindings));
      const auto candidates = catalogResponse["sensor_roles"]["air"]["candidates"].as<JsonArrayConst>();
      assert(candidates.size() == 48);
      assert(candidates[0]["source"] == "SHT4x@ch0/0x44");
      assert(candidates[47]["source"] == "SCD41@ch7/0x62");
      assert(bindings.length() <= 12 * 1024);

      JsonDocument manyRoles = import;
      auto roleProfile = manyRoles["profile"].as<JsonObject>();
      for (unsigned n = 0; n < 14; ++n) {
        auto extra = roleProfile["sensor_roles"][std::string("extra_") + std::to_string(n)].to<JsonObject>();
        extra["label"] = "Additional temperature";
        extra["quantity"] = "climate.temperature_c";
        extra["required"] = false;
      }
      String largeCandidateProfile, largeCandidateImport;
      serializeJson(roleProfile, largeCandidateProfile);
      serializeJson(manyRoles, largeCandidateImport);
      assert(founderProfile::previewBindings(largeCandidateProfile, bindings) == 503);
      assert(!deserializeJson(catalogResponse, bindings));
      assert(catalogResponse["sensor_roles"].isUnbound());
      assert(founderProfile::previewImport(largeCandidateImport, preview) == 503);
      assert(!deserializeJson(catalogResponse, preview));
      assert(catalogResponse["configuration"].isUnbound());
      founderDevices::signalCatalog = singleSensorCatalog;
    }
    String encodedProfile;
    serializeJson(portable, encodedProfile);
    assert(previewProfile() == 200);
    const std::string importBody = request.c_str();
    {
      founderWeb::begin();
      assert(testWeb::started);
      auto& server = *testWeb::started;
      server.requestHeaders["Content-Type"] = "application/json";
      const auto stored = testNvs::data;
      const auto check = [&](const char* path, const String& input, const char* error) {
        server.setRequestBody(input);
        server.request(path, HTTP_POST);
        JsonDocument complete;
        assert(server.code == 200 && !deserializeJson(complete, server.body));
        const String expected = server.body;
        for (const size_t limit : {expected.length() - 1, size_t(0)}) {
          testString::appendLimit = limit;
          server.request(path, HTTP_POST);
          testString::appendLimit = testString::NoLimit;
          assert(server.code == 503 && server.body == error);
          if (!limit) assert(server.usedSendP);
          assert(server.responseHeaders.at("Cache-Control") == "no-store");
        }
        server.request(path, HTTP_POST);
        assert(server.code == 200 && server.body == expected.c_str());
      };
      check("/api/v1/profiles/bindings/preview", encodedProfile,
            R"({"message":"Profile binding preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})");
      check("/api/v1/profiles/import/preview", request,
            R"({"message":"Profile preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})");
      assert(testNvs::data == stored && founderEquipment::localRevision() == importRevision);
      std::cout << "Profile preview writes: 503 for incomplete success and unavailable error bodies\n";
    }
    for (const char* trailing : {"{}", "false", "garbage", "\v", " \t\r\n{}"}) {
      const auto invalidProfile = std::string(encodedProfile.c_str()) + trailing;
      const auto invalidImport = importBody + trailing;
      assert(founderProfile::previewBindings(invalidProfile.c_str(), bindings) == 400);
      assert(founderProfile::previewImport(invalidImport.c_str(), preview) == 400);
      assert(!deserializeJson(simulated, preview.c_str()));
      assert(simulated["configuration"].isUnbound());
    }
    const auto spacedProfile = std::string(encodedProfile.c_str()) + " \t\r\n";
    const auto spacedImport = importBody + " \t\r\n";
    assert(founderProfile::previewBindings(spacedProfile.c_str(), bindings) == 200);
    assert(founderProfile::previewImport(spacedImport.c_str(), preview) == 200);
    const auto duplicateId = std::string(R"({"\u0069d":"shadowed",)") + (encodedProfile.c_str() + 1);
    assert(founderProfile::previewBindings(duplicateId.c_str(), bindings) == 400);
    auto duplicateRule = std::string(encodedProfile.c_str());
    const auto targetPosition = duplicateRule.find("\"target\":25");
    assert(targetPosition != std::string::npos);
    duplicateRule.insert(targetPosition, "\"target\":20,");
    assert(founderProfile::previewBindings(duplicateRule.c_str(), bindings) == 400);
    const auto duplicateWrapper = std::string(R"({"sensor_bindings":{},)") + importBody.substr(1);
    assert(founderProfile::previewImport(duplicateWrapper.c_str(), preview) == 400);
    auto nestedDuplicate = importBody;
    const auto profilePosition = nestedDuplicate.find(encodedProfile.c_str());
    assert(profilePosition != std::string::npos);
    nestedDuplicate.replace(profilePosition, encodedProfile.length(), duplicateRule);
    assert(founderProfile::previewImport(nestedDuplicate.c_str(), preview) == 400);
    const auto verbatimRequest = [](const std::string& bytes) {
      String body;
      body.reserve(bytes.size());
      for (const char byte : bytes) body += byte;
      return body;
    };
    const auto checkEncodedProfile = [&](const std::string& rawProfile, int expected) {
      auto rawImport = importBody;
      rawImport.replace(profilePosition, encodedProfile.length(), rawProfile);
      assert(founderProfile::previewBindings(verbatimRequest(rawProfile), bindings) == expected);
      assert(founderProfile::previewImport(verbatimRequest(rawImport), preview) == expected);
      if (expected == 400) {
        assert(!deserializeJson(simulated, preview.c_str()));
        assert(simulated["configuration"].isUnbound());
      }
    };
    for (const auto& [token, replacement] : std::initializer_list<std::pair<std::string, const char*>>{
             {"\"id\"", "'id'"}, {"\"id\"", "id "}, {"\"test-fan\"", "'test-fan'"}}) {
      std::string nonJsonProfile = encodedProfile.c_str();
      const auto position = nonJsonProfile.find(token);
      assert(position != std::string::npos);
      nonJsonProfile.replace(position, token.size(), replacement);
      checkEncodedProfile(nonJsonProfile, 400);
    }
    auto nonJsonWrapper = importBody;
    const auto wrapperKey = nonJsonWrapper.find("\"device_bindings\"");
    assert(wrapperKey != std::string::npos);
    nonJsonWrapper.replace(wrapperKey, sizeof("\"device_bindings\"") - 1, "device_bindings");
    assert(founderProfile::previewImport(nonJsonWrapper.c_str(), preview) == 400);
    std::string spacedKeyProfile = encodedProfile.c_str();
    const auto idSeparator = spacedKeyProfile.find("\"id\":");
    assert(idSeparator != std::string::npos);
    spacedKeyProfile.insert(idSeparator + sizeof("\"id\"") - 1, " \t\r\n");
    checkEncodedProfile(spacedKeyProfile, 200);
    const std::string descriptionProfile = encodedProfile.c_str();
    const auto descriptionStart = descriptionProfile.find("\"Test ventilation rule.\"");
    assert(descriptionStart != std::string::npos);
    for (const char* invalid : {"\x80", "\xC0\xAF", "\xE0\x9F\x80", "\xED\xA0\x80",
                                "\xF0\x8F\xBF\xBF", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xE2\x82"}) {
      auto invalidUtf8 = descriptionProfile;
      invalidUtf8.insert(descriptionStart + 1, invalid);
      checkEncodedProfile(invalidUtf8, 400);
      JsonDocument bindingError;
      assert(!deserializeJson(bindingError, bindings));
      assert(bindingError["message"] == "Invalid portable profile role declarations");
      assert(simulated["message"] == "Invalid profile import request");
    }
    auto validUtf8 = descriptionProfile;
    validUtf8.insert(descriptionStart + 1, "\xC2\x80\xDF\xBF\xE0\xA0\x80\xED\x9F\xBF"
                                          "\xEE\x80\x80\xF0\x90\x80\x80\xF4\x8F\xBF\xBF");
    checkEncodedProfile(validUtf8, 200);
    constexpr char Hex[] = "0123456789abcdef";
    for (unsigned code = 0; code < 0x20; ++code) {
      auto rawControl = descriptionProfile;
      rawControl.insert(descriptionStart + 1, 1, static_cast<char>(code));
      checkEncodedProfile(rawControl, 400);
      auto escapedControl = descriptionProfile;
      const char escape[] = {'\\', 'u', '0', '0', Hex[code >> 4], Hex[code & 15]};
      escapedControl.insert(descriptionStart + 1, escape, sizeof(escape));
      checkEncodedProfile(escapedControl, 200);
    }
    auto escapedControls = descriptionProfile;
    escapedControls.insert(descriptionStart + 1, R"(\b\f\n\r\t)");
    checkEncodedProfile(escapedControls, 200);
    for (const char* invalid : {R"(\uD800)", R"(\uDFFF)", R"(\uD800\u0041)",
                                R"(\uD800\uDBFF)", R"(\uD800\\uDC00)", R"(\u12x4)", R"(\')"}) {
      auto invalidEscape = descriptionProfile;
      invalidEscape.insert(descriptionStart + 1, invalid);
      checkEncodedProfile(invalidEscape, 400);
    }
    auto validEscapes = descriptionProfile;
    validEscapes.insert(descriptionStart + 1, R"(\uD83C\uDF31\ud800\udc00\uDBFF\uDFFF\u0041\/\\uD800)");
    checkEncodedProfile(validEscapes, 200);
    const auto targetNumber = targetPosition + sizeof("\"target\":") - 1;
    for (const char* invalid : {"+25", "025", "-025", ".5", "25.", "25e", "25e+", "25e-", "2+5"}) {
      std::string numberProfile = encodedProfile.c_str();
      numberProfile.replace(targetNumber, 2, invalid);
      checkEncodedProfile(numberProfile, 400);
    }
    for (const char* valid : {"0", "-0", "-2.5", "25.0", "2.5e1", "2.5E+01", "25e-0", "25 \t\r\n"}) {
      std::string numberProfile = encodedProfile.c_str();
      numberProfile.replace(targetNumber, 2, valid);
      checkEncodedProfile(numberProfile, 200);
    }
    std::string decimalIntegers = encodedProfile.c_str();
    for (const auto& [token, replacement] : std::initializer_list<std::pair<std::string, const char*>>{
             {"\"schema_version\":1", "\"schema_version\":1e0"},
             {"\"fallback_percent\":0", "\"fallback_percent\":1e1"},
             {"\"delay_s\":0", "\"delay_s\":2.0"},
             {"\"pulse_ms\":1", "\"pulse_ms\":1.0"},
             {"\"cooldown_s\":60", "\"cooldown_s\":6e1"}}) {
      const auto index = decimalIntegers.find(token);
      assert(index != std::string::npos);
      decimalIntegers.replace(index, token.size(), replacement);
    }
    checkEncodedProfile(decimalIntegers, 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    const auto translatedFan = simulated["configuration"]["fan_ports"][0]["automation"];
    assert(translatedFan["fallback_percent"].is<unsigned>() && translatedFan["fallback_percent"] == 10);
    assert(translatedFan["rules"][0]["delay_s"].is<unsigned>() && translatedFan["rules"][0]["delay_s"] == 2);
    for (const auto& [token, replacement] : std::initializer_list<std::pair<std::string, const char*>>{
             {"\"schema_version\":1e0", "\"schema_version\":1.1"},
             {"\"fallback_percent\":1e1", "\"fallback_percent\":10.5"},
             {"\"delay_s\":2.0", "\"delay_s\":true"},
             {"\"pulse_ms\":1.0", "\"pulse_ms\":1.5"},
             {"\"cooldown_s\":6e1", "\"cooldown_s\":60.25"}}) {
      auto invalid = decimalIntegers;
      const auto index = invalid.find(token);
      assert(index != std::string::npos);
      invalid.replace(index, token.size(), replacement);
      checkEncodedProfile(invalid, 400);
    }
    portable["description"] = "Keep \"fan's notes: one\" in the path C:\\profiles.";
    checkProfilePreviews(200);
    portable["description"] = "Test ventilation rule.";
    std::string sizedProfile = encodedProfile.c_str();
    sizedProfile.resize(12 * 1024, ' ');
    assert(founderProfile::previewBindings(sizedProfile.c_str(), bindings) == 200);
    sizedProfile.push_back(' ');
    assert(founderProfile::previewBindings(sizedProfile.c_str(), bindings) == 413);
    assert(!deserializeJson(simulated, bindings.c_str()) && simulated["error"] == "REQUEST_BODY_TOO_LARGE");
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char backup[] = "{\"format\":\"grova-core-equipment\"";
      return size >= sizeof(backup) - 1 && !memcmp(data, backup, sizeof(backup) - 1);
    };
    assert(previewProfile() == 200);
    testString::rejectConcat = nullptr;
    std::string sizedRequest = request.c_str();
    sizedRequest.resize(14 * 1024, ' ');
    assert(founderProfile::previewImport(sizedRequest.c_str(), preview) == 200);
    sizedRequest.push_back(' ');
    assert(founderProfile::previewImport(sizedRequest.c_str(), preview) == 413);
    import["start_plans"] = true;
    assert(previewProfile() == 400);
    import.remove("start_plans");
    auto deepTarget = rule["target"].to<JsonArray>();
    deepTarget.add(25);
    checkProfilePreviews(400);
    rule["target"] = 25;

    portable.remove("id");
    checkProfilePreviews(400);
    for (const char* invalid : {"", "1fan", "Fan", "test_fan", "test fan"}) {
      portable["id"] = invalid;
      checkProfilePreviews(400);
    }
    portable["id"] = std::string(49, 'a');
    checkProfilePreviews(400);
    portable["id"] = std::string("fan\0hidden", 10);
    checkProfilePreviews(400);
    portable["id"] = std::string(48, 'a');
    checkProfilePreviews(200);
    portable["id"] = "test-fan";
    portable.remove("version");
    checkProfilePreviews(400);
    portable["version"] = 1;
    checkProfilePreviews(400);
    for (const char* invalid : {"", "1.2", "1..2", "1.2.3.4", "1.2.3-", "1.2.3+meta", "v1.2.3"}) {
      portable["version"] = invalid;
      checkProfilePreviews(400);
    }
    portable["version"] = std::string("1.2.3-") + std::string(35, 'a');
    checkProfilePreviews(400);
    portable["version"] = std::string("1.2.3-") + std::string(34, 'a');
    checkProfilePreviews(200);
    portable["version"] = "01.02.003-rc.A-1";
    checkProfilePreviews(200);
    portable["version"] = "1.0.0";

    for (const auto& field : std::initializer_list<std::pair<const char*, size_t>>{
             {"name", 80}, {"description", 1000}, {"category", 48},
             {"author", 100}, {"license", 40}}) {
      const auto original = portable[field.first].as<std::string>();
      portable.remove(field.first);
      checkProfilePreviews(400);
      portable[field.first].set(nullptr);
      checkProfilePreviews(400);
      portable[field.first] = "";
      checkProfilePreviews(400);
      portable[field.first] = std::string(field.second + 1, 'a');
      checkProfilePreviews(400);
      portable[field.first] = std::string(field.second, 'a');
      checkProfilePreviews(200);
      portable[field.first] = original;
    }
    portable["name"] = std::string("\xFC", 1);
    checkProfilePreviews(400);
    portable["name"] = "Test fan";
    portable["minimum_firmware_version"].set(nullptr);
    checkProfilePreviews(400);
    portable["minimum_firmware_version"] = "";
    checkProfilePreviews(400);
    portable["minimum_firmware_version"] = std::string(65, 'a');
    checkProfilePreviews(400);
    portable["minimum_firmware_version"] = std::string(64, 'a');
    checkProfilePreviews(400, "PROFILE_FIRMWARE");
    assert(std::string(bindings.c_str()).find("Profile firmware requirement could not be verified") != std::string::npos);
    portable["minimum_firmware_version"] = GROVA_FIRMWARE_VERSION;
    checkProfilePreviews(200);
    portable.remove("minimum_firmware_version");
    checkProfilePreviews(200);

    portable["unrecognized_field"] = true;
    checkProfilePreviews(400);
    portable.remove("unrecognized_field");
    JsonDocument savedAutomation;
    savedAutomation.set(portable["automation"].as<JsonObjectConst>());
    portable.remove("automation");
    checkProfilePreviews(400);
    portable["automation"].to<JsonArray>();
    checkProfilePreviews(400);
    portable["automation"].set(savedAutomation.as<JsonObjectConst>());
    optional = portable["automation"]["water"].as<JsonObject>();
    rule = optional["rules"][0].as<JsonObject>();

    optionalSensor["label"] = std::string(81, 'a');
    checkProfilePreviews(400);
    optionalSensor["label"] = std::string(80, 'a');
    checkProfilePreviews(200);
    optionalSensor["label"] = "Moisture";
    optionalSensor["quantity"] = std::string("climate.humidity_pct\0tail", 25);
    checkProfilePreviews(400);
    optionalSensor["quantity"] = "climate.humidity_pct";
    optionalDevice["capability"] = std::string("timed_pulse\0tail", 16);
    checkProfilePreviews(400);
    optionalDevice["capability"] = "timed_pulse";
    auto extraRoles = portable["device_roles"].as<JsonObject>();
    extraRoles[std::string("alias\0hidden", 12)].set(extraRoles["water"].as<JsonObjectConst>());
    checkProfilePreviews(400);
    extraRoles.remove(std::string("alias\0hidden", 12));
    checkProfilePreviews(200);

    portable.remove("safety_notes");
    checkProfilePreviews(400);
    portable["safety_notes"] = "Check the configured fallback.";
    checkProfilePreviews(400);
    auto safetyNotes = portable["safety_notes"].to<JsonArray>();
    checkProfilePreviews(400);
    safetyNotes.add(1);
    checkProfilePreviews(400);
    safetyNotes[0] = "";
    checkProfilePreviews(400);
    safetyNotes[0] = std::string("\xED\xA0\x80", 3);  // UTF-8 encoding of a surrogate
    checkProfilePreviews(400);
    std::string longNote;
    for (unsigned i = 0; i < 400; ++i) longNote += "\xF0\x9F\x8C\xB1";
    safetyNotes[0] = longNote;
    for (unsigned i = 1; i < 8; ++i) safetyNotes.add("Check the configured fallback.");
    checkProfilePreviews(200);
    for (unsigned i = 1; i < 8; ++i) safetyNotes[i] = longNote;
    checkProfilePreviews(413);
    assert(request.length() <= 14 * 1024);
    for (unsigned i = 1; i < 8; ++i) safetyNotes[i] = "Check the configured fallback.";
    safetyNotes.add("One note too many.");
    checkProfilePreviews(400);
    safetyNotes.remove(8);
    safetyNotes[0] = longNote + "a";
    checkProfilePreviews(400);
    safetyNotes[0] = std::string(401, 'a');
    checkProfilePreviews(400);
    safetyNotes[0] = "Check the configured fallback.";

    assert(previewProfile() == 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["changes"].size() == 1);
    assert(simulated["changes"][0]["role"] == "fan");
    optional["pulse_ms"] = 10000;
    optional["cooldown_s"] = 86400;
    assert(previewProfile() == 200);

    const auto rejectFields = [&](JsonObject object,
                                  std::initializer_list<std::pair<const char*, const char*>> fields) {
      for (const auto& field : fields) {
        JsonDocument saved, invalid;
        saved.set(object[field.first].as<JsonVariantConst>());
        assert(!deserializeJson(invalid, field.second));
        object[field.first].set(invalid.as<JsonVariantConst>());
        checkProfilePreviews(400);
        if (saved.isNull()) object.remove(field.first);
        else object[field.first].set(saved.as<JsonVariantConst>());
      }
    };
    rejectFields(optional, {
        {"fallback_percent", "101"}, {"fallback_percent", "100"},
        {"demand_policy", "\"unexpected\""}, {"demand_policy", "null"},
        {"pulse_ms", "0"}, {"pulse_ms", "10001"}, {"pulse_ms", "null"},
        {"cooldown_s", "59"}, {"cooldown_s", "86401"}, {"cooldown_s", "null"},
    });
    rejectFields(rule, {
        {"sensor_role", "\"unknown\""}, {"direction", "\"hold\""},
        {"target", "1000001"}, {"target", "-1000001"}, {"target", "\"25\""},
        {"band", "0"}, {"band", "1000001"}, {"hysteresis", "-1"}, {"hysteresis", "6"},
        {"delay_s", "301"},
    });
    optionalDevice["capability"] = "variable";
    assert(previewProfile() == 400);
    optional.remove("pulse_ms");
    optional.remove("cooldown_s");
    assert(previewProfile() == 200);
    rejectFields(optional, {{"pulse_ms", "null"}, {"cooldown_s", "60"}});
    optionalDevice["capability"] = "switch";
    rejectFields(optional, {{"fallback_percent", "50"}});
    optional["fallback_percent"] = 100;
    assert(previewProfile() == 200);
    auto fanRule = portable["automation"]["fan"]["rules"][0].as<JsonObject>();
    fanRule["sensor_role"] = "moisture";
    String package;
    serializeJson(portable, package);
    assert(founderProfile::previewBindings(package, bindings) == 200);
    assert(previewProfile() == 400);
    fanRule["sensor_role"] = "air";
    String afterImport;
    assert(founderEquipment::backup(afterImport));
    assert(afterImport == beforeImport.c_str());
    assert(restMode_isEnabled() && founderEquipment::localRevision() == importRevision);
    assert(statusJson()["fan_ports"][0]["mode"].as<std::string>() == "manual");

    import["expected_revision"] = importRevision + 1;
    request = "";
    serializeJson(import, request);
    assert(founderProfile::previewImport(request, preview) == 409);
    assert(!deserializeJson(simulated, preview.c_str()) && simulated["error"] == "EQUIPMENT_REVISION");
    import["expected_revision"] = importRevision;
    assert(previewProfile() == 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    auto pausedSave = simulated["configuration"].as<JsonObject>();
    pausedSave["cmd"] = "configure_equipment";
    pausedSave["pause_before_save"] = true;
    const auto submitPausedSave = [&] {
      String packet;
      serializeJson(pausedSave, packet);
      return run(packet.c_str());
    };

    assert(founderApp::setRest(false));
    assert(founderEquipment::setLocalLevel(5, 37));
    founderApp::loop();
    assert(manualFans[0] == 37);
    pausedSave["start_plans"] = true;
    assert(!submitPausedSave());
    assert(!restMode_isEnabled() && manualFans[0] == 37);
    pausedSave["start_plans"] = false;

    const auto configBeforeSave = testNvs::data.at("founder-devices/configuration");
    const auto storageBeforeRejectedSave = testNvs::data;
    const auto expectRejectedRevision = [&] {
      assert(!submitPausedSave());
      assert(!restMode_isEnabled() && manualFans[0] == 37);
      assert(founderEquipment::localRevision() == importRevision);
      assert(testNvs::data == storageBeforeRejectedSave);
    };
    pausedSave.remove("expected_revision");
    expectRejectedRevision();
    pausedSave["expected_revision"].set(nullptr);
    expectRejectedRevision();
    pausedSave["expected_revision"] = true;
    expectRejectedRevision();
    pausedSave["expected_revision"] = importRevision + 1;
    expectRejectedRevision();
    pausedSave["expected_revision"] = importRevision;

    testNvs::failKey = "founder-devices/configuration";
    assert(!submitPausedSave());
    testNvs::failKey = "";
    assert(restMode_isEnabled() && manualFans[0] == 0);
    assert(founderEquipment::localRevision() == importRevision);
    assert(testNvs::data.at("founder-devices/configuration") == configBeforeSave);
    assert(statusJson()["fan_ports"][0]["mode"] == "manual");

    assert(submitPausedSave());
    assert(founderEquipment::localRevision() == importRevision + 1);
    founderApp::loop();
    assert(restMode_isEnabled() && manualFans[0] == 0);
    assert(statusJson()["fan_ports"][0]["mode"] == "automatic");
    {
      String installed;
      assert(founderEquipment::backup(installed));
      JsonDocument backup, targetExpression, evidence;
      assert(!deserializeJson(backup, installed));
      auto deployed = backup["configuration"]["fan_ports"][0]["automation"];
      founderAutomation::Config installedRules;
      String error;
      assert(founderAutomation::parse(deployed, installedRules, true, false, 0, error, true));
      assert(installedRules.count && installedRules.rules[0].target == 25);
      assert(!deserializeJson(targetExpression, R"({"op":"eq","rule":0,"right_target_rule":0,"offset":2})"));
      assert(founderAutomation::parseCondition(targetExpression.as<JsonObjectConst>(), installedRules, installedRules.condition));
      founderAutomation::Decision decision{};
      decision.rules[0].input = {27, true, 0};
      founderAutomation::ConditionTrace trace;
      trace.evidenceOwner = evidence.to<JsonObject>();
      founderAutomation::applyConfiguredCondition(installedRules, decision, {}, &trace);
      assert(decision.conditionResult == founderAutomation::ConditionResult::True);
      auto row = evidence["target_operands"][0].as<JsonObjectConst>();
      assert(row["target"] == 25 && row["offset"] == 2 && row["comparison_value"] == 27);
    }
    assert(!submitPausedSave());  // The successful save consumed the reviewed revision.
    assert(founderEquipment::localRevision() == importRevision + 1);

    JsonDocument restoreProfileBackup;
    restoreProfileBackup["cmd"] = "restore_equipment";
    restoreProfileBackup["expected_revision"] = importRevision + 1;
    JsonDocument originalEquipment;
    assert(!deserializeJson(originalEquipment, beforeImport.c_str()));
    restoreProfileBackup["backup"].set(originalEquipment.as<JsonObjectConst>());
    request = "";
    serializeJson(restoreProfileBackup, request);
    assert(run(request.c_str()));
    assert(founderEquipment::localRevision() == importRevision + 2);
    assert(restMode_isEnabled() && manualFans[0] == 0);
    String restoredEquipment;
    assert(founderEquipment::backup(restoredEquipment));
    assert(!deserializeJson(simulated, restoredEquipment.c_str()));
    simulated["configuration"].as<JsonObject>().remove("revision");
    originalEquipment["configuration"].as<JsonObject>().remove("revision");
    assert(simulated["configuration"].as<JsonObjectConst>() ==
           originalEquipment["configuration"].as<JsonObjectConst>());

    founderDevices::signalCatalog = previousCatalog;
    JsonDocument advanced;
    assert(!deserializeJson(advanced, cfg));
    auto fan = advanced["fan_ports"][0]["automation"].as<JsonObject>();
    fan["fallback_percent"] = 35;
    JsonDocument gate;
    assert(!deserializeJson(gate,
        R"({"op":"and","args":[{"op":"lt","rule":0,"value":27},{"op":"not","args":[{"op":"is_invalid","rule":0}]}]})"));
    fan["condition"].set(gate.as<JsonObjectConst>());
    request = "";
    serializeJson(advanced, request);
    assert(run(request.c_str()));
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 26, "test-sensor");
    founderApp::loop();
    assert(manualFans[0] == 50);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 28, "test-sensor");
    founderApp::loop();
    assert(manualFans[0] == 0);
    assert(statusJson()["fan_ports"][0]["automation_status"]["reason"].as<std::string>() == "CONDITION_FALSE");
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 35, "test-sensor");
    founderApp::loop();
    assert(manualFans[0] == 100);
    signalRegistry_invalidate(SIGNAL_CLIMATE_TEMPERATURE_C);
    nowMs += 12000;
    founderApp::loop();
    assert(manualFans[0] == 35);
    String backup;
    assert(founderEquipment::backup(backup));
    JsonDocument exported;
    assert(!deserializeJson(exported, backup.c_str()));
    assert(exported["configuration"]["schema"].as<unsigned>() == 2);
    assert(exported["configuration"]["fan_ports"][0]["automation"]["condition"] == gate.as<JsonObjectConst>());
    JsonDocument stored;
    const auto& storedBytes = testNvs::data.at("founder-devices/configuration");
    assert(!deserializeJson(stored, storedBytes.data(), storedBytes.size()));
    assert(stored["schema"].as<unsigned>() == 2);
    founderAutomation::Config reloaded;
    String error;
    assert(founderAutomation::parse(stored["fan_ports"][0]["automation"], reloaded, true, false, 0, error, true));
    assert(reloaded.condition.count == 4);
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    advanced["start_plans"] = false;
    JsonDocument historicalGate;
    assert(!deserializeJson(historicalGate, R"({"op":"ge","rule":0,"right_rule":0,"lookback_minutes":1})"));
    fan["condition"].set(historicalGate.as<JsonObjectConst>());
    request = "";
    serializeJson(advanced, request);
    String laggedReply;
    const bool savedLookback = founderApp::command(request.c_str(), laggedReply, false);
    if (!savedLookback) std::cerr << laggedReply.c_str() << "\n";
    assert(savedLookback);
    const auto& laggedBytes = testNvs::data.at("founder-devices/configuration");
    assert(!deserializeJson(stored, laggedBytes.data(), laggedBytes.size()));
    assert(stored["fan_ports"][0]["automation"]["condition"] == historicalGate.as<JsonObjectConst>());
    checkSavedPreview(5, 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["historical_operands"].size() == 1 &&
           simulated["historical_operands"][0]["reason"] == "left_unavailable" &&
           simulated["historical_operands"][0]["target_uptime_ms"].isUnbound());
    assert(founderAutomation::parse(stored["fan_ports"][0]["automation"], reloaded, true, false, 0, error, true));
    JsonDocument savedTrend;
    assert(!deserializeJson(savedTrend, R"({"op":"and","args":[{"op":"trend_below","rule":0,"minutes":15,"per_minute":-0.5},{"op":"gt","rule":0,"right_target_rule":0,"offset":2},{"op":"gt","rule":0,"value":25,"median_samples":3},{"op":"mean_below","rule":0,"minutes":5,"value":25}]})"));
    fan["condition"].set(savedTrend.as<JsonObjectConst>());
    request = "";
    serializeJson(advanced, request);
    assert(run(request.c_str()));
    const auto& trendBytes = testNvs::data.at("founder-devices/configuration");
    assert(!deserializeJson(stored, trendBytes.data(), trendBytes.size()));
    assert(stored["fan_ports"][0]["automation"]["condition"] == savedTrend.as<JsonObjectConst>());
    assert(founderAutomation::parse(stored["fan_ports"][0]["automation"], reloaded, true, false, 0, error, true));
    checkSavedPreview(5, 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["trends"].size() == 1 && simulated["trends"][0]["reason"] == "left_unavailable");
    assert(simulated["medians"][0]["reason"] == "left_unavailable" && simulated["medians"][0]["samples_required"] == 3);
    assert(simulated["window_means"][0]["reason"] == "left_unavailable");
    fan["condition"].set(gate.as<JsonObjectConst>());
    const auto revisionBeforeInvalidTree = founderEquipment::localRevision();
    const auto savedBeforeInvalidTree = testNvs::data;
    fan["condition"]["args"][1]["args"][0]["rule"] = 6;
    request = "";
    serializeJson(advanced, request);
    assert(!run(request.c_str()));
    assert(founderEquipment::localRevision() == revisionBeforeInvalidTree);
    assert(testNvs::data == savedBeforeInvalidTree);
    fan["condition"].set(gate.as<JsonObjectConst>());
    assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
    fan["demand_policy"] = "priority";
    advanced["start_plans"] = false;
    request = "";
    serializeJson(advanced, request);
    assert(run(request.c_str()));
    assert(founderEquipment::backup(backup));
    assert(!deserializeJson(exported, backup.c_str()));
    assert(exported["configuration"]["schema"].as<unsigned>() == 3);
    assert(exported["configuration"]["fan_ports"][0]["automation"]["demand_policy"].as<std::string>() == "priority");
    fan["demand_policy"] = "exclusive";
    request = "";
    serializeJson(advanced, request);
    assert(run(request.c_str()));
    assert(founderEquipment::backup(backup));
    assert(!deserializeJson(exported, backup.c_str()));
    assert(exported["configuration"]["fan_ports"][0]["automation"]["demand_policy"] == "exclusive");
    assert(founderAutomation::parse(exported["configuration"]["fan_ports"][0]["automation"], reloaded, true, false, 0, error, true));
    assert(reloaded.demandPolicy == founderAutomation::DemandPolicy::Exclusive);
    fan["demand_policy"] = "priority";
    auto points = fan["rules"][0]["curve"].to<JsonArray>();
    auto left = points.add<JsonObject>();
    left["input"] = 20;
    left["percent"] = 15;
    auto right = points.add<JsonObject>();
    right["input"] = 30;
    right["percent"] = 85;
    request = "";
    serializeJson(advanced, request);
    assert(run(request.c_str()));
    assert(founderEquipment::backup(backup));
    assert(!deserializeJson(exported, backup.c_str()));
    assert(exported["configuration"]["schema"].as<unsigned>() == 4);
    auto savedCurve = exported["configuration"]["fan_ports"][0]["automation"]["rules"][0]["curve"];
    assert(savedCurve.size() == 2 && savedCurve[1]["percent"].as<unsigned>() == 85);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 25, "test-sensor");
    assert(founderEquipment::previewAutomation(5, preview) == 200);
    assert(!deserializeJson(simulated, preview.c_str()));
    assert(simulated["automation_status"]["demand_percent"].as<unsigned>() == 50);
    nowMs += 120000;
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, 50, "test-sensor");
    assert(run(cfg));
    minuteOfDay++;
    testEpoch += 120;
    testNvs::failKey = "founder-devices/plan-ledger";
    founderApp::loop();
    assert(founderOutputs::applied(1) == 0 && restMode_isEnabled());
    std::cout << "Automatic devices: selected source, sensor light/fan, interval, bounded pump, "
                 "cooldown, durable reserve, restart and validation passed\n";
    return 0;
  }
  if (argc > 1 && !strncmp(argv[1], "--fan-", 6)) {
    const char* config =
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"fan_0_10v","name":"Analog fan","output":"0_10V_OUT_1","mode":"automatic","plan":{"enabled":false,"slots":[]}}],"fan_ports":[{"enabled":true,"name":"PWM fan","mode":"manual","plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":35},{"start_minute":1320,"end_minute":360,"percent":65}]}},{"enabled":true,"name":"Future auto","mode":"automatic"}]})";
    if (strcmp(argv[1], "--fan-load")) {
      assert(run(config));
    } else {
      assert(restMode_isEnabled());
    }
    founderApp::loop();
    assert(!restMode_isEnabled() && manualFans[0] == 35 && manualFans[1] == 0);
    assert(founderOutputs::applied(3) == 0);
    auto state = statusJson();
    assert(state["fan_ports"][0]["plan"]["slots"].size() == 2);
    assert(state["fan_ports"][1]["mode"].as<std::string>() == "automatic");
    assert(state["equipment"][0]["mode"].as<std::string>() == "automatic");
    assert(!run(R"({"cmd":"set_fan_manual","fan":1,"percent":90})"));
    assert(!run(R"({"cmd":"set_fan_manual","fan":2,"percent":90})"));
    assert(!run(R"({"cmd":"set_fan_auto","fan":1})"));
    assert(!run(R"({"cmd":"set_device","id":"dev1","percent":90})"));
    assert(founderEquipment::setLocalLevel(5, 55));
    founderApp::loop();
    assert(manualFans[0] == 55 && manualFans[1] == 0);
    assert(statusJson()["fan_ports"][0]["override_remaining_s"] == 900);
    assert(founderEquipment::cancelLocalOverride(5));
    founderApp::loop();
    assert(manualFans[0] == 35);
    minuteOfDay = 540;
    founderApp::loop();
    assert(manualFans[0] == 0);
    minuteOfDay = 1380;
    founderApp::loop();
    assert(manualFans[0] == 65);
    minuteOfDay = 120;
    founderApp::loop();
    assert(manualFans[0] == 65);
    clockReady = false;
    founderApp::loop();
    assert(manualFans[0] == 0);
    clockReady = true;
    minuteOfDay = 480;
    founderApp::loop();
    assert(manualFans[0] == 35);
    if (!strcmp(argv[1], "--fan-save")) {
      saveNvs(argv[2]);
      return 0;
    }
    assert(founderApp::setRest(true));
    founderApp::loop();
    assert(manualFans[0] == 0);
    JsonDocument bad;
    assert(!deserializeJson(bad, config));
    bad["fan_ports"][0]["mode"] = "automatic";
    String request;
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    bad["fan_ports"][0]["mode"] = "invalid";
    request = "";
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    bad["fan_ports"][0]["mode"] = "manual";
    bad["fan_ports"][0]["plan"]["slots"][1]["start_minute"] = 500;
    request = "";
    serializeJson(bad, request);
    assert(!run(request.c_str()));
    testNvs::failKey = "founder-devices/configuration";
    assert(!run(config));
    testNvs::failKey = "";
    assert(statusJson()["fan_ports"][0]["plan"]["slots"][0]["percent"].as<unsigned>() == 35);
    std::cout << "Fan plans: percent, midnight, cold restart, clock loss, pause, auto pending and "
                 "validation passed\n";
    return 0;
  }
  if (argc > 1 && !strncmp(argv[1], "--plan-", 7)) {
    if (invalidJournal) {
      nowMs = 600000;
      founderApp::loop();
      assert(highWrites[founder::OUTPUTS[1].pin] == 0);
      assert(restMode_isEnabled() && !founderEquipment::settingsReady() && !founderApp::setRest(false));
      const auto fault = statusJson();
      assert(fault["equipment_storage_checks"]["manual_events"] == true);
      assert(fault["equipment_storage_checks"]["scheduled_runs"] == false);
      assert(testNvs::data.at("founder-devices/plan-ledger") == damagedJournal);
      return 0;
    }
    if (budgetRepair || fanRepair || setupPause || rtcRepair || interruptedSave || pausedCut || completedSave) {
      assert(argc >= 4 && founderEquipment::settingsReady());
      assert(statusJson()["equipment_revision"] == std::stoul(argv[3]));
      const auto checkPaused = [] {
        const auto status = statusJson();
        assert(restMode_isEnabled() && status["schedule_resume_pending"] == false &&
               status["schedule_run_enabled"] == false);
        for (unsigned port : {0U, 1U}) {
          assert(founderOutputs::applied(port) == 0 && highWrites[founder::OUTPUTS[port].pin] == 0);
        }
      };
      if (budgetRepair) {
        assert(argc == 5 && restMode_isEnabled());
        testNvs::failReadKey.clear();
        const auto before = testNvs::data;
        const char* repair = R"({"cmd":"repair_pump_budget","expected_revision":1})";
        const char* reset = R"({"cmd":"reset_virtual_sensors","expected_revision":0})";
        const unsigned attempts = testNvs::writeAttempts;
        assert(!run(reset) && !run(repair));
        assert(testNvs::data == before && testNvs::writeAttempts == attempts);
        assert(run(R"({"cmd":"stop_all"})") && run(repair) && run(reset));
        assert(testNvs::data.at("founder-devices/pump-budget").size() > 3);
        nowMs = 600000;
        minuteOfDay = 481;
        founderApp::loop();
        checkPaused();
        saveNvs(argv[4]);
        return 0;
      }
      if (fanRepair) {
        assert(argc == 6);
        founderApp::loop();
        assert(restMode_isEnabled() && statusJson()["schedule_resume_pending"] == false);
        assert(statusJson()["schedule_resume_error"] == true);
        const std::string repair = std::string(R"({"cmd":"repair_fan_policy","fan":2,"boot_session_id":")") +
            founderApp::bootSession() + R"("})";
        const bool fault = strcmp(argv[4], "intact") != 0;
        if (fault) testNvs::failKey = !strcmp(argv[4], "rest") ? "vgrow-rest/enabled" : "founder-app/operation";
        failFanSave = true;  // Normal mode persistence requires a healthy channel.
        assert(run(repair.c_str()) == !fault && policyHealthy[1] == !fault);
        assert(statusJson()["pause_save_failed"] == fault);
        checkPaused();
        saveNvs(argv[5]);
        return 0;
      }
      if (setupPause) {
        assert(argc == 5 && restMode_hasSavedRelease());
        setup = true;
        founderApp::loop();
        assert(statusJson()["schedule_resume_blocker"] == "SETUP");
        // Successful initial provisioning persists Pause before dropping the setup gate.
        assert(restMode_setEnabled(true, true));
        setup = false;
        nowMs = 600000;
        minuteOfDay = 481;
        founderApp::loop();
        checkPaused();
        assert(!restMode_hasSavedRelease());
        assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
        saveNvs(argv[4]);
        return 0;
      }
      if (rtcRepair) {
        // A calendar can be available even if the stored RTC policy is invalid.
        assert(argc == 5 && !time_settingsReady());
        checkPaused();
        assert(statusJson()["pause_save_failed"] == rtcRepairFault);
        const char* repair = R"({"cmd":"set_rtc_config","enabled":false})";
        if (rtcRepairFault) {
          testNvs::failWrites = false;
          testNvs::failKey = "vgrow-rest/enabled";
          assert(!run(repair) && !time_settingsReady());
          testNvs::failKey.clear();
        }
        assert(run(repair) && time_settingsReady());
        nowMs = 600000;
        minuteOfDay = 481;
        founderApp::loop();
        checkPaused();
        assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
        assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
        saveNvs(argv[4]);
        return 0;
      }
      if (activeCut) {
        nowMs = 600000;
        minuteOfDay = 481;
      }
      founderApp::loop();
      if (!completedSave) {
        assert(!highWrites[founder::OUTPUTS[1].pin]);
        checkPaused();
        assert(statusJson()["schedule_resume_error"] == interruptedSave);
        if (interruptedSave) {
          assert(argc == 5 && testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
          assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
          saveNvs(argv[4]);  // Verify the persisted repair in another process.
        }
      }
      nowMs = 600000;
      minuteOfDay = 481;  // Light window and a due pump slot.
      founderApp::loop();
      if (completedSave) {
        assert(founderOutputs::applied(1) == 100);
      } else {
        checkPaused();
        assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
        founderApp::loop();
      }
      assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
      return 0;
    }
    if (changedPlan || changedZone || truncatedIntent || flippedIntent || !strcmp(mode, "--plan-revision-load") || !strcmp(mode, "--plan-torn-revision-load")) {
      founderApp::loop();
      assert(restMode_isEnabled() && !statusJson()["schedule_resume_pending"].as<bool>());
      for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
      if (changedPlan || changedZone || !strcmp(mode, "--plan-revision-load")) {
        assert(statusJson()["schedule_resume_error"] == true);
        assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
        founderApp::bootSafetyBegin("POWER_ON");
        founderApp::settingsBegin();
        founderOutputs::begin();
        founderEquipment::begin();
        founderApp::loop();
        assert(restMode_isEnabled() && !statusJson()["schedule_run_enabled"].as<bool>());
      } else {
        assert(!founderApp::setRest(false));
        assert(founderApp::setRest(true));
      }
      assert(founderApp::setRest(false));
      return 0;
    }
    if (!strcmp(argv[1], "--plan-no-intent-load") ||
        !strcmp(argv[1], "--plan-corrupt-intent-load") ||
        !strcmp(argv[1], "--plan-release-fail-load")) {
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 &&
             founderOutputs::applied(1) == 0);
      if (!strcmp(argv[1], "--plan-corrupt-intent-load")) {
        assert(!founderApp::setRest(false));
      }
      return 0;
    }
    const char* config =
        R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Licht","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100},{"start_minute":600,"end_minute":660,"percent":100}]}},{"id":"dev2","profile":"pump","name":"Wasser","output":"OUT5_1","voltage":5,"max_runtime_ms":1000,"plan":{"enabled":true,"slots":[{"start_minute":480,"runtime_ms":500},{"start_minute":481,"runtime_ms":500},{"start_minute":482,"runtime_ms":500}]}}]})";
    if (!strcmp(mode, "--plan-ota-start")) {
      assert(argc == 4);
      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      founderApp::loop();
      assert(founderOutputs::applied(0) == 100 && founderOutputs::applied(1) == 100);
      const std::string fault = argv[3];
      if (fault == "rest") testNvs::failKey = "vgrow-rest/enabled";
      if (fault == "intent") testNvs::failKey = "founder-app/operation";
      if (fault == "read-rest") testNvs::failReadKey = "vgrow-rest/enabled";
      if (fault == "read-intent") testNvs::failReadKey = "founder-app/operation";
      if (fault == "ledger") testNvs::failKey = "founder-devices/plan-ledger";
      if (fault == "both") {
        testNvs::failKey = "vgrow-rest/enabled";
        testNvs::secondFailKey = "founder-app/operation";
      }
      failFanSave = fault == "fan";
      const auto assertStopped = [] {
        assert(founderOutputs::inhibited() && restMode_isEnabled());
        for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
      };
      testNvs::afterWrite = [&](const std::string&) { assertStopped(); };
      assert(founderApp::prepareOtaTransfer() == (fault == "normal"));
      testNvs::afterWrite = {};
      testNvs::failKey.clear();
      testNvs::failReadKey.clear();
      testNvs::secondFailKey.clear();
      failFanSave = false;
      assertStopped();
      if (fault == "both") {
        assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{0});
        assert(testNvs::data.at("founder-app/operation").size() == 10 * sizeof(uint32_t));
        assert(testNvs::data.at("founder-app/resume-block").size() == 2 * sizeof(uint32_t));
      }
      assert(!founderApp::setRest(false));
      saveNvs(argv[2]);
      return 0;
    }
    if (baselineLoad || !strcmp(mode, "--plan-baseline-save")) {
      JsonDocument draft;
      assert(!deserializeJson(draft, config));
      draft["equipment"][1]["plan"]["catch_up_minutes"] = 30;
      String request;
      serializeJson(draft, request);
      if (!baselineLoad) {
        minuteOfDay = 490;
        assert(run(request.c_str()));
        saveNvs(argv[2]);
        return 0;
      }
      nowMs = 600000;
      minuteOfDay = 491;  // 08:02 is inside catch-up, but predates plan creation at 08:10.
      founderApp::loop();
      assert(!highWrites[founder::OUTPUTS[1].pin]);
      assert(testNvs::data.at("founder-devices/configuration") == baselineBytes);
      if (!strcmp(argv[3], "intact")) {
        assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
      } else {
        assert(restMode_isEnabled() && !highWrites[founder::OUTPUTS[0].pin]);
        assert(!founderEquipment::settingsReady() && !founderApp::setRest(false));
        draft["start_plans"] = false;
        request = "";
        serializeJson(draft, request);
        assert(run(request.c_str()) && founderEquipment::settingsReady());
        founderApp::loop();
        assert(restMode_isEnabled());
        for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
        saveNvs(argv[4]);
      }
      return 0;
    }
    if (repairConfig) {
      if (damagedMapping) {
        assert(!founderEquipment::hasAssignments());
        for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
      }
      assert(argc == 4 && founderEquipment::settingsReady() == missingConfig && restMode_isEnabled());
      if (!missingConfig) {
        founderApp::loop();
        assert(!founderApp::setRest(false));
      }
      if (intentProbe || restProbe) {
        assert(testNvs::missKeyOnce.empty());
        const auto status = statusJson();
        if (intentProbe || bothProbes) assert(status["settings_checks"]["application"] == false);
        if (restProbe) assert(status["settings_checks"]["pause"] == false);
      } else if (unreadableGate) {
        assert(!testNvs::failReadKey.empty());
        testNvs::failReadKey.clear();
      }
      // A local save can arrive before the first control loop when the record is absent.
      // Recreate the exact revision and fingerprint of the old release, without a start request.
      JsonDocument repair;
      assert(!deserializeJson(repair, config));
      repair["start_plans"] = false;
      String request;
      serializeJson(repair, request);
      if (unreadableGate) {
        const auto before = testNvs::data;
        String response;
        assert(!founderApp::command(request, response, false));
        JsonDocument result;
        assert(!deserializeJson(result, response) && result["error"] == "PAUSE_REQUIRED");
        assert(testNvs::data == before);
        if (unreadableIntent) {
          assert(run(R"({"cmd":"stop_all"})"));
        } else {
          // The dashboard requests Pause and the reviewed repair in one command.
          repair["expected_revision"] = 0;
          repair["pause_before_save"] = true;
          request = "";
          serializeJson(repair, request);
        }
      }
      if (legacyRepair) {
        const auto before = testNvs::data;
        assert(!run(R"({"cmd":"configure_equipment","expected_revision":9,"equipment":[]})"));
        assert(testNvs::data == before);
      }
      if (repairWriteFault) {
        const auto damaged = testNvs::data.at("founder-devices/configuration");
        testNvs::failKey = "vgrow-rest/enabled";
        assert(!run(request.c_str()));
        assert(testNvs::data.at("founder-devices/configuration") == damaged);
        testNvs::failKey.clear();
      }
      assert(run(request.c_str()));
      assert(founderEquipment::settingsReady() && founderEquipment::localRevision() == 1);
      assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
      assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
      nowMs = 600000;
      minuteOfDay = 481;
      founderApp::loop();
      assert(highWrites[founder::OUTPUTS[0].pin] == 0 && highWrites[founder::OUTPUTS[1].pin] == 0);
      assert(restMode_isEnabled() && statusJson()["schedule_run_enabled"] == false);
      saveNvs(argv[3]);
      return 0;
    }
    if (!strcmp(mode, "--plan-calendar-restart-save") || !strcmp(mode, "--plan-calendar-restart-load")) {
      constexpr uint32_t janFirstAtEight = 1861945200;  // 2029-01-01 08:00 Europe/Berlin.
      const auto pumpPin = founder::OUTPUTS[1].pin;
      nowMs = 600000;
      if (!strcmp(mode, "--plan-calendar-restart-save")) {
        simulatedDateKey = 2028365;  // Last day of a leap year.
        minuteOfDay = 1439;
        testEpoch = janFirstAtEight - 8 * 3600 - 60;
        assert(run(config));
        simulatedDateKey = 2029000;
        minuteOfDay = 480;
        testEpoch = janFirstAtEight;
        founderApp::loop();
        assert(gpio[pumpPin] == HIGH);
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        const auto report = statusJson();
        const auto last = report["equipment"][1]["last_run"];
        assert(last["state"] == "COMPLETED" && last["scheduled_date_key"] == 2029000);
        saveNvs(argv[2]);
      } else {
        const auto consumed = testNvs::data.at("founder-devices/plan-ledger");
        clockReady = false;
        founderApp::loop();
        assert(gpio[pumpPin] == LOW && restMode_isEnabled());
        clockReady = true;
        minuteOfDay = 480;
        for (const auto date : {2028365, 2029000}) {
          simulatedDateKey = date;
          testEpoch = date == 2028365 ? janFirstAtEight - 86400 : janFirstAtEight;
          founderApp::loop();
          assert(gpio[pumpPin] == LOW && testNvs::data.at("founder-devices/plan-ledger") == consumed);
        }
        assert(!restMode_isEnabled());
        minuteOfDay = 481;
        testEpoch += 60;
        nowMs += 60000;
        founderApp::loop();
        assert(gpio[pumpPin] == HIGH && statusJson()["equipment"][1]["last_run"]["scheduled_minute"] == 481);
        std::cout << "Fresh-process new-year clock rollback and recovery consumed each scheduled slot once\n";
      }
      return 0;
    }
    if (!strcmp(mode, "--plan-next-startup-boundary")) {
      JsonDocument schedule;
      assert(!deserializeJson(schedule, config));
      schedule["equipment"].as<JsonArray>().remove(0);
      String body;
      serializeJson(schedule, body);
      minuteOfDay = 479;
      testEpoch = testEpoch - testEpoch % 60 + 30;
      nowMs = 569999;
      assert(run(body.c_str()));
      const auto before = testNvs::data;
      assert(statusJson()["next_action"]["minute"] == 481);
      nowMs = 570000;
      assert(statusJson()["next_action"]["minute"] == 480);
      assert(testNvs::data == before && founderOutputs::applied(1) == 0);
      minuteOfDay = 480;
      testEpoch += 30;
      nowMs += 30000;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 100);
      return 0;
    }
    if (!strcmp(mode, "--plan-next-unconsumed")) {
      JsonDocument schedule;
      assert(!deserializeJson(schedule, config));
      schedule["equipment"].as<JsonArray>().remove(0);
      String body;
      serializeJson(schedule, body);
      minuteOfDay = 479;
      nowMs = 600000;
      assert(run(body.c_str()));
      minuteOfDay = 480;
      founderApp::loop();
      nowMs += 500;
      testTimer::fire();
      founderApp::loop();
      const auto ledger = testNvs::data.at("founder-devices/plan-ledger");
      minuteOfDay = 478;
      const auto state = statusJson();
      assert(state["next_action"]["minute"] == 481 && state["next_action"]["pulse"] == true);
      assert(testNvs::data.at("founder-devices/plan-ledger") == ledger && founderOutputs::applied(1) == 0);
      assert(founderSchedule::consumedWaitMinutes(founderSchedule::token(2029000, 480), 2028365, 479) == 1441);
      assert(founderSchedule::consumedWaitMinutes(founderSchedule::token(2029000, 480), 2028365, 481) == 1439);
      assert(founderApp::setRest(true));
      schedule["equipment"][0]["plan"]["slots"][0]["runtime_ms"] = 600;
      simulatedDateKey = 2029000;
      minuteOfDay = 0;
      body = "";
      serializeJson(schedule, body);
      assert(run(body.c_str()));
      simulatedDateKey = 2028365;
      minuteOfDay = 481;
      const auto yearEnd = statusJson();
      assert(yearEnd["next_action"]["minute"] == 480 && yearEnd["next_action"]["tomorrow"] == true);
      std::cout << "Next pump preview skipped a consumed slot after rollback and respected the leap-year boundary\n";
      return 0;
    }
    if (movedPump) {
      assert(argc == 4 && founderEquipment::settingsReady() && founderEquipment::localRevision() == 2);
      const bool released = !strcmp(argv[3], "released");
      const auto budget = testNvs::data.at("founder-devices/pump-budget");
      const auto pin = founder::OUTPUTS[1].pin;
      nowMs = 600000;
      minuteOfDay = 484;
      founderApp::loop();
      assert(restMode_isEnabled() == !released && !highWrites[pin]);
      if (!released) {
        assert(!highWrites[founder::OUTPUTS[0].pin]);
        assert(statusJson()["schedule_resume_error"] == !strcmp(argv[3], "mixed"));
        assert(founderApp::setRest(false));
        founderApp::loop();
      }
      assert(founderOutputs::applied(0) == 100 && !highWrites[pin]);
      assert(statusJson()["equipment"][0]["runtime_budget_remaining_ms"] == 0);
      assert(statusJson()["equipment"][0]["reason"] == "PUMP_DAILY_LIMIT");
      assert(testNvs::data.at("founder-devices/pump-budget") == budget);
      ++simulatedDateKey;
      testEpoch += 86400;
      nowMs += 86400000;
      founderApp::loop();
      assert(founderOutputs::remainingMs(1) == 500);
      return 0;
    }
    if (!strcmp(mode, "--plan-remap-minute")) {
      minuteOfDay = 479;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      founderApp::loop();
      assert(founderOutputs::remainingMs(1) == 500);
      nowMs += 500;
      testTimer::fire();
      founderApp::loop();
      assert(founderApp::setRest(true));
      JsonDocument next;
      assert(!deserializeJson(next, config));
      next["expected_revision"] = 1;
      next["equipment"][0]["id"] = "dev2";
      next["equipment"][1]["id"] = "dev1";
      String body;
      serializeJson(next, body);
      assert(run(body.c_str()));
      const auto ledger = testNvs::data.at("founder-devices/plan-ledger");
      founderApp::loop();
      assert(!restMode_isEnabled());
      assert(highWrites[founder::OUT5_1] == 1 && founderOutputs::applied(1) == 0);
      assert(testNvs::data.at("founder-devices/plan-ledger") == ledger);
      ++minuteOfDay;
      founderApp::loop();
      assert(founderOutputs::remainingMs(1) == 500);
      return 0;
    }
    if (!strcmp(mode, "--plan-pump-budget")) {
      JsonDocument limited;
      assert(!deserializeJson(limited, config));
      const bool noBudget = argc == 3 && (!strcmp(argv[2], "--clock-loss") || !strcmp(argv[2], "--clock-reverse-free"));
      if (!noBudget) limited["equipment"][1]["max_daily_runtime_ms"] = 1000;
      if (argc == 3 && !strncmp(argv[2], "--clock-", 8)) {
        auto plan = limited["equipment"][1]["plan"];
        if (!strcmp(argv[2], "--clock-window") || !strcmp(argv[2], "--clock-catch-up")) {
          plan["slots"].remove(2);
          plan["slots"].remove(1);
        }
        if (!strcmp(argv[2], "--clock-catch-up") || !strcmp(argv[2], "--clock-replaced"))
          plan["catch_up_minutes"] = 1;
      }
      minuteOfDay = 479;
      String body;
      serializeJson(limited, body);
      assert(run(body.c_str()));
      nowMs = 600000;
      for (minuteOfDay = 480; minuteOfDay <= 482; ++minuteOfDay) {
        if (argc == 3 && !strncmp(argv[2], "--clock-", 8)) {
          checkScheduledClockChange(1, !noBudget, argv[2]);
          return 0;
        }
        if (argc == 3 && minuteOfDay == 480) {
          capturePumpReservations(argv[2], "founder-devices/plan-ledger", [] { founderApp::loop(); });
        } else {
          founderApp::loop();
        }
        assert(founderOutputs::applied(1) == (minuteOfDay < 482 ? 100 : 0));
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        assert(founderOutputs::applied(1) == 0);
      }
      assert(statusJson()["equipment"][1]["runtime_budget_reserved_ms"] == 1000);
      assert(statusJson()["equipment"][1]["reason"] == "PUMP_DAILY_LIMIT");
      const auto releasedState = testNvs::data;
      assert(founderApp::setRest(true));
      if (argc == 3) {
        // Keep the same physical ports but swap the logical light and pump slots.
        const auto pausedState = testNvs::data;
        auto devices = limited["equipment"].as<JsonArray>();
        devices[0]["id"] = "dev2";
        devices[1]["id"] = "dev1";
        limited["start_plans"] = false;
        limited["expected_revision"] = 1;
        auto slots = devices[1]["plan"]["slots"].as<JsonArray>();
        slots[0]["start_minute"] = 484;
        slots.remove(2);
        slots.remove(1);
        body = "";
        serializeJson(limited, body);
        assert(run(body.c_str()));
        const std::string prefix = argv[2];
        saveNvs((prefix + "-paused").c_str());
        const auto remapped = testNvs::data;
        assert(founderApp::setRest(false));
        saveNvs((prefix + "-released").c_str());
        testNvs::data = remapped;
        for (auto key : {"founder-app/operation", "vgrow-rest/enabled"})
          testNvs::data[key] = releasedState.at(key);
        saveNvs((prefix + "-mixed").c_str());
        testNvs::data = pausedState;
        founderEquipment::begin();
        assert(founderApp::setRest(true));
      }
      // Changing the logical slot must preserve the physical port's consumption.
      JsonDocument manual;
      assert(!deserializeJson(manual, rebootConfig));
      manual["expected_revision"] = founderEquipment::localRevision();
      manual["equipment"][0]["max_daily_runtime_ms"] = 1000;
      body = "";
      serializeJson(manual, body);
      assert(run(body.c_str()) && founderApp::setRest(false));
      assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":1,"event_id":"remapped"})"));
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(mode, "--plan-http-send-stall")) {
      constexpr unsigned pumpChannel = 1;
      const auto pumpPin = founder::OUTPUTS[pumpChannel].pin;
      minuteOfDay = 479;
      assert(run(config) && !restMode_isEnabled());
      nowMs = 600000;
      minuteOfDay = 480;
      founderApp::loop();
      assert(gpio[pumpPin] == HIGH && founderOutputs::remainingMs(pumpChannel) == 500);
      const auto startedLedger = testNvs::data.at("founder-devices/plan-ledger");

      founderWeb::begin();
      assert(testWeb::started);
      auto& server = *testWeb::started;
      testWeb::afterSend = [] {
        const auto pin = founder::OUTPUTS[1].pin;
        nowMs += 499;
        testTimer::fire();
        assert(gpio[pin] == HIGH);
        ++nowMs;
        testTimer::fire();
        assert(gpio[pin] == LOW);
        nowMs += 1000;
      };
      server.request("/api/v1/status", HTTP_GET);
      testWeb::afterSend = nullptr;
      JsonDocument inFlight;
      assert(server.code == 200 && !deserializeJson(inFlight, server.body));
      assert(inFlight["equipment"][1]["last_run"]["state"] == "STARTED");
      assert(inFlight["timed_digital_cutoff"]["deadline_count"] == 0);
      assert(inFlight["timed_digital_cutoff"]["last_lag_us"] == 0);
      assert(inFlight["timed_digital_cutoff"]["max_lag_us"] == 0);
      assert(gpio[pumpPin] == LOW && testNvs::data.at("founder-devices/plan-ledger") == startedLedger);

      founderApp::loop();
      const auto recovered = statusJson();
      const auto run = recovered["equipment"][1]["last_run"];
      assert(run["state"] == "COMPLETED" && run["command_elapsed_ms"] == 500);
      assert(recovered["status_http_timing"]["last_send_us"] == 1500000);
      assert(recovered["outputs"][1]["percent"] == 0);
      assert(recovered["outputs"][1]["commanded_usage_since_boot"]["on_ms"] == 500);
      assert(recovered["outputs"][1]["commanded_usage_since_boot"]["starts"] == 1);
      assert(recovered["timed_digital_cutoff"]["deadline_count"] == 1);
      assert(recovered["timed_digital_cutoff"]["last_lag_us"] == 0);
      assert(recovered["timed_digital_cutoff"]["max_lag_us"] == 0);
      const auto completedLedger = testNvs::data.at("founder-devices/plan-ledger");
      assert(completedLedger != startedLedger);
      founderApp::loop();
      assert(gpio[pumpPin] == LOW && testNvs::data.at("founder-devices/plan-ledger") == completedLedger);
      std::cout << "Scheduled pump: timed ISR cutoff during HTTP send and no ledger replay passed\n";
      return 0;
    }
    if (!strncmp(mode, "--plan-dst-", 11)) {
      const bool gap = strcmp(mode, "--plan-dst-fold") != 0;
      const bool catchUp = !strcmp(mode, "--plan-dst-catchup");
      // Berlin starts at 01:59 in spring and at the first 02:29 in autumn.
      simulatedDateKey = gap ? 2026087 : 2026297;
      minuteOfDay = gap ? 119 : 149;
      testEpoch = gap ? 1774745940 : 1792888140;
      JsonDocument request;
      assert(!deserializeJson(request, config));
      auto plan = request["equipment"][1]["plan"];
      plan["catch_up_minutes"] = catchUp ? 30 : gap ? 29 : 0;
      auto slots = plan["slots"].to<JsonArray>();
      auto slot = slots.add<JsonObject>();
      slot["start_minute"] = 150;
      slot["runtime_ms"] = 500;
      String body;
      serializeJson(request, body);
      assert(run(body.c_str()) && !restMode_isEnabled());
      const auto pumpPin = founder::OUTPUTS[1].pin;
      nowMs = 600000;
      founderApp::loop();
      assert(gpio[pumpPin] == LOW);
      assert(statusJson()["equipment"][1]["last_run"]["state"] == "NONE");

      nowMs += 60000;
      testEpoch += 60;
      minuteOfDay = gap ? 180 : 150;
      founderApp::loop();
      const bool started = !gap || catchUp;
      assert(gpio[pumpPin] == (started ? HIGH : LOW));
      const auto occurrence = statusJson();
      assert(occurrence["equipment"][1]["last_run"]["scheduled_minute"] == 150);
      assert(occurrence["equipment"][1]["last_run"]["state"] == (started ? "STARTED" : "SKIPPED"));
      if (started) {
        nowMs += 500;
        testTimer::fire();
        founderApp::loop();
        assert(gpio[pumpPin] == LOW);
        assert(statusJson()["equipment"][1]["last_run"]["state"] == "COMPLETED");
      }

      const auto consumed = testNvs::data.at("founder-devices/plan-ledger");
      if (!gap) {
        nowMs += 1800000;
        testEpoch = 1792890000;  // 02:00 after the clock goes back.
        minuteOfDay = 120;
        founderApp::loop();
        assert(gpio[pumpPin] == LOW);
        nowMs += 1800000;
        testEpoch = 1792891800;  // The second 02:30.
        minuteOfDay = 150;
      }
      founderApp::loop();
      assert(gpio[pumpPin] == LOW && testNvs::data.at("founder-devices/plan-ledger") == consumed);
      std::cout << "Berlin DST ledger passed: " << mode << "\n";
      return 0;
    }
    if (!strcmp(argv[1], "--plan-interlocks")) {
      constexpr unsigned pumpChannel = 1;
      const auto pumpPin = founder::OUTPUTS[pumpChannel].pin;
      const char* runPump =
          R"({"cmd":"run_device","id":"dev2","runtime_ms":500,"event_id":"manual-pump"})";
      auto pumpOff = [&] {
        return founderOutputs::applied(pumpChannel) == 0 && gpio[pumpPin] == LOW;
      };
      auto pumpOn = [&] {
        return founderOutputs::applied(pumpChannel) == 100 && gpio[pumpPin] == HIGH;
      };
      auto runState = [] {
        return statusJson()["equipment"][1]["last_run"]["state"].as<std::string>();
      };

      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      setup = true;
      founderOutputs::interlock(restMode_isEnabled(), setup);
      founderApp::loop();
      assert(pumpOff() && runState() == "NONE");
      assert(!founderApp::setRest(false) && !run(runPump));

      setup = false;
      assert(founderApp::setRest(false));
      assert(!run(runPump));  // A manual command cannot take ownership of a planned pump.
      founderApp::loop();
      assert(pumpOn() && runState() == "STARTED");
      nowMs += 100;
      assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
      assert(restMode_isEnabled() && pumpOff() && runState() == "INTERRUPTED");
      assert(!run(runPump));
      founderApp::loop();
      assert(pumpOff());
      assert(founderApp::setRest(false));
      founderApp::loop();
      assert(pumpOff() && runState() == "INTERRUPTED");  // No replay in the same minute.

      nowMs += 60000;
      minuteOfDay = 481;
      founderApp::loop();
      assert(pumpOn() && runState() == "STARTED");
      nowMs += 100;
      assert(founderApp::prepareOtaTransfer());
      assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
      assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
      assert(founderOutputs::inhibited() && pumpOff());  // Before the next app loop.
      assert(!founderApp::setRest(false) && !run(runPump));
      founderApp::loop();
      assert(pumpOff() && runState() == "INTERRUPTED");

      nowMs += 60000;
      minuteOfDay = 482;
      founderOutputs::interlock(false, false);
      assert(!founderOutputs::pulseDevice(1, pumpChannel, 500));  // OTA latch overrides release.
      founderApp::loop();
      assert(restMode_isEnabled() && pumpOff() && runState() == "INTERRUPTED");
      assert(statusJson()["equipment"][1]["last_run"]["scheduled_minute"].as<unsigned>() == 481);
      std::cout << "Scheduled pump: ownership, setup, Pause, no replay and OTA latch passed\n";
      return 0;
    }
    if (!strcmp(mode, "--plan-configuration-readback")) {
      minuteOfDay = 450;
      const auto before = highWrites[founder::OUTPUTS[1].pin];
      for (int fault = 0; fault < 3; ++fault) {
        testNvs::afterWrite = [fault](const std::string& key) {
          if (key != "founder-devices/configuration") return;
          auto& bytes = testNvs::data.at(key);
          if (fault == 0) testNvs::failReadKey = key;
          if (fault == 1) bytes.pop_back();
          if (fault == 2) {
            const std::string label = "Wasser";
            const auto pos = std::search(bytes.begin(), bytes.end(), label.begin(), label.end());
            assert(pos != bytes.end());
            *pos = 'w';  // Still valid JSON and the same size.
          }
        };
        assert(!run(config));
        testNvs::afterWrite = {};
        testNvs::failReadKey.clear();
        assert(restMode_isEnabled() && !founderEquipment::settingsReady());
        assert(!founderEquipment::hasAssignments() && !founderApp::setRest(false));
        assert(statusJson()["equipment_revision"] == 0);
        assert(highWrites[founder::OUTPUTS[1].pin] == before);
      }
      assert(run(config));
      assert(founderEquipment::settingsReady() && !restMode_isEnabled());
      assert(statusJson()["equipment_revision"] == 1);
      return 0;
    }
    if (!strcmp(mode, "--plan-baseline-readback") || !strcmp(mode, "--plan-baseline-cut")) {
      const bool cut = !strcmp(mode, "--plan-baseline-cut");
      clockReady = false;
      minuteOfDay = 450;
      assert(run(config));
      const auto before = highWrites[founder::OUTPUTS[1].pin];
      nowMs = 600000;
      minuteOfDay = 480;
      clockReady = true;
      const bool failGate = cut && argc == 4 && !strcmp(argv[3], "rest");
      if (cut) testNvs::failKey = failGate ? "vgrow-rest/enabled" : "founder-app/operation";
      testNvs::afterWrite = [](const std::string& key) {
        if (key == "founder-devices/configuration") testNvs::failReadKey = key;
      };
      founderApp::loop();
      if (cut) {
        assert(argc == 4 && restMode_isEnabled() && !founderEquipment::settingsReady());
        assert(!testNvs::failReadKey.empty() && highWrites[founder::OUTPUTS[1].pin] == before);
        assert(testNvs::data.at("vgrow-rest/enabled").at(0) == (failGate ? 0 : 1));
        assert(statusJson()["pause_save_failed"] == true);
        assert(testNvs::data.at("founder-app/operation").size() == (failGate ? 2 : 10) * sizeof(uint32_t));
        saveNvs(argv[2]);  // Power loss before the next application control pass.
        return 0;
      }
      testNvs::afterWrite = {};
      assert(!testNvs::failReadKey.empty());
      testNvs::failReadKey.clear();
      assert(restMode_isEnabled() && !founderEquipment::settingsReady());
      assert(!founderApp::setRest(false) && highWrites[founder::OUTPUTS[1].pin] == before);
      return 0;
    }
    if (!strcmp(mode, "--plan-baseline-write-failure")) {
      clockReady = false;
      minuteOfDay = 450;
      assert(run(config));
      assert(!restMode_isEnabled());
      const auto old = testNvs::data.at("founder-devices/configuration");
      nowMs = 600000;
      minuteOfDay = 480;
      clockReady = true;
      testString::rejectConcat = [](const char* data, size_t size) {
        // The first member of the payload follows the checksum header.
        constexpr char Prefix[] = "\"revision\":";
        return size >= sizeof(Prefix) - 1 && !memcmp(data, Prefix, sizeof(Prefix) - 1);
      };
      founderApp::loop();
      testString::rejectConcat = nullptr;
      assert(restMode_isEnabled() && !founderEquipment::settingsReady());
      assert(testNvs::data.at("founder-devices/configuration") == old);
      assert(founderOutputs::applied(1) == 0 && gpio[founder::OUTPUTS[1].pin] == LOW);
      assert(!founderApp::setRest(false));
      std::cout << "Timed baseline write failure: prior settings preserved and pump held off\n";
      return 0;
    }
    if (!strcmp(argv[1], "--plan-clock-step")) {
      constexpr unsigned pumpChannel = 1;
      const auto pumpPin = founder::OUTPUTS[pumpChannel].pin;
      minuteOfDay = 450;
      const unsigned reads = calendarReads;
      assert(run(config));
      assert(calendarReads == reads + 1);
      const auto& saved = testNvs::data.at("founder-devices/configuration");
      JsonDocument baseline;
      assert(!deserializeJson(baseline, saved.data(), saved.size()));
      assert(baseline["equipment"][1]["plan"]["since_token"] == founderSchedule::token(getDateKey(), 450));
      const auto action = founderEquipment::nextAction(founderClock::calendar());
      assert(calendarReads == reads + 2 && action.minute == 480 && action.minutesUntil == 30);
      assert(!action.tomorrow);
      minuteOfDay = 1439;
      const auto tomorrow = statusJson();
      assert(calendarReads == reads + 3);
      assert(tomorrow["time_synced"] == true && tomorrow["epoch_s"] == testEpoch);
      assert(tomorrow["next_action"]["minute"] == 480);
      assert(tomorrow["next_action"]["tomorrow"] == true);
      clockReady = false;
      assert(!founderEquipment::nextAction(founderClock::calendar()).name);
      clockReady = true;
      nowMs = 600000;
      minuteOfDay = 480;
      const uint32_t reservedAt = testEpoch;
      // Before dispatch, --clock-reverse-free rejects the same step.
      // Once HIGH, exercise the timestamp clamp before the STARTED write.
      afterHigh = [](int pin) {
        if (pin == founder::OUTPUTS[1].pin) testEpoch -= 30;
      };
      founderApp::loop();
      afterHigh = nullptr;
      assert(testEpoch == reservedAt - 30);
      assert(gpio[pumpPin] == HIGH && founderOutputs::remainingMs(pumpChannel) == 500);
      const auto started = statusJson();
      assert(started["equipment"][1]["last_run"]["command_started_at_s"] == reservedAt);
      assert(started["equipment"][1]["last_run"]["recorded_at_s"] == reservedAt);

      testEpoch -= 3600;
      minuteOfDay -= 60;
      nowMs += 499;
      testTimer::fire();
      founderApp::loop();
      assert(gpio[pumpPin] == HIGH && founderOutputs::remainingMs(pumpChannel) == 1);

      ++nowMs;
      testTimer::fire();
      assert(gpio[pumpPin] == LOW);
      founderApp::loop();
      const auto completed = statusJson();
      const auto run = completed["equipment"][1]["last_run"];
      assert(run["state"] == "COMPLETED" && run["command_elapsed_ms"] == 500);
      assert(run["recorded_at_s"] == reservedAt);

      testEpoch += 3630;
      minuteOfDay = 480;
      founderApp::loop();
      assert(gpio[pumpPin] == LOW);
      assert(statusJson()["equipment"][1]["last_run"]["state"] == "COMPLETED");
      ++minuteOfDay;
      testEpoch += 60;
      nowMs += 60000;
      founderApp::loop();
      assert(gpio[pumpPin] == HIGH);
      assert(statusJson()["equipment"][1]["last_run"]["scheduled_minute"] == 481);
      std::cout << "Scheduled pump: monotonic cutoff and no replay after a wall-clock step passed\n";
      return 0;
    }
    if (!strcmp(argv[1], "--plan-reserved-load")) {
      auto status = statusJson();
      auto r = status["equipment"][1]["last_run"];
      assert(r["state"].as<std::string>() == "INTERRUPTED_UNKNOWN" &&
             r["command_elapsed_ms"].isNull());
      nowMs = 600000;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(argv[1], "--plan-reserved-save")) {
      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      testNvs::afterWrite = [&](const std::string& key) {
        if (key == "founder-devices/plan-ledger") {
          saveNvs(argv[2]);
          throw 99;
        }
      };
      try {
        founderApp::loop();
        assert(false);
      } catch (int code) {
        assert(code == 99 && founderOutputs::applied(1) == 0);
      }
      testNvs::afterWrite = {};
      return 0;
    }
    if (!strcmp(argv[1], "--plan-history-load")) {
      auto status = statusJson();
      auto r = status["equipment"][1]["last_run"];
      assert(r["state"].as<std::string>() == "COMPLETED" &&
             r["command_elapsed_ms"].as<unsigned>() == 500);
      assert(!r["water_delivery_verified"].as<bool>());
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(mode, "--plan-reservation-readback")) {
      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      const auto pin = founder::OUTPUTS[1].pin;
      const auto before = highWrites[pin];
      const auto target = argc == 3 ? "founder-devices/plan-used" : "founder-devices/plan-ledger";
      testNvs::afterWrite = [target](const std::string& key) {
        if (key == target) testNvs::data.at(key).pop_back();
      };
      founderApp::loop();
      testNvs::afterWrite = {};
      assert(restMode_isEnabled() && !founderEquipment::settingsReady());
      assert(highWrites[pin] == before && founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(argv[1], "--plan-journal-faults")) {
      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      testNvs::afterWrite = [](const std::string& key) {
        if (key == "founder-devices/plan-ledger") {
          testNvs::failKey = key;
        }
      };
      founderApp::loop();
      testNvs::afterWrite = {};
      assert(restMode_isEnabled() && founderOutputs::applied(1) == 0 &&
             !founderEquipment::settingsReady());
      auto state = statusJson();
      assert(state["equipment"][1]["last_run"]["state"].as<std::string>() == "RESERVED");
      assert(!state["equipment"][1]["last_run"]["durable"].as<bool>());
      testNvs::failKey = "";
      founderEquipment::begin();
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() ==
             "INTERRUPTED_UNKNOWN");
      assert(founderApp::setRest(false));
      minuteOfDay = 481;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 100);
      nowMs += 500;
      testTimer::fire();
      testNvs::failKey = "founder-devices/plan-ledger";
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() == "STARTED");
      return 0;
    }
    if (!strcmp(argv[1], "--plan-history-stop")) {
      minuteOfDay = 450;
      assert(run(config));
      nowMs = 600000;
      minuteOfDay = 480;
      founderApp::loop();
      nowMs += 100;
      assert(founderApp::setRest(true));
      auto state = statusJson();
      auto r = state["equipment"][1]["last_run"];
      assert(r["state"].as<std::string>() == "INTERRUPTED" &&
             r["command_elapsed_ms"].as<unsigned>() == 100);
      assert(founderApp::setRest(false));
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      return 0;
    }
    if (!strcmp(argv[1], "--plan-journal-migration")) {
      minuteOfDay = 450;
      assert(run(config));
      const uint32_t old[] = {1, 0, 2917441920U, 0, 0, 0, 1861994284U};
      const auto* raw = reinterpret_cast<const uint8_t*>(old);
      testNvs::data["founder-devices/plan-ledger"] = std::vector<uint8_t>(raw, raw + sizeof(old));
      founderEquipment::begin();
      assert(testNvs::data.at("founder-devices/plan-ledger").front() == 2);
      founderEquipment::begin();  // Read the migrated record through the current validator.
      assert(founderEquipment::settingsReady());
      nowMs = 600000;
      minuteOfDay = 480;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() ==
             "LEGACY_UNKNOWN");
      return 0;
    }
    if (!strcmp(argv[1], "--plan-history-save")) {
      JsonDocument j;
      assert(!deserializeJson(j, config));
      j["equipment"][1]["plan"]["catch_up_minutes"] = 30;
      String request;
      serializeJson(j, request);
      minuteOfDay = 450;
      assert(run(request.c_str()));
      nowMs = 600000;
      founderApp::loop();
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() == "NONE");
      minuteOfDay = 491;
      founderApp::loop();
      auto started = statusJson();
      assert(started["equipment"][1]["last_run"]["state"].as<std::string>() == "STARTED");
      assert(started["equipment"][1]["last_run"]["scheduled_minute"].as<unsigned>() == 482);
      assert(founderOutputs::applied(1) == 100);
      const auto before = testNvs::data["founder-devices/plan-ledger"];
      founderApp::loop();
      assert(testNvs::data["founder-devices/plan-ledger"] == before);
      nowMs += 500;
      testTimer::fire();
      founderApp::loop();
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() == "COMPLETED");
      assert(founderOutputs::applied(1) == 0);
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);
      saveNvs(argv[2]);
      return 0;
    }
    if (!strcmp(argv[1], "--plan-load") || !strcmp(argv[1], "--plan-paused-load") ||
        legacyRevision || legacyTimezone || legacyFingerprint || !strcmp(mode, "--plan-legacy-intent-load")) {
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 &&
             founderOutputs::applied(1) == 0);
      const bool stayPaused = !strcmp(argv[1], "--plan-paused-load");
      clockReady = false;
      founderApp::loop();
      assert(restMode_isEnabled());
      const auto withoutClock = statusJson();
      assert(withoutClock["time_source"] == "none" && withoutClock["time_synced"] == false);
      assert(withoutClock["rtc"]["last_read_ok"] == true);
      assert(withoutClock["schedule_resume_pending"] == !stayPaused);
      if (stayPaused) {
        assert(withoutClock["schedule_resume_blocker"].isUnbound());
      } else {
        assert(withoutClock["schedule_resume_blocker"] == "WAIT_TIME");
        clockReady = true;
        setup = true;
        founderApp::loop();
        assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
        assert(statusJson()["schedule_resume_blocker"] == "SETUP");
        setup = false;
        founderOutputs::interlock(restMode_isEnabled(), setup);  // Main-loop gate before OLED input.
        assert(founderOutputTest::start(3, 25));
        founderApp::loop();
        assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
        assert(statusJson()["schedule_resume_blocker"] == "OUTPUT_TEST");
        founderOutputTest::stop();
        assert(statusJson()["schedule_resume_blocker"].isUnbound());
      }
      clockReady = true;
      founderApp::loop();
      if (stayPaused) {
        assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
        return 0;
      }
      assert(statusJson()["schedule_resume_pending"] == false);
      assert(testNvs::data.at("founder-app/operation").size() == 10 * sizeof(uint32_t));
      assert(statusJson()["time_source"] == "ntp");
      assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() ==
             "INTERRUPTED_UNKNOWN");
      assert(statusJson()["equipment"][1]["last_run"]["command_elapsed_ms"].isNull());
      assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
      nowMs = 600000;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 0);  // Reserved pulse must not replay.
      minuteOfDay = 481;
      founderApp::loop();
      assert(founderOutputs::applied(1) == 100);
      nowMs += 500;
      testTimer::fire();
      assert(founderOutputs::applied(1) == 0);
      minuteOfDay = 482;
      testNvs::failKey = "founder-devices/plan-ledger";
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 &&
             founderOutputs::applied(1) == 0);
      assert(!founderEquipment::settingsReady());
      assert(founderApp::hasFault());
      return 0;
    }
    if (!strcmp(mode, "--plan-commit-failure")) {
      assert(argc == 4);
      const bool intent = !strcmp(argv[3], "operation");
      const std::string target = intent ? "founder-app/operation" : "vgrow-rest/enabled";
      testNvs::afterWrite = [&](const std::string& key) {
        if (key != target) return;
        const auto& value = testNvs::data.at(key);
        if (intent ? value.size() == 10 * sizeof(uint32_t) : value.at(0) == 0)
          testNvs::failCommitKey = key;
      };
      assert(!run(config));
      testNvs::afterWrite = {};
      assert(testNvs::failCommitKey == target && restMode_isEnabled());
      assert(testNvs::data.at("vgrow-rest/enabled").at(0) == (intent ? 1 : 0));
      assert(founderEquipment::localRevision() == 1);
      for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
      saveNvs(argv[2]);
      return 0;
    }
    if (!strcmp(argv[1], "--plan-release-fail-save")) {
      testNvs::failKey = "vgrow-rest/enabled";
      assert(!run(config));
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
      saveNvs(argv[2]);
      return 0;
    }
    assert(run(config));
    assert(!restMode_isEnabled());
    founderApp::loop();
    assert(founderOutputs::applied(0) == 100 && founderOutputs::applied(1) == 0);
    const bool lostSaveAck = !strcmp(mode, "--plan-lost-save-ack");
    if (lostSaveAck || !strcmp(mode, "--plan-interrupted-save")) {
      assert(argc == 3 && statusJson()["equipment_revision"] == 1);
      const std::string prefix = argv[2];
      constexpr char Rest[] = "vgrow-rest/enabled";
      constexpr char Intent[] = "founder-app/operation";
      constexpr char Equipment[] = "founder-devices/configuration";
      const auto oldRelease = testNvs::data.at(Intent);
      const auto oldConfig = testNvs::data.at(Equipment);
      if (!lostSaveAck) saveNvs((prefix + "initial").c_str());
      JsonDocument next;
      assert(!deserializeJson(next, config));
      next["equipment"][0]["plan"]["slots"][0]["end_minute"] = 541;
      next["pause_before_save"] = true;
      next["expected_revision"] = 1;
      next["start_plans"] = false;
      String request;
      serializeJson(next, request);

      if (lostSaveAck) {
        nowMs = 600000;
        minuteOfDay = 481;
        founderApp::loop();
        const auto light = founder::OUTPUTS[0].pin, pump = founder::OUTPUTS[1].pin;
        assert(gpio[light] == HIGH && gpio[pump] == HIGH);
        const auto lights = highWrites[light], pulses = highWrites[pump];
        founderWeb::begin();
        auto& server = *testWeb::started;
        server.requestHeaders["Content-Type"] = "application/json";
        server.setRequestBody(request);
        testNvs::afterWrite = [&](const std::string&) {
          assert(gpio[light] == LOW && gpio[pump] == LOW);
        };
        testSocket::onSend = [](size_t) {
          assert(restMode_isEnabled());
          for (unsigned port : {0U, 1U}) assert(gpio[founder::OUTPUTS[port].pin] == LOW);
          errno = EAGAIN;
          return -1;
        };
        server.request("/api/v1/control", HTTP_POST);
        testNvs::afterWrite = {};
        testSocket::onSend = nullptr;
        assert(server.code == 200 && server.client().stopped && nowMs == 600250);
        assert(founderEquipment::localRevision() == 2 && !restMode_hasSavedRelease());
        saveNvs(argv[2]);
        const auto committed = testNvs::data;
        server.setRequestBody(request);
        server.request("/api/v1/control", HTTP_POST);
        assert(server.code == 400 && testNvs::data == committed);
        founderApp::loop();
        assert(restMode_isEnabled() && highWrites[light] == lights && highWrites[pump] == pulses);
        return 0;
      }

      // Capture the actual writes, including the interval before the last Rest byte.
      const char* order[] = {Rest, Intent, Equipment, Intent, Rest};
      unsigned step = 0;
      testNvs::afterWrite = [&](const std::string& key) {
        if (key != Rest && key != Intent && key != Equipment) return;
        assert(step < 5 && key == order[step]);
        saveNvs((prefix + std::to_string(++step)).c_str());
      };
      assert(run(request.c_str()) && step == 3);
      assert(run(R"({"cmd":"set_rest_mode","enabled":false})") && step == 5);
      testNvs::afterWrite = {};
      assert(testNvs::data.at(Rest) == std::vector<uint8_t>{0});
      const auto newRelease = testNvs::data.at(Intent);
      assert(newRelease != oldRelease && testNvs::data.at(Equipment) != oldConfig);

      // Independently roll back one valid record while the Rest gate is open.
      testNvs::data.at(Intent) = oldRelease;
      saveNvs((prefix + "old-release").c_str());
      testNvs::data.at(Intent) = newRelease;
      testNvs::data.at(Equipment) = oldConfig;
      saveNvs((prefix + "old-config").c_str());
      return 0;
    }
    if (!strcmp(argv[1], "--plan-local")) {
      assert(!founderEquipment::setLocalLevel(1, 100));  // Timed starts remain unavailable.
      minuteOfDay = 500;
      assert(founderEquipment::nextAction(founderClock::calendar()).minute == 540);
      assert(founderEquipment::setLocalLevel(0, 0));
      founderApp::loop();
      assert(founderOutputs::applied(0) == 0);
      auto state = statusJson();
      assert(state["equipment"][0]["override_remaining_s"] == 900);
      assert(state["next_action"]["minute"] == 540);
      nowMs += 60000;
      assert(founderEquipment::setLocalLevel(0, 0));
      assert(statusJson()["equipment"][0]["override_remaining_s"] == 840);  // Edit does not extend it.
      nowMs += 840000;
      founderApp::loop();
      assert(founderOutputs::applied(0) == 100);
      assert(statusJson()["equipment"][0]["override_remaining_s"] == 0);
      assert(founderEquipment::setLocalLevel(0, 0));
      assert(run(R"({"cmd":"stop_all","cmd_id":"stop-override","expires_at_s":1800000010})", true));
      assert(!founderEquipment::setLocalLevel(0, 100));
      assert(!founderEquipment::nextAction(founderClock::calendar()).name);
      assert(statusJson()["equipment"][0]["override_remaining_s"] == 0);
      assert(founderOutputTest::start(3, 40));
      const auto pausedStore = testNvs::data;
      JsonDocument release;
      release["cmd"] = "set_rest_mode";
      release["enabled"] = false;
      release["cmd_id"] = "release-during-test";
      release["expires_at_s"] = testEpoch + 10;
      release["boot_session_id"] = founderApp::bootSession();
      String body;
      serializeJson(release, body);
      assert(!run(body.c_str(), true));
      assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
      assert(testNvs::data == pausedStore && restMode_isEnabled());
      assert(founderOutputTest::running() && founderOutputs::applied(3) == 40);
      assert(run(R"({"cmd":"stop_all"})"));
      assert(!founderOutputTest::running() && founderOutputs::applied(3) == 0);
      assert(!run(body.c_str(), true));  // The rejected remote release cannot replay after Stop.
      assert(founderOutputTest::start(5, 30) && fan_testing());
      assert(run(R"({"cmd":"set_rest_mode","enabled":true,"cmd_id":"stop-test","expires_at_s":1800000010})", true));
      assert(!founderOutputTest::running() && !fan_testing() && restMode_isEnabled());
      assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
      std::cout << "Local override, expiry, pause, pump start prevention and next action passed\n";
      return 0;
    }
    if (!strcmp(argv[1], "--plan-integration")) {
      founderNetwork::brokerConnected = true;
      assert(statusJson()["mqtt_connected"] == true);
      founderNetwork::brokerConnected = false;
      minuteOfDay = 540;
      founderApp::loop();
      assert(statusJson()["mqtt_connected"] == false && founderOutputs::applied(0) == 0);
      stationConnected = false;
      setupPortalActive = true;  // Commissioned passive recovery keeps station retries active.
      minuteOfDay = 600;
      founderApp::loop();
      assert(statusJson()["wifi_connected"] == false && !restMode_isEnabled());
      assert(founderOutputs::applied(0) == 100);
      stationConnected = true;
      setupPortalActive = false;
      founderNetwork::brokerConnected = true;
      founderApp::loop();
      assert(statusJson()["mqtt_connected"] == true && founderOutputs::applied(0) == 100);
      clockReady = false;
      founderApp::loop();
      assert(founderOutputs::applied(0) == 0);
      clockReady = true;
      founderApp::loop();
      assert(founderOutputs::applied(0) == 100);
      testing = true;
      restMode_setEnabled(true, false);
      founderApp::loop();
      assert(founderOutputs::applied(0) == 0);
      testing = false;
      founderApp::loop();
      assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
      assert(!run(R"({"cmd":"set_device","id":"dev1","state":true})"));
      assert(run(R"({"cmd":"stop_all"})"));
      founderApp::loop();
      assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
      JsonDocument bad;
      assert(!deserializeJson(bad, config));
      bad["equipment"][0]["plan"]["slots"][1]["start_minute"] = 500;
      String body;
      serializeJson(bad, body);
      assert(!run(body.c_str()));
      assert(statusJson()["equipment"][0]["plan"]["slots"].size() == 2);
      bad["equipment"][0]["plan"]["slots"][1]["start_minute"] = 600;
      bad["equipment"][1]["plan"]["slots"][0]["runtime_ms"] = 1001;
      body = "";
      serializeJson(bad, body);
      assert(!run(body.c_str()));
      return 0;
    }
    if (!strcmp(argv[1], "--plan-corrupt")) {
      assert(founderApp::setRest(true));
      testNvs::data["founder-devices/plan-ledger"] = {};
      founderEquipment::begin();
      assert(!founderEquipment::settingsReady() && !founderApp::setRest(false));
      return 0;
    }
    nowMs = 600000;
    founderApp::loop();
    assert(founderOutputs::applied(1) == 100);
    if (!strcmp(argv[1], "--plan-paused-save")) {
      assert(run(R"({"cmd":"stop_all"})"));
    }
    saveNvs(argv[2]);
    return 0;
  }
  if (concurrentFaults) {
    const auto check = [](const JsonDocument& status) {
      const auto faults = status["active_faults"].as<JsonArrayConst>();
      assert(!status["healthy"].as<bool>() && status["warning"] == "SETTINGS");
      assert(faults.size() == 2 && faults[0] == "SETTINGS" && faults[1] == "OUTPUT_INIT");
      assert(status["outputs_ready"] == false && status["settings_checks"]["application"] == false);
      assert(status["task_count"] == fakeTaskCount);
    };
    fakeTaskCount = 17;
    check(statusJson());
    JsonDocument telemetry;
    assert(!deserializeJson(telemetry, founderApp::status(founderApp::StatusView::Mqtt)));
    check(telemetry);
    assert(founderApp::hasFault() && restMode_isEnabled() && !founderApp::setRest(false));
    return 0;
  }
  if (argc > 1 &&
      (!strcmp(argv[1], "--driver-failure") || !strcmp(argv[1], "--app-storage-failure"))) {
    const bool driverFailure = !strcmp(argv[1], "--driver-failure");
    const auto diagnostics = statusJson();
    assert(diagnostics["settings_ok"] == driverFailure);
    assert(diagnostics["settings_checks"]["application"] == driverFailure);
    assert(diagnostics["settings_checks"]["equipment"] == true);
    assert(diagnostics["outputs_ready"] == !driverFailure);
    assert(diagnostics["healthy"] == false);
    assert(restMode_isEnabled());
    assert(!founderApp::setRest(false));
    for (unsigned i = 0; i < 5; ++i) {
      assert(founderOutputs::applied(i) == 0);
    }
    return 0;
  }

  if (argc > 1 && (!strcmp(argv[1], "--storage-failure") || !strcmp(argv[1], "--empty-config") ||
                   !strcmp(argv[1], "--empty-ledger"))) {
    assert(restMode_isEnabled() && !founderEquipment::settingsReady());
    assert(!founderApp::setRest(false));
    const auto status = statusJson();
    const auto checks = status["equipment_storage_checks"].as<JsonObjectConst>();
    assert(status["settings_checks"]["equipment"] == false);
    JsonDocument mqtt;
    assert(!deserializeJson(mqtt, founderApp::status(founderApp::StatusView::Mqtt)));
    assert(mqtt["equipment_storage_checks"].isUnbound());
    if (!strcmp(argv[1], "--storage-failure")) {
      assert(checks.size() == 1 && checks["storage"] == false);
      assert(!run(rebootConfig));
    } else {
      const bool missingConfigData = !strcmp(mode, "--empty-config");
      assert(checks["storage"] == true && checks["scheduled_runs"] == true);
      assert(checks["configuration"] == !missingConfigData);
      assert(checks["manual_events"] == missingConfigData);
      if (missingConfigData) assert(checks["pump_budget"].isUnbound());
      assert(run(rebootConfig));
      if (missingConfigData) {
        assert(founderEquipment::settingsReady() && statusJson()["equipment_storage_checks"].isUnbound());
      } else {
        assert(!founderApp::setRest(false));
      }
    }
    return 0;
  }
  if (argc > 1 && (!strcmp(argv[1], "--blank") || !strcmp(argv[1], "--reboot-save"))) {
    auto j = statusJson();
    assert(j["equipment_storage_checks"].isUnbound());
    assert(j["equipment"].size() == 0 && !founderEquipment::hasAssignments());
    assert(restMode_isEnabled() && founderEquipment::settingsReady());
    for (JsonObject o : j["outputs"].as<JsonArray>()) {
      assert(!o["assigned"].as<bool>() && o["percent"].as<float>() == 0);
    }
    for (JsonObject f : j["fan_ports"].as<JsonArray>()) {
      assert(!f["enabled"].as<bool>());
    }
    if (!strcmp(argv[1], "--blank")) {
      assert(j["ota_last_error"].isUnbound() && j["ota_failure_count"] == 0);
      otaLastError = "RECEIVE";
      otaFailures = 2;
      failedTransfer = {765, 1000};
      const auto failedOta = statusJson();
      assert(failedOta["ota_last_error"] == "RECEIVE" && failedOta["ota_failure_count"] == 2);
      assert(failedOta["ota_last_failed_transfer"]["written_bytes"] == 765 &&
             failedOta["ota_last_failed_transfer"]["total_bytes"] == 1000);
      failedTransfer = {};
      otaLastError = nullptr;
      otaFailures = 0;
      assert(j["firmware_elf_sha256"] == fakeElfSha256);
      appDescription = nullptr;
      assert(statusJson()["firmware_elf_sha256"].isUnbound());
      appDescription = &fakeAppDescription;
      assert(j["firmware_ota"]["running_slot"] == "ota_0");
      assert(j["firmware_ota"]["state"] == "not_recorded");
      runningPartition = &fakeOta1;
      runningStateResult = ESP_OK;
      const struct { esp_ota_img_states_t value; const char* name; } states[] = {
          {ESP_OTA_IMG_NEW, "new"}, {ESP_OTA_IMG_PENDING_VERIFY, "pending_verify"},
          {ESP_OTA_IMG_VALID, "valid"}, {ESP_OTA_IMG_INVALID, "invalid"},
          {ESP_OTA_IMG_ABORTED, "aborted"}, {ESP_OTA_IMG_UNDEFINED, "undefined"},
      };
      for (const auto& state : states) {
        runningState = state.value;
        const auto current = statusJson();
        assert(current["firmware_ota"]["running_slot"] == "ota_1");
        assert(current["firmware_ota"]["state"] == state.name);
      }
      runningStateResult = ESP_ERR_NOT_SUPPORTED;
      assert(statusJson()["firmware_ota"]["state"] == "unavailable");
      runningPartition = &fakeFactoryApp;
      assert(statusJson()["firmware_ota"].isUnbound());
      runningPartition = nullptr;
      assert(statusJson()["firmware_ota"].isUnbound());
      runningPartition = &fakeOta0;
      runningStateResult = ESP_ERR_NOT_FOUND;
      assert(j["minimum_free_loop_stack"] == 4096);
      fakeStackHighWaterMark = 0;
      assert(statusJson()["minimum_free_loop_stack"] == 0);
      fakeStackHighWaterMark = 4096;
      assert(j["wifi_rssi_dbm"].isUnbound());
      assert(j["healthy"] == true && j["warning"] == "OK");
      assert(j["active_faults"].is<JsonArrayConst>() && j["active_faults"].size() == 0);
      assert(j["ota_ready"] == true && j["ota_hostname"] == "GROVA-CCDDEEFF1234");
      otaAvailable = false;
      const auto withoutOta = statusJson();
      assert(withoutOta["ota_ready"] == false && withoutOta["ota_hostname"].isUnbound());
      otaAvailable = true;
      stationRssi = -62;
      assert(statusJson()["wifi_rssi_dbm"] == -62);
      stationConnected = false;
      assert(statusJson()["wifi_rssi_dbm"].isUnbound());
      stationConnected = true;
      stationRssi = 0;
      assert(j["psram_bytes"] == 8388608 && j["free_psram"] == 6291456);
      assert(j["minimum_free_psram"] == 5242880 && j["largest_free_psram_block"] == 4194304);
      ESP.psramBytes = 0;
      const auto noPsram = statusJson();
      assert(noPsram["psram_bytes"] == 0);
      assert(noPsram["free_psram"].isUnbound() && noPsram["minimum_free_psram"].isUnbound() &&
             noPsram["largest_free_psram_block"].isUnbound());
      ESP.psramBytes = 8388608;
      std::cout << founderApp::status().c_str() << "\n";
      return 0;
    }
    assert(run(rebootConfig));
    assert(!run(rebootConfig));  // Stale revision cannot replace saved config.
    JsonDocument rename;
    assert(!deserializeJson(rename, rebootConfig));
    rename["expected_revision"] = 1;
    rename["equipment"][0]["name"] = "Kräuterpumpe";
    String renamed;
    serializeJson(rename, renamed);
    assert(run(renamed.c_str()));

    assert(founderApp::setRest(false));
    nowMs = 600000;
    assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":1000,"event_id":"pre-crash"})"));
    assert(run(R"({"cmd":"set_device","id":"dev2","percent":60})"));
    assert(founderOutputs::applied(1) == 100 && founderOutputs::applied(3) == 60);
    saveNvs(argv[2]);
    return 0;  // Deliberately no graceful stop before the next fresh process.
  }
  if (argc > 1 && !strcmp(argv[1], "--reboot-load")) {
    auto j = statusJson();
    assert(restMode_isEnabled() && j["equipment"].size() == 2);
    assert(j["equipment"][0]["name"].as<std::string>() == "Kräuterpumpe");
    assert(j["equipment_revision"].as<unsigned>() == 2 && founderEquipment::fanEnabled(1));
    for (unsigned c = 0; c < 5; ++c) {
      assert(founderOutputs::applied(c) == 0);
    }
    assert(gpio[5] == LOW);
    assert(founderApp::setRest(false));
    nowMs = 600000;
    assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":1000,"event_id":"pre-crash"})"));
    assert(run(R"({"cmd":"configure_equipment","equipment":[]})") ==
           false);  // Must lock before removal.
    assert(founderApp::setRest(true));
    assert(run(R"({"cmd":"configure_equipment","expected_revision":2,"equipment":[]})"));
    assert(!run(R"({"cmd":"set_device","id":"dev1","state":true})"));
    assert(statusJson()["equipment"].size() == 0);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--profile-matrix")) {
    unsigned count;
    const auto* profiles = founderEquipment::profiles(count);
    nowMs = 600000;
    for (unsigned i = 0; i < count; ++i) {
      const auto& p = profiles[i];
      assert(founderApp::setRest(true));
      JsonDocument req;
      req["cmd"] = "configure_equipment";
      auto row = req["equipment"].to<JsonArray>().add<JsonObject>();
      row["id"] = "dev1";
      row["name"] = p.id;
      row["profile"] = p.id;
      row["output"] = p.analog ? "0_10V_OUT_1" : "OUT5_1";
      if (!p.analog) {
        row["voltage"] = 5;
      }
      String body;
      serializeJson(req, body);
      assert(run(body.c_str()));
      assert(founderApp::setRest(false));
      JsonDocument action;
      action["id"] = "dev1";
      if (p.timed) {
        action["cmd"] = "run_device";
        action["runtime_ms"] = 100;
        action["event_id"] = p.id;
      } else {
        action["cmd"] = "set_device";
        if (p.analog) {
          action["percent"] = 25;
        } else {
          action["state"] = true;
        }
      }
      body = "";
      serializeJson(action, body);
      assert(run(body.c_str()));
      unsigned channel = p.analog ? 3 : 1;
      assert(founderOutputs::applied(channel) == (p.analog ? 25 : 100));
      assert(!run(p.analog ? R"({"cmd":"test_output","output":"0_10V_OUT_1","percent":50})"
                           : R"({"cmd":"test_output","output":"OUT5_1","state":true})"));
      if (p.timed) {
        nowMs += 100;
        testTimer::fire();
        assert(founderOutputs::applied(channel) == 0);
      }
      assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
      assert(founderOutputs::applied(channel) == 0);
    }
    std::cout << "All 7 native profile commands and stops passed\n";
    return 0;
  }
  assert(founderApp::setRest(true));
  assert(!run(R"({"cmd":"test_output","output":"OUT12_1","state":true})"));
  assert(!run(R"({"cmd":"set_rest_mode","enabled":"false"})"));
  assert(run(R"({"cmd":"set_display_config","rotation":1,"offset":80})"));
  assert(!run(R"({"cmd":"set_display_config","rotation":4,"offset":80})"));
  assert(!run(R"({"cmd":"set_display_config","rotation":0,"offset":96})"));
  assert(run(R"({"cmd":"set_display_config","controller":"sh1107","rotation":2,"offset":96})"));
  assert(!run(R"({"cmd":"set_display_config","controller":null,"rotation":2,"offset":80})"));
  assert(!run(R"({"cmd":"set_grow_mode","mode":"GROWTH"})"));
  assert(!run(R"({"cmd":"pump_test","action":"start"})"));
  assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
  assert(run(R"({"cmd":"test_output","output":"OUT12_1","state":true})"));
  assert(!run(R"({"cmd":"test_output","output":"OUT12_1","percent":50})"));
  assert(!run(R"({"cmd":"test_output","output":"0_10V_OUT_1","percent":"100"})"));
  assert(run(R"({"cmd":"test_output","output":"0_10V_OUT_1","percent":42.5})"));
  testing = true;
  assert(!run(R"({"cmd":"test_output","output":"OUT12_1","state":true})"));
  testing = false;
  setup = true;
  assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
  setup = false;
  assert(!run(R"({"cmd":"test_output","output":"OUT12_1","state":true})", true));
  assert(!run(
      R"({"cmd":"test_output","output":"OUT12_1","state":true,"cmd_id":"expired","expires_at_s":1800000000})",
      true));
  clockReady = false;
  assert(!run(
      R"({"cmd":"test_output","output":"OUT12_1","state":true,"cmd_id":"clock","expires_at_s":1800000010})",
      true));
  clockReady = true;
  const char* packet =
      R"({"cmd":"test_output","output":"OUT12_1","state":true,"cmd_id":"valid","expires_at_s":1800000010})";
  assert(!run(packet, true));
  assert(!run(packet, true));
  assert(founderApp::setRest(true));
  float previous = getTargetTemp();
  constexpr char targetCommand[] = R"({"cmd":"set_targets","temperature_c":30,"humidity_pct":60})";
  const auto settingsBeforeTrailing = testNvs::data;
  for (const auto* suffix : {" {}", "\n[]", " extra"}) {
    String request(targetCommand);
    request += suffix;
    assert(!run(request.c_str()));
  }
  String withZero(targetCommand), response;
  assert(withZero.concat('\0'));
  assert(!founderApp::command(withZero, response));
  for (const auto* invalid : {
      R"({"cmd":"set_targets\u0000suffix","temperature_c":30,"humidity_pct":60})",
      R"({"cmd":"set_targets","cmd_id":4,"temperature_c":30,"humidity_pct":60})",
      R"({"cmd":"set_targets","cmd_id":"founder-id\u0000suffix","temperature_c":30,"humidity_pct":60})"}) {
    assert(!run(invalid));
  }
  assert(getTargetTemp() == previous && testNvs::data == settingsBeforeTrailing);
  testNvs::failWrites = true;
  assert(!run(R"({"cmd":"set_targets","temperature_c":30,"humidity_pct":60})"));
  assert(getTargetTemp() == previous);
  assert(!founderApp::setRest(false));
  testNvs::failWrites = false;
  String withSpace(targetCommand);
  withSpace += " \r\n\t";
  assert(run(withSpace.c_str()));
  assert(getTargetTemp() == 30);
  constexpr char validIdentity[] =
      R"({"cmd":"set_targets","cmd_id":"founder-id","temperature_c":30,"humidity_pct":60})";
  assert(run(validIdentity) && !run(validIdentity));
  JsonDocument identified;
  assert(!deserializeJson(identified, targetCommand));
  const std::string maximumId(founderApp::CommandIdMaxBytes, 'x');
  identified["cmd_id"] = maximumId + "x";
  String identifiedBody;
  serializeJson(identified, identifiedBody);
  assert(!run(identifiedBody.c_str()));
  identified["cmd_id"] = maximumId;
  serializeJson(identified, identifiedBody);
  assert(run(identifiedBody.c_str()));
  signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 22, "test");
  JsonDocument status;
  String body = founderApp::status();
  assert(!deserializeJson(status, body));
  assert(status["signals"].size() == 6 && status["outputs"].size() == 5);
  assert(status["signals"][0]["value"].as<float>() == 22);
  assert(status["signals"][1]["value"].isNull());
  assert(status["environment"]["temperature_c"].as<float>() == 22);
  assert(status["automation_supported"].as<bool>());
  const auto emptyScan = status["i2c_root_scan"];
  assert(emptyScan["mux_state"] == "available" && status["mux_present"] == true);
  assert(emptyScan["completed_count"] == 0 && emptyScan["inventory_age_ms"].isNull());
  founderDevices::scanStatus = {2, 3, 4, uint32_t(nowMs) - 123};
  founderBus::muxState = "isolation_required";
  const auto observedScan = statusJson();
  const auto scan = observedScan["i2c_root_scan"];
  assert(scan["mux_state"] == "isolation_required" && observedScan["mux_present"] == false);
  assert(scan["completed_count"] == 2 && scan["scope_failure_count"] == 3);
  assert(scan["transport_failure_count"] == 4 && scan["inventory_age_ms"] == 123);
  founderDevices::scanStatus = {};
  founderBus::muxState = "available";

  // Assignment is atomic, local-only, persisted and electrically validated.
  const char* assignment =
      R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pumpe","output":"OUT5_1","voltage":5,"max_runtime_ms":2000},{"id":"dev2","profile":"light_0_10v","name":"Licht","output":"0_10V_OUT_1","power_output":"OUT12_1","power_voltage":12}]})";
  const auto originalEvents = status["event_log"]["events"].as<JsonArrayConst>();
  const auto originalBoot = originalEvents[originalEvents.size() - 1];
  assert(originalBoot["sequence"] == 1 && originalBoot["type"] == "BOOT");
  assert(originalBoot["reset_reason"] == status["reset_reason"].as<const char*>());
  assert(run(assignment));
  const auto changed = statusJson();
  const auto changedEvents = changed["event_log"]["events"].as<JsonArrayConst>();
  String eventResponse;
  JsonDocument eventSnapshot;
  assert(founderEvents::snapshot(eventResponse));
  assert(!deserializeJson(eventSnapshot, eventResponse));
  assert(eventSnapshot["event_log"].as<JsonObjectConst>() == changed["event_log"].as<JsonObjectConst>());
  assert(eventSnapshot.as<JsonObjectConst>().size() == 1);
  assert(changedEvents[0]["type"] == "CONFIGURATION_SAVED" && changedEvents[0]["revision"] == 1);
  unsigned bootCount = 0;
  for (const auto event : changedEvents) {
    if (event["type"] != "BOOT") continue;
    ++bootCount;
    assert(event["sequence"] == 1 &&
           event["uptime_ms"] == originalBoot["uptime_ms"].as<uint32_t>() &&
           event["reset_reason"] == originalBoot["reset_reason"].as<const char*>());
  }
  assert(bootCount == 1);
  assert(!run(R"({"cmd":"configure_equipment","expected_revision":0,"equipment":[]})"));
  assert(!run(R"({"cmd":"configure_equipment","expected_revision":"1","equipment":[]})"));
  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"   ","output":"OUT5_1","voltage":5}]})"));
  assert(statusJson()["equipment_revision"].as<unsigned>() == 1);

  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pumpe","output":"OUT5_1","voltage":12}]})"));
  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pumpe","output":"0_10V_OUT_1","voltage":12}]})"));
  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pumpe","output":"OUT5_1","voltage":5},{"id":"dev2","profile":"switch","name":"X","output":"OUT5_1","voltage":5}]})"));
  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[],"cmd_id":"remote-config","expires_at_s":1800000010})",
      true));
  testNvs::failKey = "founder-devices/configuration";
  assert(!run(R"({"cmd":"configure_equipment","equipment":[]})"));
  testNvs::failKey = "";
  founderEquipment::begin();  // Simulate persisted configuration reload.
  assert(founderEquipment::settingsReady() && founderEquipment::hasAssignments());
  assert(founderApp::setRest(false));
  assert(!run(assignment));  // Remapping while active is forbidden.
  assert(!run(R"({"cmd":"test_output","output":"OUT5_1","state":true})"));
  assert(!run(R"({"cmd":"test_output","output":"OUT5_1","state":false})"));
  assert(!run(R"({"cmd":"set_device","id":"dev1","state":true})"));
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"locked"})"));
  nowMs = 600000;
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":2001,"event_id":"over-limit"})"));
  testNvs::failKey = "founder-devices/events";
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"write-fails"})"));
  assert(founderOutputs::applied(1) == 0);
  testNvs::failKey = "";
  const auto beforeInvalidTimedId = testNvs::data;
  assert(!run(R"({"cmd":"run_device","id":"dev1\u0000other","runtime_ms":100,"event_id":"pulse-1"})"));
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-1\u0000other"})"));
  assert(testNvs::data == beforeInvalidTimedId);
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-1"})"));
  assert(founderOutputs::applied(1) == 100 && gpio[5] == HIGH);
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":1000,"event_id":"extend"})"));
  nowMs += 99;
  testTimer::fire();
  assert(founderOutputs::applied(1) == 100 && gpio[5] == HIGH);
  nowMs += 1;
  testTimer::fire();
  assert(founderOutputs::applied(1) == 0 && gpio[5] == LOW);  // No app loop involved.
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-1"})"));
  founderEquipment::begin();  // Already-consumed event also rejected after reload.
  assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-1"})"));
  const std::string currentBoot = statusJson()["boot_session_id"] | "";
  const auto boundRun = [&](const char* payload) {
    JsonDocument command;
    assert(!deserializeJson(command, payload));
    command["boot_session_id"] = currentBoot;
    String body;
    serializeJson(command, body);
    return run(body.c_str(), true);
  };
  assert(!boundRun(
      R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"far","cmd_id":"far","expires_at_s":1800000061})"));
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-2"})"));
  assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
  assert(founderOutputs::applied(1) == 0);
  const char* remotePulse =
      R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"remote-pulse","cmd_id":"remote-pulse","expires_at_s":1800000060})";
  const auto epochsBeforePulse = commandEpochReads;
  assert(boundRun(remotePulse));
  assert(commandEpochReads == epochsBeforePulse + 2);  // Dispatch, then admission after the durable write.
  assert(!boundRun(remotePulse));
  assert(run(R"({"cmd":"stop_device","id":"dev1"})"));
  assert(run(R"({"cmd":"set_device","id":"dev2","percent":42})"));
  assert(founderOutputs::applied(0) == 100 && founderOutputs::applied(3) == 42);
  assert(run(R"({"cmd":"stop_device","id":"dev2"})"));
  assert(founderOutputs::applied(0) == 0 && founderOutputs::applied(3) == 0);
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pulse-rest"})"));
  assert(founderApp::setRest(true));
  assert(founderOutputs::applied(1) == 0);
  assert(!deserializeJson(status, founderApp::status()));
  assert(status["equipment"].size() == 2 && status["device_catalog"].size() == 7);
  assert(status["outputs"][1]["assigned"].as<bool>());
  assert(status["equipment"][0]["max_runtime_ms"].as<unsigned>() == 2000);
  if (argc > 1) {
    std::cout << founderApp::status().c_str() << "\n";
  }
  // Stop-all durably pauses automatic operation so the next loop cannot restart it.
  assert(founderApp::setRest(false));
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"global-stop"})"));
  assert(run(R"({"cmd":"set_device","id":"dev2","percent":60})"));
  manualFans[0] = 50;
  manualFans[1] = 70;
  assert(run(R"({"cmd":"stop_all"})"));
  assert(restMode_isEnabled());
  assert(founderOutputs::applied(0) == 0 && founderOutputs::applied(1) == 0 &&
         founderOutputs::applied(3) == 0);
  assert(manualFans[0] == 0 && manualFans[1] == 0);
  manualFans[0] = 80;
  manualFans[1] = 40;
  assert(founderApp::setRest(true));
  assert(founderApp::setRest(false));
  assert(manualFans[0] == 0 && manualFans[1] == 0);
  failFanSave = true;
  assert(!run(R"({"cmd":"stop_all"})"));
  assert(restMode_isEnabled());  // Failed durable fan stop falls back to lock.
  assert(!founderApp::setRest(false));
  assert(restMode_isEnabled());
  failFanSave = false;
  assert(!run(R"({"cmd":"set_fan_manual","fan":1,"percent":50})"));
  assert(!run(R"({"cmd":"set_fan_auto","fan":1})"));
  assert(!run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[true,false]})"));
  assert(run(
      R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"Zuluft"},{"enabled":false,"name":"Abluft"}]})"));
  assert(founderEquipment::fanEnabled(1) && !founderEquipment::fanEnabled(2));
  assert(founderEquipment::hasAssignments());
  founderEquipment::begin();
  assert(founderEquipment::fanEnabled(1));
  const auto cleanConfiguration = testNvs::data.at("founder-devices/configuration");
  const std::string storedConfiguration(cleanConfiguration.begin(), cleanConfiguration.end());
  assert(storedConfiguration.find("{\"_fnv1\":\"") == 0);
  auto wrongMarker = storedConfiguration, wrongHash = storedConfiguration, wrongName = storedConfiguration;
  wrongMarker[6] = '2';
  wrongHash[10] = wrongHash[10] == '0' ? '1' : '0';
  wrongName[storedConfiguration.find("Zuluft")] = 'A';
  for (const auto& damaged : {
      wrongMarker, wrongHash, wrongName,
      storedConfiguration + "{}",
      storedConfiguration + std::string(1, '\0'),
      "{\"schema\":1," + storedConfiguration.substr(1),
  }) {
    auto& record = testNvs::data["founder-devices/configuration"];
    record.assign(damaged.begin(), damaged.end());
    founderEquipment::begin();
    assert(!founderEquipment::settingsReady() && !founderEquipment::hasAssignments());
    assert(!founderEquipment::fanEnabled(1) && !founderApp::setRest(false) && restMode_isEnabled());
    for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
    assert(record == std::vector<uint8_t>(damaged.begin(), damaged.end()));
    record = cleanConfiguration;
    founderEquipment::begin();
    assert(founderEquipment::settingsReady() && founderEquipment::fanEnabled(1));
  }
  {
    JsonDocument legacy;
    assert(!deserializeJson(legacy, storedConfiguration));
    legacy.remove("_fnv1");
    for (auto fan : legacy["fan_ports"].as<JsonArray>()) fan["automation_ready"] = false;
    std::string encoded;
    serializeJson(legacy, encoded);
    auto& saved = testNvs::data.at("founder-devices/configuration");
    saved.assign(encoded.begin(), encoded.end());
    const auto untouched = saved;
    uint32_t before = 0, after = 0;
    assert(founderEquipment::releaseFingerprint(before));
    founderEquipment::begin();
    assert(founderEquipment::settingsReady() && founderEquipment::fanEnabled(1));
    assert(saved == untouched && founderEquipment::releaseFingerprint(after) && before == after);
    JsonDocument backup;
    assert(founderEquipment::buildBackupConfiguration(backup.to<JsonObject>()));
    assert(backup["_fnv1"].isUnbound() && backup["fan_ports"][0]["automation_ready"].isUnbound());
    assert(run(R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":true,"name":"Zuluft"},{"enabled":false,"name":"Abluft"}]})"));
    assert(std::string(saved.begin(), saved.end()).find("{\"_fnv1\":\"") == 0);
    founderEquipment::begin();
    assert(founderEquipment::settingsReady() && founderEquipment::fanEnabled(1));
  }
  std::cout << "Stored equipment JSON: checksum, legacy upgrade, boundary, duplicate and recovery passed\n";
  testNvs::failKey = "founder-devices/configuration";
  assert(!run(
      R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"Zuluft"},{"enabled":false,"name":"Abluft"}]})"));
  assert(founderEquipment::fanEnabled(1));
  testNvs::failKey = "";
  assert(founderApp::setRest(false));
  assert(run(R"({"cmd":"set_fan_manual","fan":1,"percent":50})"));
  assert(!run(R"({"cmd":"set_fan_manual","fan":2,"percent":50})"));
  assert(founderApp::setRest(true));
  assert(run(
      R"({"cmd":"configure_equipment","equipment":[],"fan_ports":[{"enabled":false,"name":"Zuluft"},{"enabled":false,"name":"Abluft"}]})"));
  assert(!founderEquipment::hasAssignments());
  founderEquipment::begin();
  assert(!founderEquipment::fanEnabled(1));
  // Corrupt configuration never leaves old output ownership active.
  testNvs::data["founder-devices/configuration"] = {'x'};
  founderEquipment::begin();
  assert(!founderEquipment::settingsReady() && !founderEquipment::hasAssignments());
  assert(founderOutputs::applied(0) == 0 && founderOutputs::applied(1) == 0);

  founderOutputs::inhibit();
  assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
  // Advance the host clock across an entire monthly ring, then parse the
  // production response for a series that is sampled throughout the run.
  founderHistory::begin();
  const uint32_t firstMonthlySample = nowMs;
  constexpr uint32_t HourMs = 3600000;
  constexpr unsigned MonthlyHours = 720;
  for (unsigned hour = 0; hour <= MonthlyHours; ++hour) {
    nowMs = firstMonthlySample + hour * HourMs;
    founderHistory::loop();
  }
  String fullMonth;
  assert(founderHistory::monthlyJson("FAN1", "actuation.percent", fullMonth) == 200);
  JsonDocument fullMonthReport;
  assert(!deserializeJson(fullMonthReport, fullMonth));
  const auto fullMonthBuckets = fullMonthReport["buckets"].as<JsonArrayConst>();
  assert(fullMonthBuckets.size() == MonthlyHours);
  const auto monthlySummary = fullMonthReport["summary"];
  assert(monthlySummary["window_hours"] == 168 && monthlySummary["complete_window"] == true);
  assert(monthlySummary["buckets_available"] == 168 && monthlySummary["buckets_expected"] == 168);
  assert(monthlySummary["captures"] == 168 && monthlySummary["valid"] == 168);
  assert(monthlySummary["samples_expected"] == 20160 && monthlySummary["samples_required"] == 10080);
  assert(monthlySummary["minimum"].isNull() && monthlySummary["maximum"].isNull() && monthlySummary["mean"].isNull());

  founderHistory::begin();
  constexpr uint32_t SampleMs = 30000;
  for (unsigned n = 0; n <= 6 * HourMs / SampleMs; ++n) {
    nowMs = firstMonthlySample + n * SampleMs;
    founderHistory::loop();
  }
  String fullDaySummary;
  assert(founderHistory::dailyJson("FAN1", "actuation.percent", fullDaySummary) == 200);
  JsonDocument fullDayReport;
  assert(!deserializeJson(fullDayReport, fullDaySummary));
  const auto sixHours = fullDayReport["summary"];
  assert(sixHours["complete_window"] == true && sixHours["valid"] == 720);
  assert(sixHours["samples_expected"] == 720 && sixHours["samples_required"] == 360);
  assert(sixHours["minimum"] == 0 && sixHours["maximum"] == 0 && sixHours["mean"] == 0);
  for (unsigned hour = 0; hour < MonthlyHours; ++hour) {
    const auto bucket = fullMonthBuckets[hour];
    assert(bucket["uptime_ms"] == uint32_t(firstMonthlySample + (hour + 1) * HourMs));
    assert(bucket["captures"] == 1 && bucket["valid"] == 1 && bucket["mean"] == 0);
    assert(bucket["time_consistent"].is<bool>());
  }
  std::cout << "Full monthly history response and rollover passed\n";
  founderHistory::begin();
  founderDevices::historyCapacityFixture = true;
  for (unsigned hour = 0; hour < MonthlyHours; ++hour) {
    nowMs = firstMonthlySample + hour * HourMs;
    founderHistory::loop();
  }
  founderDevices::historyCapacityFixture = false;
  constexpr const char* wideSource = "history-probe-00-00000000000000000000";
  String maximumLive;
  testString::largestReserve = 0;
  assert(founderHistory::liveJson(maximumLive) == 200);
  const size_t liveReservation = testString::largestReserve;
  JsonDocument maximumReport;
  assert(!deserializeJson(maximumReport, maximumLive));
  assert(maximumReport["samples"].size() == 120 && maximumReport["series"].size() == 64);
  assert(maximumReport["omitted"] == 1);
  for (const auto series : maximumReport["series"].as<JsonArrayConst>()) {
    assert(series["values"].size() == 120);
    if (series["source"] == wideSource) {
      assert(series["values"][0].as<double>() < -1e38 && isfinite(series["values"][0].as<double>()));
    }
  }
  for (const auto catalog : {founderHistory::dailyJson, founderHistory::weeklyJson, founderHistory::monthlyJson}) {
    String listing;
    assert(catalog("", "", listing) == 200 && !deserializeJson(maximumReport, listing));
    const auto rows = maximumReport["series"].as<JsonArrayConst>();
    assert(rows.size() == 64);
    unsigned probes = 0;
    for (auto row : rows) {
      if (row["source"].as<std::string>().find("history-probe-") != 0) continue;
      assert(row["signal"] == "climate.temperature_c" && row["unit"] == "C" && row["kind"] == "sensor");
      ++probes;
    }
    assert(probes == 57);  // Seven output series share the 64 slots.
  }
  String maximumBuckets;
  testString::largestReserve = 0;
  assert(founderHistory::monthlyJson(wideSource, "climate.temperature_c", maximumBuckets) == 200);
  const size_t bucketReservation = testString::largestReserve;
  assert(!deserializeJson(maximumReport, maximumBuckets));
  assert(maximumReport["buckets"].size() == MonthlyHours);
  assert(maximumReport["buckets"][719]["minimum"].as<double>() < -1e38);
  assert(maximumLive.length() <= liveReservation && liveReservation <= 384 * 1024);
  assert(maximumBuckets.length() <= bucketReservation && bucketReservation <= 192 * 1024);
  std::cout << "History full-capacity bytes (payload / largest reservation): live "
            << maximumLive.length() << " / " << liveReservation << ", monthly "
            << maximumBuckets.length() << " / " << bucketReservation << '\n';

  String historyFailure;
  testString::reserveLimit = 64;
  assert(founderHistory::liveJson(historyFailure) == 503);
  assert(historyFailure == R"({"error":"HISTORY_MEMORY"})");
  assert(founderHistory::monthlyJson(wideSource, "climate.temperature_c", historyFailure) == 503);
  assert(historyFailure == R"({"error":"HISTORY_MEMORY"})");
  testString::reserveLimit = testString::NoLimit;
  testString::appendLimit = 2048;
  assert(founderHistory::liveJson(historyFailure) == 503);
  assert(historyFailure == R"({"error":"HISTORY_MEMORY"})");
  assert(founderHistory::monthlyJson(wideSource, "climate.temperature_c", historyFailure) == 503);
  assert(historyFailure == R"({"error":"HISTORY_MEMORY"})");
  testString::appendLimit = testString::NoLimit;
  founderHistory::begin();
  // Keep all 57 probes in the ring with just their oldest retained sample.
  founderDevices::historyCapacityFixture = true;
  nowMs += SampleMs;
  founderHistory::loop();
  founderDevices::historyCapacityFixture = false;
  for (unsigned n = 1; n < 120; ++n) {
    nowMs += SampleMs;
    founderHistory::loop();
  }
  String sparse;
  testString::largestReserve = 0;
  testString::reserveLimit = 70 * 1024;
  assert(founderHistory::liveJson(sparse) == 200);
  testString::reserveLimit = testString::NoLimit;
  assert(!deserializeJson(maximumReport, sparse) && maximumReport["series"].size() == 64);
  unsigned sparseProbes = 0;
  for (auto row : maximumReport["series"].as<JsonArrayConst>()) {
    if (row["source"].as<std::string>().find("history-probe-") != 0) continue;
    ++sparseProbes;
    const auto values = row["values"].as<JsonArrayConst>();
    assert(values.size() == 120 && values[0].as<double>() < -1e38);
    for (unsigned n = 1; n < 120; ++n) assert(values[n].isNull());
  }
  assert(sparseProbes == 57);
  std::cout << "Sparse history: " << sparse.length() << " bytes, largest reserve " << testString::largestReserve << '\n';
  nowMs += 719U * HourMs - 119U * SampleMs;
  founderHistory::loop();
  String sparseMonth;
  testString::largestReserve = 0;
  testString::reserveLimit = 102 * 1024;
  assert(founderHistory::monthlyJson(wideSource, "climate.temperature_c", sparseMonth) == 200);
  testString::reserveLimit = testString::NoLimit;
  assert(!deserializeJson(maximumReport, sparseMonth) && maximumReport["buckets"].size() == 720);
  assert(maximumReport["buckets"][0]["valid"] == 1);
  for (unsigned n = 1; n < 720; ++n) {
    const auto bucket = maximumReport["buckets"][n];
    assert(bucket["valid"] == 0 && bucket["minimum"].isNull() && bucket["maximum"].isNull() && bucket["mean"].isNull());
  }
  std::cout << "Sparse monthly history: " << sparseMonth.length() << " bytes, largest reserve " << testString::largestReserve << '\n';
  founderHistory::begin();
  const auto savedEpoch = testEpoch;
  const bool savedClockReady = clockReady;
  clockReady = true;
  const uint32_t clockTestStart = nowMs;
  for (unsigned offset : {0U, 30U, 300U, 330U, 900U}) {
    nowMs = clockTestStart + offset * 1000;
    testEpoch = savedEpoch + offset + (offset == 330 ? 60 : 0);
    founderHistory::loop();
  }
  String clockBuckets;
  assert(founderHistory::dailyJson("FAN1", "actuation.percent", clockBuckets) == 200);
  JsonDocument clockReport;
  assert(!deserializeJson(clockReport, clockBuckets));
  const auto buckets = clockReport["buckets"].as<JsonArrayConst>();
  assert(buckets.size() == 4 && buckets[0]["time_consistent"] == true);
  assert(buckets[1]["time_consistent"] == false && buckets[1]["epoch_s"] == savedEpoch + 300);
  assert(buckets[2]["time_consistent"] == false && buckets[2]["epoch_s"].isNull());
  assert(buckets[3]["time_consistent"] == true);
  founderHistory::begin();
  const std::time_t reference = savedEpoch;
  auto localMidnight = *std::localtime(&reference);
  localMidnight.tm_hour = localMidnight.tm_min = localMidnight.tm_sec = 0;
  localMidnight.tm_isdst = -1;
  const auto today = uint32_t(std::mktime(&localMidnight));
  --localMidnight.tm_mday;
  localMidnight.tm_isdst = -1;
  const auto yesterday = uint32_t(std::mktime(&localMidnight));
  for (uint32_t n = 0; n <= today - yesterday; n += 60) {
    nowMs = clockTestStart + n * 1000;
    testEpoch = yesterday + n;
    founderHistory::loop();
  }
  assert(founderHistory::weeklyJson("FAN1", "actuation.percent", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  const auto calendar = clockReport["calendar_yesterday"];
  assert(calendar["start_epoch_s"] == yesterday && calendar["end_epoch_s"] == today);
  assert(calendar["samples_expected"] == (today - yesterday) / 30);
  assert(calendar["samples_valid"] == (today - yesterday) / 60 && calendar["mean"] == 0);
  assert(calendar["previous_day"]["samples_valid"] == 0 && calendar["mean_delta"].isNull());
  --localMidnight.tm_mday;
  localMidnight.tm_isdst = -1;
  const auto twoDaysAgo = uint32_t(std::mktime(&localMidnight));
  assert(calendar["previous_day"]["start_epoch_s"] == twoDaysAgo);
  assert(calendar["previous_day"]["end_epoch_s"] == yesterday);

  founderHistory::begin();
  for (uint32_t n = 0; n <= today - twoDaysAgo; n += 60) {
    nowMs = clockTestStart + n * 1000;
    testEpoch = twoDaysAgo + n;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, testEpoch < yesterday ? 21 : 23, "calendar-probe");
    founderHistory::loop();
  }
  assert(founderHistory::weeklyJson("calendar-probe", "climate.temperature_c", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  const auto comparison = clockReport["calendar_yesterday"];
  assert(comparison["mean"] == 23 && comparison["previous_day"]["mean"] == 21);
  assert(comparison["previous_day"]["samples_expected"] == (yesterday - twoDaysAgo) / 30);
  assert(comparison["mean_delta"] == 2);
  assert(comparison["light_sampled_lux_hours"].isUnbound());
  founderHistory::begin();
  for (uint32_t n = 0; n <= today - twoDaysAgo; n += 30) {
    nowMs = clockTestStart + n * 1000;
    testEpoch = twoDaysAgo + n;
    const auto sample = n / 30;
    const bool recentDay = testEpoch >= yesterday;
    const bool valid = sample % 4 < (recentDay ? 3U : 2U);
    signalRegistry_publish(SIGNAL_LIGHT_LUX, valid ? 120.f : NAN, "calendar-light");
    founderHistory::loop();
  }
  assert(founderHistory::weeklyJson("calendar-light", "light.lux", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  const auto lightDay = clockReport["calendar_yesterday"];
  const auto sampledSeconds = (today - yesterday) * 3 / 4;
  assert(lightDay["light_sampled_s"] == sampledSeconds);
  assert(std::abs(lightDay["light_sampled_lux_hours"].as<double>() - 120.0 * sampledSeconds / 3600) < 0.01);
  assert(lightDay["previous_day"]["light_sampled_s"] == (yesterday - twoDaysAgo) / 2);
  assert(lightDay["previous_day"]["light_sampled_lux_hours"].isNull());
  std::tm monday{};
  monday.tm_year = 2027 - 1900;
  monday.tm_mon = 0;
  monday.tm_mday = 4;
  monday.tm_isdst = -1;
  const auto weekEnd = uint32_t(std::mktime(&monday));
  monday.tm_mday -= 7;
  monday.tm_isdst = -1;
  const auto weekStart = uint32_t(std::mktime(&monday));
  founderHistory::begin();
  for (uint32_t n = 0; n <= weekEnd - weekStart; n += 60) {
    nowMs = clockTestStart + n * 1000;
    testEpoch = weekStart + n;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, n < weekEnd - weekStart ? 20 : 40, "calendar-probe");
    founderHistory::loop();
  }
  assert(founderHistory::monthlyJson("calendar-probe", "climate.temperature_c", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  const auto week = clockReport["calendar_last_week"];
  assert(week["start_epoch_s"] == weekStart && week["end_epoch_s"] == weekEnd);
  assert(week["samples_expected"] == (weekEnd - weekStart) / 30);
  assert(week["samples_valid"] == (weekEnd - weekStart) / 60 && week["mean"] == 20);
  uint32_t elapsedThisWeek = 24 * 3600;
  nowMs += elapsedThisWeek * 1000;
  testEpoch += elapsedThisWeek;
  founderHistory::loop();
  assert(founderHistory::monthlyJson("calendar-probe", "climate.temperature_c", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  assert(clockReport["calendar_last_week"]["start_epoch_s"] == weekStart);
  assert(clockReport["calendar_last_week"]["mean"] == 20);
  for (const unsigned days : {28U, 29U, 31U}) {
    std::tm monthBoundary{};
    monthBoundary.tm_year = (days == 29 ? 2028 : 2027) - 1900;
    monthBoundary.tm_mon = days == 31 ? 0 : 2;
    monthBoundary.tm_mday = 1;
    monthBoundary.tm_isdst = -1;
    const auto monthEnd = uint32_t(std::mktime(&monthBoundary));
    --monthBoundary.tm_mon;
    monthBoundary.tm_isdst = -1;
    const auto monthStart = uint32_t(std::mktime(&monthBoundary));
    assert(monthEnd - monthStart == days * 86400);
    founderHistory::begin();
    for (uint32_t n = 0; n <= monthEnd - monthStart; n += 3600) {
      nowMs = clockTestStart + n * 1000;
      testEpoch = monthStart + n;
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20, "calendar-probe");
      founderHistory::loop();
    }
    assert(founderHistory::monthlyJson("calendar-probe", "climate.temperature_c", clockBuckets) == 200);
    assert(!deserializeJson(clockReport, clockBuckets));
    const auto month = clockReport["calendar_last_month"];
    const unsigned retained = days == 31 ? MonthlyHours - 1 : days * 24;
    assert(month["start_epoch_s"] == monthStart && month["end_epoch_s"] == monthEnd);
    assert(month["samples_expected"] == days * 2880 && month["buckets_expected"] == days * 24);
    assert(month["buckets_retained"] == retained && month["buckets_used"] == retained);
    assert(month["samples_valid"] == retained && month["mean"].isNull());
  }
  clockReady = false;
  assert(founderHistory::weeklyJson("FAN1", "actuation.percent", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  assert(!clockReport["calendar_yesterday"].isUnbound() && clockReport["calendar_yesterday"].isNull());
  assert(founderHistory::monthlyJson("calendar-probe", "climate.temperature_c", clockBuckets) == 200);
  assert(!deserializeJson(clockReport, clockBuckets));
  assert(!clockReport["calendar_last_week"].isUnbound() && clockReport["calendar_last_week"].isNull());
  assert(!clockReport["calendar_last_month"].isUnbound() && clockReport["calendar_last_month"].isNull());
  testEpoch = savedEpoch;
  clockReady = savedClockReady;
  founderHistory::begin();
  signalRegistry_publish(SIGNAL_LIGHT_LUX, 120, "light-probe");
  founderHistory::loop();
  String exposure;
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure) == 200);
  JsonDocument lightReport;
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["light_exposure"]["lux_hours"].isNull());
  assert(lightReport["light_exposure"]["latest_lux"] == 120);
  nowMs += 30000;
  signalRegistry_publish(SIGNAL_LIGHT_LUX, 240, "light-probe");
  founderHistory::loop();
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure) == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["light_exposure"]["observed_s"] == 30);
  assert(lightReport["light_exposure"]["unknown_s"] == 30);
  assert(lightReport["light_exposure"]["lux_hours"] == 1.5);
  assert(lightReport["light_exposure"]["latest_lux"] == 240);
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "100", "200", exposure, "180") == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["light_exposure"]["threshold_lux"] == 180);
  assert(lightReport["light_exposure"]["at_or_above_s"] == 15);
  assert(lightReport["light_exposure"]["below_s"] == 15);
  assert(lightReport["light_exposure"]["transitions"]["count"] == 0);
  assert(lightReport["light_exposure"]["unknown_s"] == 30);
  assert(lightReport["target"]["inside_s"] == 20);
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure, "-1") == 400);
  assert(founderHistory::summaryJson("light-probe", "climate.temperature_c", "1", "", "", exposure, "180") == 400);
  nowMs += 60000;  // A stopped recorder cannot report current exposure.
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure) == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["current"] == false && lightReport["light_exposure"]["lux_hours"].isNull());
  assert(lightReport["light_exposure"]["latest_lux"].isNull());
  assert(lightReport["light_exposure"]["observed_s"] == 0);
  assert(lightReport["light_exposure"]["unknown_s"] == 60);
  for (const float raw : {0.f, NAN, -1.f}) {
    nowMs += 30000;
    signalRegistry_publish(SIGNAL_LIGHT_LUX, raw, "light-probe");
    founderHistory::loop();
    assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure) == 200);
    assert(!deserializeJson(lightReport, exposure));
    auto latest = lightReport["light_exposure"]["latest_lux"];
    if (raw == 0) assert(latest.is<float>() && latest == 0);
    else assert(!latest.isUnbound() && latest.isNull());
  }
  founderHistory::begin();
  for (const float lux : {120.f, 130.f, 230.f, 240.f}) {
    nowMs += SampleMs;
    signalRegistry_publish(SIGNAL_LIGHT_LUX, lux, "light-probe");
    founderHistory::loop();
  }
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "180") == 200);
  assert(!deserializeJson(lightReport, exposure));
  const auto lightTransitions = lightReport["light_exposure"]["transitions"];
  assert(lightTransitions["checked"] == 1 && lightTransitions["count"] == 1);
  assert(lightTransitions["latest"]["direction"] == "rising");
  assert(lightTransitions["latest"]["before_lux"] == 130 && lightTransitions["latest"]["after_lux"] == 230);
  assert(lightTransitions["latest"]["uptime_ms"] == nowMs - SampleMs);
  founderHistory::begin();
  for (unsigned n = 0; n < 10; ++n) {
    nowMs += SampleMs;
    signalRegistry_publish(SIGNAL_LIGHT_LUX, 120 + 3 * n, "light-probe");
    founderHistory::loop();
  }
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure) == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["current"] == true && lightReport["samples_valid"] == 10);
  assert(fabs(lightReport["trend_per_minute"].as<double>() - 6) < 0.00001);
  assert(lightReport["trailing_filter"].isUnbound());
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "", "5") == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["trailing_filter"]["samples"] == 5 && lightReport["trailing_filter"]["raw"] == 147 &&
         lightReport["trailing_filter"]["median"] == 141);
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "", "4") == 400);

  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "1") == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["spikes"]["minimum_delta"] == 1 && lightReport["spikes"]["checked"] == 6);
  assert(lightReport["spikes"]["count"] == 0 && lightReport["spikes"]["latest"].isNull());
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "0") == 400);
  assert(founderHistory::summaryJson("FAN1", "actuation.percent", "5", "", "", exposure, "", "1") == 400);
  assert(founderHistory::summaryJson("light-probe", "light.lux", "1", "", "", exposure) == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(!lightReport["trend_per_minute"].isUnbound() && lightReport["trend_per_minute"].isNull());
  for (unsigned n = 10; n < 14; ++n) {
    nowMs += SampleMs;
    signalRegistry_publish(SIGNAL_LIGHT_LUX, 120 + 3 * n + (n == 11 ? 40 : 0), "light-probe");
    founderHistory::loop();
  }
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "10") == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["spikes"]["count"] == 1 && lightReport["spikes"]["latest"]["value"] == 193);
  assert(lightReport["spikes"]["latest"]["baseline"] == 153);
  nowMs += 60000;
  assert(founderHistory::summaryJson("light-probe", "light.lux", "5", "", "", exposure, "", "1") == 200);
  assert(!deserializeJson(lightReport, exposure));
  assert(lightReport["current"] == false && lightReport["trend_per_minute"].isNull());
  assert(lightReport["spikes"]["checked"] == 0 && lightReport["spikes"]["latest"].isNull());
  founderHistory::begin();
  for (unsigned n = 0; n < 10; ++n) {
    nowMs += SampleMs;
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 20.0f + n * 0.1f, "temperature-probe");
    founderHistory::loop();
  }
  String estimate;
  assert(founderHistory::summaryJson("temperature-probe", "climate.temperature_c", "5", "", "", estimate) == 200);
  JsonDocument estimateReport;
  assert(!deserializeJson(estimateReport, estimate));
  assert(estimateReport["temperature_estimate"]["ahead_s"] == 300);
  assert(fabs(estimateReport["temperature_estimate"]["value"].as<double>() - 21.9) < 0.0001);
  assert(founderHistory::summaryJson("temperature-probe", "climate.temperature_c", "15", "", "", estimate) == 200);
  assert(!deserializeJson(estimateReport, estimate) && estimateReport["temperature_estimate"].isUnbound());
  nowMs += 60000;
  assert(founderHistory::summaryJson("temperature-probe", "climate.temperature_c", "5", "", "", estimate) == 200);
  assert(!deserializeJson(estimateReport, estimate));
  assert(estimateReport["temperature_estimate"]["ahead_s"] == 300 &&
         estimateReport["temperature_estimate"]["value"].isNull());
  nowMs = 12345;
  simulatedTimerOffsetUs = (int64_t(UINT32_MAX) + 1) * 1000;
  JsonDocument uptimeReport;
  assert(!deserializeJson(uptimeReport, founderApp::status()));
  assert(uptimeReport["uptime_s"] == 4294979);
  assert(!uptimeReport["rtc"]["boot_sample"].isUnbound() && uptimeReport["rtc"]["boot_sample"].isNull());
  initialRtc = {1796284800, 1234, false};
  const auto rtcReport = statusJson();
  assert(rtcReport["rtc"]["boot_sample"]["epoch_s"] == initialRtc.epoch);
  assert(rtcReport["rtc"]["boot_sample"]["uptime_ms"] == initialRtc.uptimeMs);
  assert(rtcReport["rtc"]["boot_sample"]["backup_configured"] == false);
  assert(rtcReport["rtc"]["backup_configured"] == true);
  JsonDocument rtcTelemetry;
  assert(!deserializeJson(rtcTelemetry, founderApp::status(founderApp::StatusView::Mqtt)));
  assert(rtcTelemetry["rtc"]["used_for_boot"] == true && rtcTelemetry["rtc"]["boot_sample"].isUnbound());
  initialRtc = {};
  const std::string bootSession = uptimeReport["boot_session_id"] | "";
  assert(bootSession.size() == 16 && bootSession.find_first_not_of("0123456789abcdef") == std::string::npos);
  simulatedTimerOffsetUs = 0;
  using founderApp::LoopStage;
  founderApp::recordLoopStage(LoopStage::Web, 250);
  founderApp::recordLoopDuration(300, LoopStage::Web, 250);
  founderApp::recordLoopStage(LoopStage::Web, 50);
  founderApp::recordLoopStage(LoopStage::Mqtt, 60);
  founderApp::recordLoopDuration(120, LoopStage::Mqtt, 60);
  const auto loopReport = statusJson();
  assert(loopReport["loop_timing"]["last_us"] == 120);
  assert(loopReport["loop_timing"]["max_us"] == 300);
  assert(loopReport["loop_timing"]["max_loop_stage"] == "web");
  assert(loopReport["loop_timing"]["max_stage_us"]["web"] == 250);
  assert(loopReport["loop_timing"]["max_stage_us"]["mqtt"] == 60);
  assert(loopReport["loop_timing"]["max_loop_stage_us"] == 250);
  assert(loopReport["loop_timing"]["oled_frame"].isNull());
  founderApp::recordOledFrame(301, 500, true);
  founderApp::recordOledFrame(25, 800, false);
  const auto displayReport = statusJson();
  const auto frame = displayReport["loop_timing"]["oled_frame"];
  assert(frame["last_render_us"] == 25);
  assert(frame["last_flush_us"] == 800);
  assert(frame["last_flush_ok"] == false);
  assert(frame["max_render_us"] == 301);
  assert(frame["max_flush_us"] == 800);
  checkHistoryHttpTiming();
  assert(statusJson()["boot_session_id"] == bootSession.c_str());
  assert(restMode_setEnabled(false, true));
  founderApp::bootSafetyBegin("BROWNOUT");
  assert(statusJson()["boot_session_id"] != bootSession.c_str());
  assert(restMode_isEnabled());
  Preferences storedPause;
  assert(storedPause.begin("vgrow-rest", true) && storedPause.getBool("enabled", false));
  founderApp::bootSafetyBegin("POWER_ON");
  founderApp::settingsBegin();
  assert(restMode_isEnabled() && statusJson()["schedule_resume_pending"] == false);

  assert(restMode_setEnabled(false, true));
  const uint32_t releaseRecord[] = {0x47525631U, ~0x47525631U};
  const auto* releaseBytes = reinterpret_cast<const uint8_t*>(releaseRecord);
  testNvs::data["founder-app/operation"].assign(releaseBytes, releaseBytes + sizeof(releaseRecord));
  founderApp::bootSafetyBegin("UNKNOWN");
  founderApp::settingsBegin();
  assert(restMode_isEnabled() && statusJson()["schedule_resume_pending"] == false);
  assert(storedPause.getBool("enabled", false));
  for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);

  assert(restMode_setEnabled(false, true));
  testNvs::data["founder-app/operation"].assign(releaseBytes, releaseBytes + sizeof(releaseRecord));
  testNvs::failKey = "vgrow-rest/enabled";
  founderApp::bootSafetyBegin("TASK_WATCHDOG");
  founderApp::settingsBegin();
  founderApp::loop();
  const auto failedFaultPause = statusJson();
  const auto& faultIntent = testNvs::data.at("founder-app/operation");
  uint32_t persistedMarker = 0;
  memcpy(&persistedMarker, faultIntent.data(), sizeof(persistedMarker));
  assert(persistedMarker == 0x50415553U);
  assert(restMode_isEnabled() && failedFaultPause["schedule_resume_pending"] == false);
  assert(failedFaultPause["schedule_resume_error"] == true && failedFaultPause["warning"] == "RESUME_FAILED");
  founderApp::bootSafetyBegin("POWER_ON");
  founderApp::settingsBegin();
  assert(restMode_isEnabled() && statusJson()["schedule_resume_pending"] == false);
  for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
  testNvs::failKey = "";

  assert(restMode_setEnabled(false, true));
  testNvs::data["founder-app/operation"].assign(releaseBytes, releaseBytes + sizeof(releaseRecord));
  const auto persistedBeforeFault = testNvs::data;
  testNvs::failWrites = true;
  founderApp::bootSafetyBegin("PANIC");
  founderApp::settingsBegin();
  founderApp::loop();
  const auto doubleFailure = statusJson();
  assert(restMode_isEnabled() && doubleFailure["schedule_resume_pending"] == false);
  assert(doubleFailure["schedule_resume_error"] == true && doubleFailure["warning"] == "PAUSE_SAVE_FAILED");
  assert(doubleFailure["pause_save_failed"] == true);
  for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
  assert(testNvs::data == persistedBeforeFault);
  testNvs::failWrites = false;
  founderEvents::begin();
  for (unsigned revision = 1; revision <= 80; ++revision) {
    founderEvents::configuration(revision);
  }
  String fullEventResponse;
  assert(founderEvents::snapshot(fullEventResponse));
  JsonDocument fullEventSnapshot;
  assert(!deserializeJson(fullEventSnapshot, fullEventResponse));
  const auto eventLog = fullEventSnapshot["event_log"].as<JsonObjectConst>();
  const auto eventRows = eventLog["events"].as<JsonArrayConst>();
  assert(eventLog["capacity"] == 64 && eventLog["count"] == 64 && eventRows.size() == 64);
  assert(eventLog["total"] == 81 && eventLog["overwritten"] == 17);
  assert(eventRows[0]["revision"] == 80 && eventRows[63]["revision"] == 17);
  assert(eventRows[0]["sequence"] == 81 && eventRows[63]["sequence"] == 18);
  const auto fullEventStatus = statusJson();
  assert(fullEventStatus["event_log"].as<JsonObjectConst>() == eventLog);

  std::cout << "Founder production command parsing, deadlines, duplicate suppression, storage "
               "rollback and status JSON passed\n";
}

namespace founderDisplay {
const char* language() { return "en"; }
const char* controller() {
  return "SSD1317";
}
bool present() {
  return oledPresent;
}
unsigned rotation() {
  return 0;
}
unsigned offset() {
  return 80;
}
bool configure(unsigned r, unsigned o, const char* profile) {
  return r <= 3 && (profile ? !strcmp(profile, "sh1107") && o <= 127 : o <= 95);
}
}  // namespace founderDisplay
