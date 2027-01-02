#include "controller/equipment.h"

#include <Preferences.h>
#include <esp_timer.h>
#include <stddef.h>

#include <algorithm>
#include <memory>
#include <new>
#include <utility>

#include "firmware_info.h"
#include "controller/app.h"
#include "controller/automation.h"
#include "controller/clock.h"
#include "controller/virtual_sensors.h"
#include "controller/device_profiles.h"
#include "controller/equipment_config.h"
#include "controller/equipment_journal.h"
#include "controller/equipment_values.h"
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/json_response.h"
#include "controller/mqtt_inputs.h"
#include "controller/nvs_capacity.h"
#include "controller/outputs.h"
#include "controller/schedule_policy.h"
#include "controller/strict_json.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"
#include "modules/command_deadline.h"
#include "modules/fan.h"
#include "modules/rest_mode.h"
#include "modules/time_sync.h"
#include "modules/wifi_ota.h"
namespace founderEquipment {
static constexpr uint32_t LastBudgetDay = UINT32_MAX / 86400;

static uint32_t startupRemaining(uint32_t lockMs) {
  if (!lockMs) return 0;
  const uint64_t uptimeMs = uint64_t(esp_timer_get_time()) / 1000;
  return uptimeMs < lockMs ? lockMs - uint32_t(uptimeMs) : 0;
}

static Device devices[Count];
static unsigned fanManual[2] = {};
struct RuleRuntime {
  founderAutomation::State state;
  founderAutomation::Decision decision;
};
static RuleRuntime ruleRuntime[LocalDeviceCount];
static FanPort fanPorts[2];
static constexpr const char* DefaultFanNames[] = {"Lüfter 1", "Lüfter 2"};

static bool usesVirtualSource(const founderAutomation::Config& config, const char* source, int signal) {
  for (unsigned n = 0; n < config.count; ++n) {
    const auto& rule = config.rules[n];
    if (founderAutomation::isVirtualQuantity(rule.signal) && (source ? !strcmp(rule.source, source) : founderVirtualSensors::isNamedSource(rule.source)) &&
        (signal < 0 || rule.signal == signal)) return true;
  }
  return false;
}
bool usesVirtualSource(const char* source, int signal) {
  for (const auto& fan : fanPorts) {
    if (usesVirtualSource(fan.automation, source, signal)) return true;
  }
  for (const auto& device : devices) {
    if (device.profile && usesVirtualSource(device.automation, source, signal)) return true;
  }
  return false;
}
bool usesSensor(const char* source) {
  const auto references = [source](const founderAutomation::Config& config) {
    for (unsigned n = 0; n < config.count; ++n) {
      const auto& rule = config.rules[n];
      if (!strcmp(rule.source, source)) return true;
      // A reserve remains a dependency even while the primary is healthy.
      if (rule.sourcePolicy) {
        const auto& policy = *rule.sourcePolicy;
        for (unsigned i = 0; i < policy.count; ++i)
          if (!strcmp(policy.sources[i], source)) return true;
      }
    }
    return false;
  };
  for (const auto& fan : fanPorts) if (references(fan.automation)) return true;
  for (const auto& d : devices) if (d.profile && references(d.automation)) return true;
  return false;
}
static Preferences settings;
static bool storage = false, configOk = false, eventsOk = false;
static uint32_t revision = 0;
static bool fingerprintReady = false;
static uint32_t cachedFingerprint = 0;
static float requested[Count] = {};
// Reason a due pulse was blocked during the current equipment pass.
static const char* pulseBlock[Count] = {};
static_assert(LocalDeviceCount == Count + 2, "Local device slots must include both PWM fans");
static constexpr uint32_t OverrideMs = 15 * 60 * 1000;
struct Override {
  bool active = false;
  uint8_t percent = 0;
  uint32_t startedAt = 0;
};
static Override overrides[LocalDeviceCount];
static bool clockLossArmed[LocalDeviceCount] = {};
static void clearTemporaryOperation() {
  for (auto& slot : overrides) slot = {};
  for (auto& armed : clockLossArmed) armed = false;
  for (auto& block : pulseBlock) block = nullptr;
}
static unsigned overrideRemaining(unsigned index) {
  const auto& entry = overrides[index];
  const uint32_t age = millis() - entry.startedAt;
  return entry.active && age < OverrideMs ? OverrideMs - age : 0;
}

static Ledger ledger;
static PlanLedger planLedger;
static PulseGuard pulseGuard(unsigned i) {
  auto guard = portGuard(planLedger, devices[i].output);
  guard.include(planLedger.token[i], planLedger.last[i].recordedAt);
  return guard;
}
// UTC survives a restart. Within this boot, an RTC adjustment must not
// shorten the off interval, even if the assignment or cooldown changes.
static int64_t slotStoppedUs[Count] = {}, portStoppedUs[3] = {};
static uint32_t cooldownRemaining(unsigned i, uint32_t recordedAt, uint32_t epoch) {
  const auto& d = devices[i];
  const auto seconds = d.automation.cooldownSeconds;
  const auto elapsed = epoch >= recordedAt ? epoch - recordedAt : 0;
  const uint32_t calendarLeft = recordedAt && elapsed < seconds ? seconds - elapsed : 0;
  const int64_t stopped = std::max(slotStoppedUs[i], portStoppedUs[d.output]);
  if (!stopped) return calendarLeft;
  const int64_t elapsedUs = esp_timer_get_time() - stopped;
  if (elapsedUs <= 0) return seconds;
  const int64_t elapsedSeconds = elapsedUs / 1000000;
  if (elapsedSeconds >= seconds) return calendarLeft;
  return std::max(calendarLeft, seconds - uint32_t(elapsedSeconds));
}
static bool plansOk = true, activeRuns[Count] = {};
static uint32_t activeAt[Count] = {};

// Charge the physical switch port so reordering equipment slots cannot refill it.
struct PumpBudget {
  struct Port {
    uint32_t day = 0, reservedMs = 0;
  };
  uint32_t version = 1;
  Port ports[3] = {};
  uint32_t checksum = 0;
};
static PumpBudget pumpBudget;
static bool budgetReady = false, budgetPresent = false;

// Keep the second journal copy off the control task stack. Allocate before
// writing so allocation failure cannot change the persisted reservation.
using founderStorage::StorageWrite;
template <typename T>
static StorageWrite writeReservation(const char* key, const T& next) {
  return founderStorage::writeVerified(settings, key, &next, sizeof(next));
}
static StorageWrite writeConfiguration(const String& bytes) {
  const auto result = founderStorage::writeVerified(settings, "configuration", bytes.c_str(), bytes.length());
  if (result == StorageWrite::Unverified) {
    configOk = false;
    fingerprintReady = false;
  }
  return result;
}
static bool storedKeyPresent(const char* key, bool& valid) {
  if (!storage) return false;
  const auto state = founderStorage::probeKey(settings, key);
  if (state == founderStorage::KeyState::Inconsistent) valid = false;
  return state == founderStorage::KeyState::Present;
}
// A missing journal is a factory default only until its first use. Persist a
// separate, write-once marker after verifying the journal and before driving
// any output. A power cut between the writes leaves a valid legacy journal.
struct JournalPresence {
  const char* key;
  uint32_t signature;
  bool marked;

  bool loadMarker() {
    marked = false;
    if (!storage) return false;
    bool valid = true;
    if (storedKeyPresent(key, valid)) {
      uint32_t marker[2];
      if (settings.getBytesLength(key) != sizeof(marker) ||
          settings.getBytes(key, marker, sizeof(marker)) != sizeof(marker) ||
          marker[0] != signature || marker[1] != ~signature) return false;
      marked = true;
    }
    return valid;
  }

  bool present(const char* journal, bool& valid) {
    valid = loadMarker();
    if (!valid) return false;
    const bool found = storedKeyPresent(journal, valid);
    if (marked && !found) valid = false;
    return found;
  }

  bool confirm() {
    if (marked) return true;
    const uint32_t marker[] = {signature, ~signature};
    uint8_t saved[sizeof(marker)];
    marked = founderStorage::writeWithBuffer(settings, key, marker, sizeof(marker), saved) ==
             StorageWrite::Confirmed;
    return marked;
  }
};
static JournalPresence manualPresence{"events-used", 0x45565431U, false};
static JournalPresence schedulePresence{"plan-used", 0x504C4E31U, false};

static JournalPresence budgetPresence{"budget-used", 0x42444731U, false};

static bool saveBudget(PumpBudget next) {
  next.checksum = founderStorage::bytesChecksum(&next, offsetof(PumpBudget, checksum));
  if (writeReservation("pump-budget", next) != StorageWrite::Confirmed || !budgetPresence.confirm()) {
    budgetReady = false;
    return false;
  }
  pumpBudget = next;
  budgetPresent = true;
  return true;
}
static bool loadBudget() {
  pumpBudget = {};
  budgetReady = budgetPresence.loadMarker();
  budgetPresent = budgetReady && storedKeyPresent("pump-budget", budgetReady);
  if (!budgetReady) return false;
  if (!budgetPresent) {
    // A removed limit must not turn a lost reservation into a fresh allowance.
    // Keep the existing paused repair path for a confirmed missing record.
    budgetReady = !budgetPresence.marked && !usesBudget(devices);
    return true;
  }
  const auto length = settings.getBytesLength("pump-budget");
  // A short record can still carry a complete version tag. Read its bytes
  // before authorizing repair so a newer format or failed read stays intact.
  if (length == 0 || length > sizeof(pumpBudget) ||
      settings.getBytes("pump-budget", &pumpBudget, length) != length ||
      (length >= sizeof(pumpBudget.version) && pumpBudget.version > 1)) {
    budgetReady = false;
    return false;
  }
  if (length != sizeof(pumpBudget) || pumpBudget.version != 1 ||
      pumpBudget.checksum != founderStorage::bytesChecksum(&pumpBudget, offsetof(PumpBudget, checksum))) {
    pumpBudget = {};  // Repair cannot rely on any dates from a partial or unchecked record.
    budgetReady = false;
    return true;
  }
  budgetReady = true;
  for (const auto& port : pumpBudget.ports) {
    // Unused ports have two zeros. A partial pair would silently refill the daily allowance.
    if (port.day > LastBudgetDay || port.reservedMs > DayMs ||
        (port.day == 0) != (port.reservedMs == 0)) budgetReady = false;
  }
  if (budgetReady && !budgetPresence.confirm()) {
    budgetReady = false;
    return false;
  }
  return true;
}
bool pumpBudgetRepairNeeded() {
  return storage && configOk && !budgetReady;
}

bool repairPumpBudget(JsonVariantConst expectedRevision, uint32_t epoch, String& message) {
  if (!storage || !configOk || !expectedRevision.is<uint32_t>() || expectedRevision.as<uint32_t>() != revision) {
    message = "Reload the equipment configuration before repairing the pump budget";
    return false;
  }
  if (!epoch) {
    message = "Pump budget repair requires valid time";
    return false;
  }
  if (budgetReady) {
    message = "Pump budget ready";
    return true;
  }
  if (!loadBudget()) {
    message = "Pump budget unreadable or uses an unsupported format";
    return false;
  }
  if (budgetReady && budgetPresent) {
    message = "Stored pump reservations recovered";
    return true;
  }
  PumpBudget replacement = pumpBudget;
  const uint32_t today = epoch / 86400;
  for (auto& port : replacement.ports) {
    if (port.day < today || port.day > LastBudgetDay) port.day = today;
    port.reservedMs = DayMs;
  }
  if (!saveBudget(replacement)) {
    message = "Pump budget repair was not saved";
    return false;
  }
  budgetReady = true;
  message = "Pump budget repaired; all switch ports reserved through the current UTC day";
  return true;
}

struct BudgetBlock {
  const char* code;
  const char* message;
};
static const BudgetBlock* budgetBlocker(const Device& device, uint32_t runtime, uint32_t epoch) {
  static constexpr BudgetBlock storage{"PUMP_BUDGET_STORAGE", "Pump runtime budget storage unavailable"};
  static constexpr BudgetBlock time{"PUMP_BUDGET_CLOCK", "Pump runtime budget requires valid time"};
  static constexpr BudgetBlock limit{"PUMP_DAILY_LIMIT", "Pump daily runtime limit reached"};
  if (!device.dailyLimitMs) return nullptr;
  if (!budgetReady || !budgetPresent) return &storage;
  const auto& port = pumpBudget.ports[device.output];
  const auto day = epoch / 86400;
  if (!epoch || day < port.day) return &time;
  const auto used = day == port.day ? port.reservedMs : 0;
  if (used >= device.dailyLimitMs || runtime > device.dailyLimitMs - used)
    return &limit;
  return nullptr;
}
static bool chargeBudget(const Device& device, uint32_t runtime, uint32_t epoch) {
  if (!device.dailyLimitMs) return true;
  PumpBudget next = pumpBudget;
  auto& port = next.ports[device.output];
  const auto day = epoch / 86400;
  port.reservedMs = (port.day == day ? port.reservedMs : 0) + runtime;
  port.day = day;
  return saveBudget(next);
}
static bool savePlanLedger(PlanLedger next) {
  const size_t length = preparePlanLedger(planLedger, next);
  if (founderStorage::writeVerified(settings, "plan-ledger", &next, length) != StorageWrite::Confirmed ||
      !schedulePresence.confirm()) {
    plansOk = false;
    return false;
  }
  planLedger = next;
  return true;
}

static bool finishRun(unsigned i, RunState state, uint32_t epoch) {
  PlanLedger next = planLedger;
  auto& record = next.last[i];
  record.state = unsigned(state);
  if (epoch > record.recordedAt) {
    record.recordedAt = epoch;
  }
  const uint32_t elapsed = uint32_t(millis() - activeAt[i]);
  record.elapsedMs = elapsed < record.requestedMs ? elapsed : record.requestedMs;
  slotStoppedUs[i] = portStoppedUs[record.output] = esp_timer_get_time();
  activeRuns[i] = false;
  return savePlanLedger(next);
}

static void apply(const Device (&next)[Count]) {
  int8_t owners[5] = {-1, -1, -1, -1, -1};
  bool pulse[5] = {};
  unsigned leds = 0;
  for (unsigned i = 0; i < Count; ++i) {
    if (next[i].profile) {
      owners[next[i].output] = i;
      pulse[next[i].output] = next[i].profile->timed;
      if (next[i].profile->kind == Kind::PwmLight) leds |= 1U << next[i].output;
      if (next[i].power >= 0) {
        owners[next[i].power] = i;
      }
    }
  }
  founderOutputs::assignOwners(owners, pulse, leds);
  clearTemporaryOperation();
  for (unsigned i = 0; i < Count; ++i) {
    devices[i] = next[i];
    requested[i] = 0;
  }
  for (auto& runtime : ruleRuntime) runtime = {};
}

static bool readStoredConfiguration(JsonDocument& configuration) {
  const size_t size = settings.getBytesLength("configuration");
  if (!size || size > founderAutomation::ConfigMaxBytes) return false;
  std::unique_ptr<char[]> bytes(new (std::nothrow) char[size]);
  if (!bytes || settings.getBytes("configuration", bytes.get(), size) != size) return false;
  return decodeConfiguration(bytes.get(), size, configuration);
}

void begin() {
  fingerprintReady = false;
  founderEvents::begin();
  founderHistory::begin();
  fanManual[0] = fanManual[1] = 0;
  for (unsigned n = 1; n <= 2; ++n) {
    fan_setDemand(n, 0);
  }
  planLedger = PlanLedger{};
  plansOk = true;
  for (unsigned i = 0; i < Count; ++i) {
    activeRuns[i] = false;
  }
  std::unique_ptr<WorkingConfiguration> working(new (std::nothrow) WorkingConfiguration);
  if (!working) {
    storage = configOk = eventsOk = false;
    for (auto& d : devices) {
      d = Device{};
    }
    int8_t owners[5] = {-1, -1, -1, -1, -1};
    bool pulse[5] = {};
    founderOutputs::assignOwners(owners, pulse);
    return;
  }
  auto& initial = working->devices;
  auto& initialFans = working->fans;
  apply(initial);
  revision = 0;
  fanPorts[0] = FanPort{};
  fanPorts[1] = FanPort{};
  for (unsigned n = 0; n < 2; ++n) strcpy(fanPorts[n].name, DefaultFanNames[n]);
  initialFans[0] = fanPorts[0];
  initialFans[1] = fanPorts[1];
  storage = settings.begin("founder-devices", false);
  configOk = storage;
  eventsOk = storage;
  memset(&ledger, 0, sizeof(ledger));
  ledger.schema = 1;
  if (storedKeyPresent("configuration", configOk)) {
    JsonDocument root;
    String error;
    configOk = readStoredConfiguration(root) && supportedConfigurationSchema(root["schema"]) &&
               root["revision"].is<uint32_t>() &&
               parseDevices(root.as<JsonObjectConst>(), initial, error) &&
               parseFans(root.as<JsonObjectConst>(), initialFans, error);
    if (configOk) {
      revision = root["revision"];
    } else {
      for (auto& d : initial) {
        d = Device{};
      }
      apply(initial);
    }
  }
  if (configOk) {
    apply(initial);
    fanPorts[0] = initialFans[0];
    fanPorts[1] = initialFans[1];
  }
  loadBudget();
  if (schedulePresence.present("plan-ledger", plansOk)) {
    bool rewrite = false;
    const size_t length = settings.getBytesLength("plan-ledger");
    if (length == sizeof(LegacyPlanLedger)) {
      LegacyPlanLedger old;
      plansOk = settings.getBytes("plan-ledger", &old, sizeof(old)) == sizeof(old) &&
                migratePlanLedger(old, planLedger);
      rewrite = plansOk;
    } else {
      PlanLedger saved;
      plansOk = (length == SlotLedgerSize || length == sizeof(saved)) &&
                settings.getBytes("plan-ledger", &saved, length) == length && validPlanLedger(saved, length);
      if (plansOk) planLedger = saved;
    }
    if (plansOk) {
      for (auto& r : planLedger.last) {
        if (r.state == unsigned(RunState::Reserved) || r.state == unsigned(RunState::Started)) {
          // Start-before-power-loss cannot prove a full run. Never report completion.
          r.state = unsigned(RunState::InterruptedUnknown);
          if (isTimeSynced() && getEpochSeconds() > r.recordedAt) {
            r.recordedAt = getEpochSeconds();
          }
          rewrite = true;
        }
      }
      if (rewrite) {
        savePlanLedger(planLedger);
      } else {
        plansOk = schedulePresence.confirm();
      }
    }
  }
  if (manualPresence.present("events", eventsOk)) {
    Ledger saved;
    eventsOk = settings.getBytesLength("events") == sizeof(saved) &&
               settings.getBytes("events", &saved, sizeof(saved)) == sizeof(saved) &&
               validEventLedger(saved) && manualPresence.confirm();
    if (eventsOk) {
      ledger = saved;
    }
  }
}
bool fanEnabled(unsigned fan) {
  return fan >= 1 && fan <= 2 && fanPorts[fan - 1].enabled && settingsReady();
}
bool hasAssignments() {
  if (fanPorts[0].enabled || fanPorts[1].enabled) {
    return true;
  }
  for (const auto& d : devices) {
    if (d.profile) {
      return true;
    }
  }
  return false;
}
bool settingsReady() {
  return storage && configOk && eventsOk && plansOk;
}
void appendStorageChecks(JsonObject checks) {
  checks["storage"] = storage;
  if (!storage) return;
  checks["configuration"] = configOk;
  checks["manual_events"] = eventsOk;
  checks["scheduled_runs"] = plansOk;
  // Whether a missing budget is valid depends on a readable assignment.
  if (configOk) checks["pump_budget"] = budgetReady;
}
bool requiresExtendedPlanLedger() { return planLedger.schema == 3; }
void appendPumpRecords(JsonObject records) {
  // Compare the last verified bytes without exposing names, events or
  // timestamps. Keep an unreadable journal distinct from an unused one.
  const auto add = [&](const char* key, bool ready, bool present, uint32_t schema, uint32_t checksum) {
    if (!storage || !ready) {
      records[key] = nullptr;
      return;
    }
    auto pair = records[key].to<JsonArray>();
    pair.add(present ? schema : 0U);
    pair.add(present ? checksum : 0U);
  };
  add("manual_events", eventsOk, manualPresence.marked, ledger.schema, ledger.checksum);
  add("scheduled_runs", plansOk, schedulePresence.marked, planLedger.schema,
      planLedger.schema == 3 ? planLedger.extendedChecksum : planLedger.checksum);
  add("pump_budget", configOk && budgetReady, budgetPresent, pumpBudget.version, pumpBudget.checksum);
}

bool buildBackupConfiguration(JsonObject config) {
  if (!storage || !configOk || config.isNull()) return false;
  appendConfiguration(devices, fanPorts, revision, config);
  if (measureJson(config) > founderAutomation::ConfigMaxBytes) return false;
  const auto equipment = config["equipment"].as<JsonArray>();
  for (JsonObject e : equipment) {
    if (e["plan"].is<JsonObject>()) {
      e["plan"].as<JsonObject>().remove("since_token");
    }
  }
  return true;
}
bool releaseFingerprint(uint32_t& value) {
  if (!fingerprintReady) {
    JsonDocument doc;
    // The portable configuration omits run-time pulse cursors. Those may advance
    // while waiting for the first valid clock after release.
    if (!buildBackupConfiguration(doc.to<JsonObject>()) || doc.overflowed()) return false;
    founderStorage::ChecksumWriter hash;
    if (!serializeJson(doc, hash)) return false;
    cachedFingerprint = hash.value;
    fingerprintReady = true;
  }
  value = cachedFingerprint;
  return true;
}
bool backup(String& output) {
  JsonDocument root;
  root["format"] = "grova-core-equipment";
  root["version"] = 1;
  root["hardware_profile"] = GROVA_BOARD_PROFILE_ID;
  root["firmware_version"] = GROVA_FIRMWARE_VERSION;
  if (isTimeSynced()) {
    root["created_at_s"] = getEpochSeconds();
  } else {
    root["created_at_s"] = nullptr;
  }
  if (!buildBackupConfiguration(root["configuration"].to<JsonObject>())) return false;
  return founderJson::writeBoundedObject(output, root, BackupMaxBytes);
}
struct DraftPreview;
static bool processConfiguration(JsonObjectConst request, String& message, bool validateOnly,
                                 bool restoringBackup, DraftPreview* preview,
                                 founderStorage::RestoreSize* estimate = nullptr, JsonObject previewReply = {});

bool restoreBackup(JsonObjectConst request, String& message, bool validateOnly, founderStorage::RestoreSize* estimate,
                   JsonObject previewReply) {
  const auto b = request["backup"];
  const auto c = b["configuration"];
  if (!request["expected_revision"].is<uint32_t>() || !b.is<JsonObjectConst>() ||
      b["format"].as<JsonString>() != "grova-core-equipment" ||
      !b["version"].is<unsigned>() || b["version"].as<unsigned>() != 1 ||
      b["hardware_profile"].as<JsonString>() != GROVA_BOARD_PROFILE_ID ||
      !founderJson::allowedKeys(b.as<JsonObjectConst>(), {"format", "version", "hardware_profile", "firmware_version",
                                                         "created_at_s", "configuration"}) ||
      (!b["created_at_s"].isNull() && !b["created_at_s"].is<uint32_t>()) ||
      (!b["firmware_version"].isUnbound() && !completeText(b["firmware_version"])) ||
      !c.is<JsonObjectConst>() ||
      !founderJson::allowedKeys(c.as<JsonObjectConst>(), {"schema", "revision", "equipment", "fan_ports", "start_plans"}) ||
      (!c["revision"].isUnbound() && !c["revision"].is<uint32_t>()) ||
      !supportedConfigurationSchema(c["schema"]) ||
      !c["fan_ports"].is<JsonArrayConst>()) {
    message = "Invalid backup format, version or hardware profile";
    return false;
  }
  JsonDocument next;
  next["expected_revision"] = request["expected_revision"];
  next["schema"] = c["schema"];
  next["equipment"].set(c["equipment"]);
  next["fan_ports"].set(c["fan_ports"]);
  if (next.overflowed()) {
    message = "Not enough memory for backup";
    return false;
  }
  return processConfiguration(next.as<JsonObjectConst>(), message, validateOnly, true, nullptr, estimate, previewReply);
}
struct MissingReference {
  const founderAutomation::Rule* rule = nullptr;
  bool sensorMissing = false;
};
static unsigned countMissingNamedSignals(const founderAutomation::Config& config, MissingReference* issue = nullptr) {
  unsigned missing = 0;
  for (unsigned n = 0; n < config.count; ++n) {
    const auto& rule = config.rules[n];
    if (founderVirtualSensors::isNamedSource(rule.source) &&
        !founderAutomation::knowsNamedSignal(rule.signal, rule.source)) {
      if (issue && !issue->sensorMissing) {
        // Restore absent sensors first, even if an earlier rule lacks only a quantity.
        issue->sensorMissing = founderVirtualSensors::sourceMissingFromRegistry(rule.source);
        if (issue->sensorMissing || !issue->rule) issue->rule = &rule;
      }
      ++missing;
    }
  }
  return missing;
}
static unsigned countUnsupportedPhysicalReferences(const founderAutomation::Config& config);

// Validate proposed settings separately from decoding an installed configuration.
// Old devices must still boot with their saved rules after an upgrade.
static bool inputsWithinRange(const founderAutomation::Rule& rule, const char* source) {
  const auto* bounds = physicalSignals::inputRange(source, founderAutomation::physicalSignalId(rule.signal));
  if (!bounds) return true;
  const auto valid = [bounds](float v) { return v >= bounds->minimum && v <= bounds->maximum; };
  if (!valid(rule.target) || (rule.hasMinimum && !valid(rule.minimum)) ||
      (rule.hasMaximum && !valid(rule.maximum))) return false;
  for (unsigned n = 0; n < rule.curveCount; ++n) {
    if (!valid(rule.curve[n].input)) return false;
  }
  return true;
}

static const char* ruleInputIssue(const founderAutomation::Config& config) {
  constexpr auto rangeError = "Rule target, limit or curve input outside sensor range";
  for (unsigned i = 0; i < config.count; ++i) {
    const auto& rule = config.rules[i];
    if (rule.sourcePolicy) {
      const auto& policy = *rule.sourcePolicy;
      if (const auto* issue = founderAutomation::quorumIssue(policy)) return issue;
      for (unsigned n = 0; n < policy.count; ++n) {
        if (!inputsWithinRange(rule, policy.sources[n])) return rangeError;
      }
    } else if (!inputsWithinRange(rule, rule.source)) return rangeError;
  }
  return nullptr;
}

static constexpr size_t MaxAutomationPreviewBytes = 32 * 1024;

static int writeAutomationPreview(unsigned slot, const founderAutomation::Config& config,
                                  founderAutomation::State simulationState, bool analog, bool timed,
                                  String& output, JsonArrayConst inputs = {}, JsonObjectConst expression = {}) {
  for (unsigned i = 0; i < inputs.size(); ++i) {
    const auto value = inputs[i];
    if (value.isNull()) continue;
    if (!value.is<float>() || !isfinite(value.as<float>()) || fabsf(value.as<float>()) > 1e9f) {
      output = "Invalid test reading";
      return 400;
    }
    for (unsigned j = 0; j < i; ++j) {
      if (!inputs[j].isNull() && config.rules[i].signal == config.rules[j].signal &&
          !strcmp(config.rules[i].source, config.rules[j].source) &&
          value.as<float>() != inputs[j].as<float>()) {
        output = "Conflicting test readings for one signal";
        return 400;
      }
    }
  }
  const founderAutomation::ReadingAt live{uint32_t(millis())};
  const auto read = [&](unsigned signal, const char* source) -> founderAutomation::Reading {
    for (unsigned i = 0; i < inputs.size(); ++i) {
      if (!inputs[i].isNull() && config.rules[i].signal == signal && !strcmp(config.rules[i].source, source)) {
        return {inputs[i].as<float>(), true, 0, !founderMqttInputs::isSource(source)};
      }
    }
    return live(signal, source);
  };
  auto decision = founderAutomation::evaluate(config, simulationState, live.now, analog, read);
  const auto epoch = getEpochSeconds();
  const auto localTime = founderAutomation::conditionTimeAt(epoch);
  JsonDocument document;
  auto row = document.to<JsonObject>();
  founderAutomation::ConditionTrace configuredTrace;
  configuredTrace.evidenceOwner = row;
  founderAutomation::applyConfiguredCondition(config, decision, localTime, &configuredTrace);
  document["slot"] = slot;
  document["simulation"] = true;
  document["equipment_revision"] = revision;
  document["timed"] = timed;
  document["has_test_readings"] = false;
  for (const auto value : inputs) {
    if (!value.isNull()) document["has_test_readings"] = true;
  }
  if (config.condition.count) {
    founderAutomation::appendCalendarPreview(row, config.condition, config, decision, epoch, decision.conditionResult);
    auto results = row["configured_condition_nodes"].to<JsonArray>();
    for (unsigned n = 0; n < config.condition.count; ++n) {
      results.add(founderAutomation::conditionLabel(configuredTrace.results[n]));
    }
  }
  if (!expression.isNull()) {
    founderAutomation::Condition compiled;
    if (!founderAutomation::parseCondition(expression, config, compiled)) {
      output = "Invalid preview condition";
      return 400;
    }
    auto condition = row["condition"].to<JsonObject>();
    founderAutomation::ConditionTrace trace;
    trace.evidenceOwner = condition;
    const auto truth = founderAutomation::evaluateCondition(compiled, config, decision, localTime, &trace);
    auto results = condition["nodes"].to<JsonArray>();
    for (unsigned n = 0; n < compiled.count; ++n) results.add(founderAutomation::conditionLabel(trace.results[n]));
    condition["result"] = founderAutomation::conditionLabel(truth);
    founderAutomation::appendCalendarPreview(condition, compiled, config, decision, epoch, truth);
    founderAutomation::appendCondition(condition["expression"].to<JsonObject>(), compiled);
    if (truth == founderAutomation::ConditionResult::Unknown) condition["gated_demand_percent"] = nullptr;
    else condition["gated_demand_percent"] = truth == founderAutomation::ConditionResult::True ? decision.percent : 0;
  }
  founderAutomation::appendDecision(row, decision, config);
  // This is a demand preview. Operational interlocks are not evaluated.
  document["automation_status"].as<JsonObject>().remove("execution_block");
  if (!founderJson::writeBoundedObject(output, document, MaxAutomationPreviewBytes)) {
    output = static_cast<const char*>(nullptr);
    return 503;
  }
  return 200;
}

struct DraftPreview {
  unsigned slot;
  JsonArrayConst inputs;
  unsigned replayMinutes;
  unsigned replayRulePriority;
  JsonObjectConst expression;
  bool temperaturePreview;
  int code;
};

static uint32_t pulseBaseline(const Device& old, const Device& next, uint32_t now) {
  const auto& before = old.plan;
  const auto& after = next.plan;
  if (old.profile != next.profile || old.output != next.output || old.maxRuntime != next.maxRuntime ||
      before.enabled != after.enabled || before.count != after.count ||
      !founderSchedule::same(before.interval, after.interval)) return now;
  for (unsigned n = 0; n < after.count; ++n) {
    if (before.slots[n].start != after.slots[n].start ||
        before.slots[n].runtimeMs != after.slots[n].runtimeMs) return now;
  }
  // Expanding the catch-up window must not newly authorize an earlier dose.
  // Keep a later baseline after clock rollback, including the waiting sentinel.
  return after.catchUpMinutes > before.catchUpMinutes ? std::max(before.sinceToken, now) : before.sinceToken;
}

static bool processConfiguration(JsonObjectConst request, String& message, bool validateOnly,
                                 bool restoringBackup, DraftPreview* preview,
                                 founderStorage::RestoreSize* estimate, JsonObject previewReply) {
  if (!storage || (!validateOnly && !restMode_isEnabled())) {
    message = "Device assignment requires Rest and available storage";
    return false;
  }
  if (!request["expected_revision"].isUnbound() &&
      (!request["expected_revision"].is<uint32_t>() ||
       request["expected_revision"].as<uint32_t>() != revision)) {
    message = "Configuration changed; reload assignments before saving";
    return false;
  }
  if (revision == UINT32_MAX) {
    message = "Configuration revision exhausted";
    return false;
  }
  std::unique_ptr<WorkingConfiguration> working(new (std::nothrow) WorkingConfiguration);
  if (!working) {
    message = "Not enough memory for device configuration";
    return false;
  }
  auto& next = working->devices;
  auto& nextFans = working->fans;
  nextFans[0] = fanPorts[0];
  nextFans[1] = fanPorts[1];
  if (!parseFans(request, nextFans, message) || !parseDevices(request, next, message)) {
    return false;
  }
  MissingReference issue;
  const char* referenceError = nullptr;
  const auto checkReferences = [&](const founderAutomation::Config& config) {
    const auto missing = countMissingNamedSignals(config, restoringBackup && validateOnly ? &issue : nullptr);
    if (referenceError) return;
    if (missing) referenceError = "The selected virtual signal is not configured on this controller";
    else if (restoringBackup && countUnsupportedPhysicalReferences(config)) {
      referenceError = "Unsupported physical rule reference in device backup";
    } else referenceError = ruleInputIssue(config);
  };
  for (const auto& fan : nextFans) checkReferences(fan.automation);
  for (const auto& device : next) {
    if (device.profile) checkReferences(device.automation);
  }
  if (issue.rule && !previewReply.isNull()) {
    uint32_t fingerprint;
    if (founderVirtualSensors::releaseFingerprint(fingerprint)) {
      auto detail = previewReply["missing_virtual_reference"].to<JsonObject>();
      detail["kind"] = issue.sensorMissing ? "sensor" : "signal";
      detail["source"] = String(issue.rule->source);
      detail["signal"] = founderAutomation::quantityName(issue.rule->signal);
    }
  }
  if (issue.sensorMissing) {
    message = "Virtueller Sensor fehlt: ";
    message += issue.rule->source;
    message += ". Zuerst die virtuellen Sensoren wiederherstellen, danach die Geräte und Regeln erneut prüfen.";
    return false;
  }
  if (referenceError) {
    message = referenceError;
    return false;
  }
  const auto calendar = founderClock::calendar();
  const uint32_t baseline = calendar.epoch && calendar.dayKey >= 0 && calendar.minute < 1440
                                ? founderSchedule::token(calendar.dayKey, calendar.minute)
                                : UINT32_MAX;
  for (unsigned i = 0; i < Count; ++i) {
    if (next[i].profile && next[i].profile->timed)
      next[i].plan.sinceToken = pulseBaseline(devices[i], next[i], baseline);
  }
  String bytes;
  if (!serializeConfiguration(next, nextFans, revision + 1, bytes)) {
    message = "Device configuration exceeds storage limit";
    return false;
  }
  if (preview) {
    const unsigned slot = preview->slot;
    const auto inputs = preview->inputs;
    const auto expression = preview->expression;
    const auto evaluateDraft = [&](const founderAutomation::Config& config, bool analog, bool timed) {
      if (preview->replayMinutes) {
        const unsigned priority = preview->replayRulePriority;
        if (preview->temperaturePreview &&
            (slot < Count || !analog || timed || priority || config.count != 1 || config.condition.count ||
             !expression.isNull() || config.rules[0].signal != SIGNAL_CLIMATE_TEMPERATURE_C ||
             config.rules[0].sourcePolicy || config.rules[0].curveCount)) {
          message = "Temperature comparison requires a single linear fan rule without a condition or source policy";
          return false;
        }
        if (priority && (priority > config.count || !config.rules[priority - 1].sourcePolicy)) {
          message = "Selected replay rule requires an assigned source policy";
          return false;
        }
        founderAutomation::Condition condition;
        if (!expression.isNull() && !founderAutomation::parseCondition(expression, config, condition)) {
          message = "Invalid preview condition";
          return false;
        }
        JsonDocument replay;
        replay["slot"] = slot;
        replay["simulation"] = true;
        replay["equipment_revision"] = revision;
        replay["timed"] = timed;
        founderHistory::appendAutomationReplay(replay["history_replay"].to<JsonObject>(), config,
                                               analog, preview->replayMinutes, condition, priority,
                                               preview->temperaturePreview);
        if (!founderJson::writeBoundedObject(message, replay, MaxAutomationPreviewBytes)) {
          message = "History replay unavailable";
          preview->code = 503;
          return false;
        }
        return true;
      }
      if (!inputs.isNull() && inputs.size() != config.count) {
        message = "Provide one test reading or null per rule";
        return false;
      }
      preview->code = writeAutomationPreview(slot, config, {}, analog, timed, message, inputs, expression);
      return preview->code == 200;
    };
    if (slot < Count) {
      const auto& d = next[slot];
      if (d.profile && d.automatic) {
        return evaluateDraft(d.automation, d.profile->analog, d.profile->timed);
      }
    } else {
      const auto& f = nextFans[slot - Count];
      if (f.enabled && f.automatic) {
        return evaluateDraft(f.automation, true, false);
      }
    }
    message = "No automatic device in the draft slot";
    return false;
  }
  if (usesBudget(next) && !budgetReady) {
    message = "Pump runtime budget storage unavailable";
    return false;
  }
  const bool firstBudget = !budgetPresent && usesBudget(next);
  // A first limit creates two separate blobs before the assignment.
  // Each needs its own index and chunk header.
  founderStorage::RestoreSize required;
  required.recordBytes = bytes.length();
  if (firstBudget) {
    required.initialBudgetEntries = founderStorage::minimumBlobEntries(sizeof(PumpBudget)) +
                                    founderStorage::minimumBlobEntries(sizeof(uint32_t[2]));
  }
  if (validateOnly) {
    if (estimate) *estimate = required;
    message = "Configuration validated";
    return true;
  }
  if (firstBudget && !required.fits()) {
    message = "Insufficient or unknown NVS space for initial pump budget and equipment";
    return false;
  }
  if (firstBudget && !saveBudget(PumpBudget{})) {
    message = "Pump runtime budget storage unavailable";
    return false;
  }
  const auto stored = writeConfiguration(bytes);
  if (stored != StorageWrite::Confirmed) {
    message = stored == StorageWrite::Unverified
                  ? "Device assignment could not be verified; remain paused and save again"
                  : "Device assignment was not saved; previous assignment remains";
    return false;
  }
  fingerprintReady = false;
  apply(next);
  fanManual[0] = fanManual[1] = 0;
  fan_setDemand(1, 0);
  fan_setDemand(2, 0);
  fanPorts[0] = nextFans[0];
  fanPorts[1] = nextFans[1];
  ++revision;
  founderEvents::configuration(revision);
  configOk = true;
  message = "Device assignment saved; all outputs off";
  return true;
}
static bool eventAvailable(unsigned i, const char* event) {
  if (!eventsOk || !cleanText(event, 47)) {
    return false;
  }
  for (const auto& a : ledger.actions) {
    if (a.slot == i && !strcmp(a.id, event)) {
      return false;
    }
  }
  return true;
}
static bool reserve(unsigned i, const char* event) {
  if (!eventAvailable(i, event)) return false;
  Ledger next = ledger;
  auto& action = next.actions[next.next];
  memset(&action, 0, sizeof(action));
  strcpy(action.id, event);
  action.slot = i;
  next.next = (next.next + 1) % 16;
  next.checksum = eventChecksum(next);
  const auto saved = writeReservation("events", next);
  if (saved == StorageWrite::Unverified) eventsOk = false;
  if (saved != StorageWrite::Confirmed) return false;
  eventsOk = manualPresence.confirm();
  if (!eventsOk) return false;
  ledger = next;
  return true;
}
static bool drive(unsigned i, float value) {
  const auto& d = devices[i];
  if (d.power >= 0 && value == 0) {
    bool a = founderOutputs::setDevice(i, d.output, 0);
    bool b = founderOutputs::setDevice(i, d.power, 0);
    return a && b;
  }
  if (d.power >= 0 && !founderOutputs::setDevice(i, d.power, 100)) {
    return false;
  }
  if (!founderOutputs::setDevice(i, d.output, value)) {
    if (d.power >= 0) {
      founderOutputs::setDevice(i, d.power, 0);
    }
    return false;
  }
  return true;
}
static const char* operationBlock() {
  if (founderOutputs::inhibited()) return "OTA";
  if (wifiOTA_requiresSetup() || wifiOTA_isTesting()) return "SETUP";
  if (restMode_isEnabled()) return "REST";
  if (!settingsReady()) return "STORAGE";
  if (!founderOutputs::ready()) return "OUTPUT_INIT";
  return nullptr;
}

static bool manualAllowed() {
  return !operationBlock();
}

static bool setAssignedLevel(unsigned i, float percent) {
  const bool ok = drive(i, percent);
  if (ok) requested[i] = percent;
  return ok;
}

// Only skip stable 0–10 V demand. Always dispatch OFF and leave LED ramps
// alone: a ramp can cross a new setpoint while aiming at a different one.
static bool steadyAnalogLevel(unsigned i, unsigned percent) {
  const auto& d = devices[i];
  return percent && d.profile && d.profile->analog && requested[i] == percent &&
         founderOutputs::applied(d.output) == percent &&
         (d.power < 0 || founderOutputs::applied(d.power) == 100);
}

bool stopLocalTimed(unsigned index) {
  if (index >= Count || !devices[index].profile || !devices[index].profile->timed ||
      (devices[index].automatic || devices[index].plan.enabled)) {
    return false;
  }
  return setAssignedLevel(index, 0);
}

bool configure(JsonObjectConst request, String& message, bool validateOnly, bool restoringBackup,
               founderStorage::RestoreSize* estimate) {
  return processConfiguration(request, message, validateOnly, restoringBackup, nullptr, estimate);
}

bool resetAssignments(uint32_t expectedRevision, String& message) {
  // Reuse the verified configuration write. Journals, runtime budgets
  // and channel policies stay in their own stores.
  JsonDocument blank;
  blank["expected_revision"] = expectedRevision;
  blank["equipment"].to<JsonArray>();
  auto fans = blank["fan_ports"].to<JsonArray>();
  for (const auto* name : DefaultFanNames) {
    auto fan = fans.add<JsonObject>();
    fan["enabled"] = false;
    fan["name"] = name;
  }
  if (blank.overflowed()) {
    message = "Not enough memory for device reset";
    return false;
  }
  return configure(blank.as<JsonObjectConst>(), message);
}

int previewAutomationDraft(const String& body, String& output) {
  String message;
  int code = 400;
  JsonDocument request;
  if (body.length() > founderAutomation::ConfigMaxBytes) {
    message = "Draft exceeds size limit";
    code = 413;
  } else if (!founderJson::readStrictObject(body, request) || !request["slot"].is<unsigned>() ||
             request["slot"].as<unsigned>() >= LocalDeviceCount ||
             !request["configuration"]["expected_revision"].is<uint32_t>() ||
             (!request["test_readings"].isNull() && !request["test_readings"].is<JsonArrayConst>()) ||
             (!request["condition"].isNull() && !request["condition"].is<JsonObjectConst>())) {
    message = "Invalid preview draft";
  } else if (!request["temperature_preview"].isUnbound() &&
             (!request["temperature_preview"].is<bool>() || request["replay_minutes"].isNull())) {
    message = "Temperature comparison requires an explicit boolean and history window";
  } else if (!request["replay_rule_priority"].isUnbound() &&
             (request["replay_minutes"].isNull() || !request["replay_rule_priority"].is<unsigned>() ||
              !request["replay_rule_priority"].as<unsigned>() ||
              request["replay_rule_priority"].as<unsigned>() > founderAutomation::MaxRules)) {
    message = "Select a replay window and a rule priority from one to six";
  } else if (!request["replay_minutes"].isNull() &&
             (!request["replay_minutes"].is<unsigned>() || request["replay_minutes"].as<unsigned>() < 1 ||
              request["replay_minutes"].as<unsigned>() > 60 || !request["test_readings"].isNull())) {
    message = "Replay requires a 1 to 60 minute window without test readings";
  } else {
    DraftPreview preview{request["slot"].as<unsigned>(), request["test_readings"].as<JsonArrayConst>(),
                         request["replay_minutes"].as<unsigned>(), request["replay_rule_priority"].as<unsigned>(),
                         request["condition"].as<JsonObjectConst>(), request["temperature_preview"] | false, 400};
    if (processConfiguration(request["configuration"].as<JsonObjectConst>(), message, true, false, &preview)) {
      output = std::move(message);
      return 200;
    }
    code = preview.code;
  }
  JsonDocument error;
  error["message"] = message.length() ? message : "Automation preview unavailable";
  error["error"] = code == 503 ? "AUTOMATION_UNAVAILABLE" :
                   code == 413 ? "REQUEST_BODY_TOO_LARGE" : "AUTOMATION_VALIDATION";
  if (founderJson::writeBoundedObject(output, error, MaxAutomationPreviewBytes)) return code;
  output = static_cast<const char*>(nullptr);
  return 503;
}

static const char* pulseBlocker(unsigned i, unsigned runtime, uint32_t epoch) {
  const auto& d = devices[i];
  if (!runtime || runtime > d.maxRuntime || startupRemaining(d.profile->startupLockMs) ||
      founderOutputs::applied(d.output) > 0 || !founderOutputs::ready()) {
    return "Runtime, startup lock or already running protection";
  }
  const auto* blocker = budgetBlocker(d, runtime, epoch);
  return blocker ? blocker->message : nullptr;
}

// Reservations can block on storage. A deadline is still exclusive at
// driver dispatch and a daily charge only covers the original UTC day.
static bool pulseClockValid(const Device& device, uint32_t reservedAt, uint32_t expiry, uint32_t now) {
  if (!reservedAt || now < reservedAt || !commandDeadlineAllows(expiry, now != 0, now)) return false;
  return !device.dailyLimitMs || now / 86400 == reservedAt / 86400;
}

static bool occurrenceStillDue(const Device& device, uint32_t reservedAt, uint32_t token) {
  const auto now = founderClock::calendar();
  if (!pulseClockValid(device, reservedAt, 0, now.epoch) || now.minute >= 1440 || now.dayKey < 0) return false;
  if (device.automatic) {
    // Conditions and cooldown were evaluated for this particular minute.
    return now.epoch / 60 == reservedAt / 60 && founderSchedule::token(now.dayKey, now.minute) == token;
  }
  // A different occurrence must go through its own reservation even if
  // the old one is still inside its catch-up window.
  const auto due = founderSchedule::latest(device.plan, now.dayKey, now.minute);
  return due.token == token && due.ageMinutes <= device.plan.catchUpMinutes;
}

static bool startManualPulse(unsigned i, unsigned runtime, const char* event, String& message,
                             uint32_t commandEpoch, uint32_t expiry) {
  const auto& d = devices[i];
  const auto epoch = expiry ? commandEpoch : (d.dailyLimitMs ? founderClock::epoch() : 0);
  if (const char* blocker = pulseBlocker(i, runtime, epoch)) {
    message = blocker;
    return false;
  }
  // Reserve durably BEFORE energizing. A later failed start consumes the event.
  if (!reserve(i, event)) {
    message = "Event already reserved or storage write failed";
    return false;
  }
  if (!chargeBudget(d, runtime, epoch)) {
    message = "Pump runtime budget write failed";
    return false;
  }
  if ((expiry || d.dailyLimitMs) && !pulseClockValid(d, epoch, expiry, founderClock::epoch())) {
    message = "Pulse deadline or budget day no longer valid. Event remains consumed";
    return false;
  }
  const bool ok = founderOutputs::pulseDevice(i, d.output, runtime);
  if (ok) requested[i] = 100;
  message = ok ? "Timed device started" : "Timed start rejected; event remains consumed";
  return ok;
}

bool validDeviceId(JsonVariantConst id) {
  return slot(completeText(id)) >= 0;
}

bool validPulseFields(JsonObjectConst request) {
  return request["runtime_ms"].is<unsigned>() && request["runtime_ms"].as<unsigned>() > 0 &&
         cleanText(completeText(request["event_id"]), sizeof(Action::id) - 1);
}

bool operate(JsonObjectConst request, String& message, uint32_t commandEpoch, bool remote) {
  const char* id = completeText(request["id"]);
  if (!id) {
    message = "Missing device id";
    return false;
  }
  const int i = slot(id);
  if (i < 0 || !devices[i].profile) {
    message = "Device is not configured";
    return false;
  }
  const auto& d = devices[i];
  const char* cmd = request["cmd"] | "";
  if (d.plan.enabled || d.automatic) {
    message = "Device is automated; choose manual mode or pause automation";
    return false;
  }
  if (!strcmp(cmd, "stop_device")) {
    requested[i] = 0;
    bool ok = drive(i, 0);
    message = ok ? "Device stopped" : "Stop failed";
    return ok;
  }
  if (!manualAllowed()) {
    message = "Device blocked by Rest, provisioning, OTA or storage";
    return false;
  }
  if (!strcmp(cmd, "run_device")) {
    const char* event = completeText(request["event_id"]);
    if (!d.profile->timed || !request["runtime_ms"].is<unsigned>() || !event) {
      message = "Timed device requires runtime_ms and a unique event_id";
      return false;
    }
    return startManualPulse(i, request["runtime_ms"].as<unsigned>(), event, message,
                            commandEpoch, request["expires_at_s"] | 0U);
  }
  if (strcmp(cmd, "set_device") || d.profile->timed) {
    message = "Use timed start/stop for this device";
    return false;
  }
  float value = 0;
  if (d.profile->kind == Kind::PwmLight) {
    // The app has already validated any supplied boot and revision values.
    if (remote || request["boot_session_id"].isUnbound() || request["expected_revision"].isUnbound() ||
        !request["percent"].is<unsigned>() || request["percent"].as<unsigned>() > 100) {
      message = "12V PWM LEDs require a local, revision-bound brightness from 0 to 100";
      return false;
    }
    value = request["percent"].as<unsigned>();
    if (value && founderApp::hasFault()) {
      founderOutputs::serviceLeds(false);
      message = "Controller fault blocks LED brightness";
      return false;
    }
  } else if (d.profile->analog) {
    if (!request["percent"].is<float>()) {
      message = "Analogue device requires percent";
      return false;
    }
    value = request["percent"];
  } else {
    if (!request["state"].is<bool>()) {
      message = "Switched device requires Boolean state";
      return false;
    }
    value = request["state"].as<bool>() ? 100 : 0;
  }
  if (!isfinite(value) || value < 0 || value > 100) {
    message = "Invalid device setpoint";
    return false;
  }
  const bool ok = setAssignedLevel(i, value);
  message = ok ? "Device applied" : "Device output rejected";
  return ok;
}
bool planEnabled(const char* id) {
  int i = slot(id);
  return i >= 0 && devices[i].profile && (devices[i].plan.enabled || devices[i].automatic);
}
bool setFanManual(unsigned fan, unsigned percent) {
  if (fan < 1 || fan > 2 || percent > 100) {
    return false;
  }
  const auto& port = fanPorts[fan - 1];
  if (percent && (!fanEnabled(fan) || port.automatic || port.plan.enabled || restMode_isEnabled() ||
                  !founderOutputs::ready())) {
    return false;
  }
  fanManual[fan - 1] = percent;
  return fan_setDemand(fan, percent);
}
bool fanControlled(unsigned fan) {
  return fan >= 1 && fan <= 2 && (fanPorts[fan - 1].automatic || fanPorts[fan - 1].plan.enabled);
}
bool hasPlans() {
  for (const auto& fan : fanPorts) {
    if (fan.enabled && (fan.plan.enabled || (fan.automatic && fan.automation.count))) {
      return true;
    }
  }
  for (const auto& d : devices) {
    if (d.profile && (d.plan.enabled || (d.automatic && d.automation.count))) {
      return true;
    }
  }
  return false;
}
static LocalMode localMode(bool sensor, const founderSchedule::Plan& plan) {
  return sensor ? LocalMode::Sensor : plan.enabled ? LocalMode::Scheduled : LocalMode::Manual;
}

uint32_t localRevision() {
  return revision;
}

bool fixedRateLoad(unsigned channel, bool flow) {
  if (channel >= 3 || !settingsReady()) return false;
  for (const auto& device : devices) {
    if (device.profile && device.output == int(channel))
      return !device.profile->analog && device.profile->kind != Kind::PwmLight &&
             (!flow || device.profile->timed);
  }
  return false;
}

bool localDevice(unsigned index, LocalDevice& out) {
  if (index >= LocalDeviceCount) {
    return false;
  }
  const unsigned seconds = (overrideRemaining(index) + 999) / 1000;
  if (index < Count) {
    const auto& d = devices[index];
    // The local encoder and action groups do not own the LED setpoint.
    if (!d.profile || d.profile->kind == Kind::PwmLight) return false;
    out = {d.name, localMode(d.automatic, d.plan), d.profile->timed, d.profile->analog,
           unsigned(lroundf(founderOutputs::applied(d.output))), seconds};
    return true;
  }
  const unsigned fan = index - Count;
  if (!fanEnabled(fan + 1)) return false;
  const auto& p = fanPorts[fan];
  out = {p.name, localMode(p.automatic, p.plan), false, true,
         unsigned(fan ? getFan2TargetPercent() : getFanTargetPercent()), seconds};
  return true;
}

int previewAutomation(unsigned slot, String& output) {
  LocalDevice device{};
  if (!localDevice(slot, device) || device.mode != LocalMode::Sensor) {
    output = R"({"message":"No automatic device in this slot","error":"AUTOMATION_NOT_FOUND"})";
    return 404;
  }
  const bool fan = slot >= Count;
  const unsigned index = fan ? slot - Count : slot;
  const auto& config = fan ? fanPorts[index].automation : devices[index].automation;
  const int code = writeAutomationPreview(slot, config, ruleRuntime[slot].state, device.variable, device.timed, output);
  if (code != 200) output = R"({"message":"Automation preview unavailable","error":"AUTOMATION_UNAVAILABLE"})";
  return code;
}

bool canSetLocalLevel(unsigned index, const LocalDevice& device) {
  return index < LocalDeviceCount && manualAllowed() && !device.timed &&
         (index < Count || !fan_getTachoFault(index - Count + 1)) &&
         (device.mode == LocalMode::Manual || isTimeSynced());
}

bool setLocalLevel(unsigned index, unsigned percent) {
  LocalDevice device{};
  if (!localDevice(index, device) || !canSetLocalLevel(index, device) ||
      percent > 100 || (!device.variable && percent != 0 && percent != 100)) {
    return false;
  }
  if (device.mode == LocalMode::Manual) {
    return index < Count ? setAssignedLevel(index, percent) : setFanManual(index - Count + 1, percent);
  }
  auto& entry = overrides[index];
  if (!overrideRemaining(index)) entry.startedAt = millis();
  entry.active = true;
  entry.percent = percent;
  return true;
}

namespace {
// Index by the already exclusive equipment slot, never by a caller's raw port.
// A group exists only for this revision-bound request.
enum class Intent : uint8_t { None, Stop, Level, Pulse };
struct ManualIntent {
  Intent kind;
  unsigned value;
  const char* event;
};

static int actionSlot(const char* id) {
  if (!id) return -1;
  if (!strcmp(id, "FAN1")) return Count;
  if (!strcmp(id, "FAN2")) return Count + 1;
  return slot(id);
}

static const char* expandActions(JsonArrayConst actions, ManualIntent (&plan)[LocalDeviceCount]) {
  if (!actions.size() || actions.size() > LocalDeviceCount) return "Expected one to seven actions";
  bool hasPulse = false;
  for (JsonObjectConst action : actions) {
    const auto* kind = completeText(action["kind"]);
    const auto targets = action["targets"].as<JsonArrayConst>();
    if (!kind || !targets.size() || targets.size() > LocalDeviceCount) return "Invalid action or target list";
    for (JsonVariantConst target : targets) {
      const int i = actionSlot(completeText(target));
      LocalDevice device{};
      if (i < 0 || !localDevice(i, device) || device.mode != LocalMode::Manual)
        return "Target must be an assigned manual device";
      if (plan[i].kind != Intent::None) return "Duplicate or overlapping action target";
      if (!strcmp(kind, "stop") && action.size() == 2) {
        plan[i] = {Intent::Stop, 0, nullptr};
      } else if (!strcmp(kind, "switch") && action.size() == 3 && action["state"].is<bool>() &&
                 !device.timed && !device.variable) {
        plan[i] = {Intent::Level, action["state"].as<bool>() ? 100U : 0U, nullptr};
      } else if (!strcmp(kind, "level") && action.size() == 3 && device.variable && !device.timed &&
                 action["percent"].is<unsigned>() && action["percent"].as<unsigned>() <= 100) {
        if (i >= int(Count) && fan_getTachoFault(i - Count + 1)) return "Fan fault blocks group demand";
        plan[i] = {Intent::Level, action["percent"].as<unsigned>(), nullptr};
      } else if (!strcmp(kind, "pulse") && action.size() == 4 && device.timed && !hasPulse &&
                 targets.size() == 1 && action["runtime_ms"].is<unsigned>()) {
        const auto* event = completeText(action["event_id"]);
        const auto runtime = action["runtime_ms"].as<unsigned>();
        if (!eventAvailable(i, event)) return "Invalid or reserved pulse event";
        if (const auto* reason = pulseBlocker(i, runtime, devices[i].dailyLimitMs ? founderClock::epoch() : 0))
          return reason;
        plan[i] = {Intent::Pulse, runtime, event};
        hasPulse = true;
      } else {
        return "Unsupported action, value or device type";
      }
    }
  }
  return nullptr;
}
}  // namespace

ActionResult applyActions(JsonArrayConst actions, String& message, uint32_t commandEpoch, uint32_t expiry) {
  ManualIntent plan[LocalDeviceCount]{};
  if (!manualAllowed()) {
    message = "Manual actions are blocked";
    return ActionResult::Rejected;
  }
  if (const auto* reason = expandActions(actions, plan)) {
    message = reason;
    return ActionResult::Rejected;
  }
  // Complete all checks before touching a driver. Stop first, apply continuous
  // demands in slot order and only then attempt one journalled pulse.
  for (Intent phase : {Intent::Stop, Intent::Level, Intent::Pulse}) {
    for (unsigned i = 0; i < LocalDeviceCount; ++i) {
      const auto& action = plan[i];
      if (action.kind != phase) continue;
      if (!manualAllowed()) return ActionResult::Failed;
      bool ok;
      if (phase == Intent::Stop) {
        ok = i < Count ? setAssignedLevel(i, 0) : setFanManual(i - Count + 1, 0);
      } else if (phase == Intent::Level) {
        ok = setLocalLevel(i, action.value);
      } else {
        ok = startManualPulse(i, action.value, action.event, message, commandEpoch, expiry);
      }
      if (!ok) return ActionResult::Failed;
    }
  }
  return ActionResult::Applied;
}

bool cancelLocalOverride(unsigned index) {
  if (index >= LocalDeviceCount || !overrideRemaining(index)) {
    return false;
  }
  overrides[index] = {};
  return true;
}

NextAction nextAction(const founderClock::CalendarTime& calendar, JsonObject perPort) {
  NextAction result;
  const bool allowed = manualAllowed();
  // In Pause the local device cards can still preview their regular schedules.
  // The overview and display never advertise a start while operation is blocked.
  if ((!allowed && perPort.isNull()) || !calendar.epoch) return result;
  const unsigned minute = calendar.minute;
  // nextChange skips deltas through this many minute boundaries. A lock
  // expiring exactly on a boundary permits the action at that boundary.
  const auto blockedMinutes = [&](uint32_t remainingMs) -> unsigned {
    if (!remainingMs) return 0;
    return (uint64_t(calendar.epoch % 60) * 1000 + remainingMs - 1) / 60000;
  };
  founderClock::OffsetTransition transition;
  bool checkedTransition = false;
  auto consider = [&](const founderSchedule::Plan& plan, const char* name, const char* port,
                      bool timed, bool variable, unsigned wait, uint32_t consumed) {
    if (!plan.enabled) return;
    if (!checkedTransition) {
      transition = founderClock::nextOffsetTransition(calendar.epoch, founderClock::calendarAt);
      checkedTransition = true;
    }
    const founderSchedule::PreviewClock clock{minute, unsigned(calendar.dayKey), transition.delta,
                                             transition.shift, transition.dateKey};
    auto change = founderSchedule::nextCalendarChange(plan, clock, timed, wait, consumed, plan.sinceToken);
    if (change.delta > 1440) return;
    const int shift = change.delta >= transition.delta ? transition.shift : 0;
    const unsigned days = (int(minute + change.delta) + shift) / 1440;
    if (!perPort.isNull()) {
      auto action = perPort[port].to<JsonObject>();
      action["minute"] = change.minute;
      action["days_ahead"] = days;
      action["percent"] = change.percent;
      if (timed) {
        // After a spring gap, the chosen slot may precede the displayed minute.
        const auto due = founderSchedule::latest(plan, clock.date, change.minute);
        action["runtime_ms"] = plan.interval.enabled ? plan.interval.runtimeMs : plan.slots[due.slot].runtimeMs;
      }
    }
    if (allowed && change.delta < result.minutesUntil) {
      result.name = name;
      result.minute = change.minute;
      result.minutesUntil = change.delta;
      result.daysAhead = days;
      result.tomorrow = result.daysAhead == 1;
      result.percent = change.percent;
      result.pulse = timed;
      result.variable = variable;
    }
  };
  for (unsigned i = 0; i < Count; ++i) {
    const auto& device = devices[i];
    if (!device.profile || device.automatic) continue;
    const auto startup = startupRemaining(device.profile->startupLockMs);
    unsigned wait = blockedMinutes(std::max(device.profile->timed ? startup : 0U, overrideRemaining(i)));
    consider(device.plan, device.name, channels()[device.output].id, device.profile->timed,
             device.profile->analog, wait, pulseGuard(i).token);
  }
  for (unsigned n = 0; n < 2; ++n) {
    const auto& fan = fanPorts[n];
    if (fanEnabled(n + 1) && !fan.automatic && !fan_getTachoFault(n + 1)) {
      consider(fan.plan, fan.name, n ? "FAN2" : "FAN1", false, true, blockedMinutes(overrideRemaining(Count + n)), 0);
    }
  }
  return result;
}

// Re-resolve cached inputs after storage without advancing the automation
// state twice. A new fallback must qualify on a new evaluation.
static bool samePulseInputs(const founderAutomation::Config& config, const founderAutomation::Decision& decision) {
  const founderAutomation::ReadingAt read{uint32_t(millis())};
  for (unsigned i = 0; i < config.count; ++i) {
    const auto current = founderAutomation::resolveRule(config.rules[i], read);
    const auto& prior = decision.rules[i];
    if (founderAutomation::quality(current.input) != grovaSignal::Quality::Valid ||
        current.selected != prior.selected || current.input.value != prior.input.value) return false;
  }
  return true;
}

// Keep input loss and debounce independent of the output interlocks. In
// particular, PWM and assigned fans must both observe stale inputs in Pause.
static unsigned evaluateDemand(unsigned slot, const char* name, const founderAutomation::Config& config,
                               bool analog, founderAutomation::ConditionTime localTime, uint32_t epoch) {
  auto& runtime = ruleRuntime[slot];
  const founderAutomation::ReadingAt read{uint32_t(millis())};
  runtime.decision = founderAutomation::evaluate(config, runtime.state, read.now, analog, read);
  founderAutomation::applyConfiguredCondition(config, runtime.decision, localTime);
  founderEvents::observeExclusiveDemand(slot, name, config, runtime.decision, epoch);
  return runtime.decision.percent;
}

void loop(const founderClock::CalendarTime& calendar) {
  for (auto& block : pulseBlock) block = nullptr;
  const bool operationReady = manualAllowed();
  if (founder::LedPwmHz) founderOutputs::serviceLeds(operationReady && !founderApp::hasFault());
  const bool allowed = operationReady && calendar.epoch;
  const bool canArmClockLoss = operationReady && !wifiOTA_provisioningActive();
  const auto finishOrPause = [&](unsigned slot, RunState result) {
    if (finishRun(slot, result, calendar.epoch)) return true;
    stopAll();
    restMode_setEnabled(true, true);
    return false;
  };
  for (unsigned i = 0; i < LocalDeviceCount; ++i) {
    const bool fanFault = i >= Count && fan_getTachoFault(i - Count + 1);
    if (!canArmClockLoss || overrides[i].active || fanFault) {
      clockLossArmed[i] = false;
    } else if (allowed) {
      clockLossArmed[i] = i < Count ? devices[i].continueOnClockLoss
                                    : fanPorts[i - Count].continueOnClockLoss;
    }
    if (!allowed || !overrideRemaining(i)) overrides[i] = {};
  }
  const unsigned minute = calendar.minute;
  const int date = calendar.dayKey;
  const auto localTime = allowed
      ? founderAutomation::ConditionTime(int(minute), calendar.weekday, calendar.date)
      : founderAutomation::ConditionTime{};
  for (unsigned n = 0; n < 2; ++n) {
    const auto& fan = fanPorts[n];
    const unsigned slot = Count + n;
    unsigned value = 0;
    if (fan.enabled && fan.automatic) {
      const unsigned demand = evaluateDemand(slot, fan.name, fan.automation, true, localTime, calendar.epoch);
      if (allowed || clockLossArmed[slot]) value = demand;
    } else if (fan.enabled && operationReady) {
      value = fan.plan.enabled ? (allowed ? founderSchedule::percent(fan.plan, minute) : 0) : fanManual[n];
    }
    if (overrides[slot].active) {
      if (fan_getTachoFault(n + 1)) {
        overrides[slot] = {};
        value = 0;
      } else {
        value = overrides[slot].percent;
      }
    }
    fan_setDemand(n + 1, value);
  }
  if (allowed && minute < 1440 && date >= 0) {
    bool baselineChanged = false;
    for (auto& d : devices) {
      if (d.profile && d.profile->timed && d.plan.enabled && d.plan.sinceToken == UINT32_MAX) {
        d.plan.sinceToken = founderSchedule::token(date, minute);
        baselineChanged = true;
      }
    }
    if (baselineChanged) {
      String bytes;
      if (!serializeConfiguration(devices, fanPorts, revision, bytes) ||
          writeConfiguration(bytes) != StorageWrite::Confirmed) {
        plansOk = false;
        stopAll();
        restMode_setEnabled(true, true);
        return;
      }
    }
  }
  for (unsigned i = 0; i < Count; ++i) {
    const auto& d = devices[i];
    if (activeRuns[i]) {
      const bool on = d.profile && founderOutputs::applied(d.output) > 0;
      if (!allowed || !on) {
        if (on) {
          drive(i, 0);
          requested[i] = 0;
        }
        const bool complete =
            allowed && !on && uint32_t(millis() - activeAt[i]) >= planLedger.last[i].requestedMs;
        if (!finishOrPause(i, complete ? RunState::Completed : RunState::Interrupted)) return;
      }
    }
    const bool sensor = d.profile && d.automatic;
    const unsigned sensorDemand = sensor ? evaluateDemand(i, d.name, d.automation, d.profile->analog,
                                                         localTime, calendar.epoch) : 0;
    if (overrides[i].active) {
      const unsigned value = overrides[i].percent;
      if (!steadyAnalogLevel(i, value)) setAssignedLevel(i, value);
      continue;
    }
    if (sensor) {
      if (d.profile->timed && !sensorDemand) {
        drive(i, 0);
        requested[i] = 0;
        if (activeRuns[i] && !finishOrPause(i, RunState::Interrupted)) return;
        continue;
      }
      if (!d.profile->timed) {
        const unsigned value = allowed || clockLossArmed[i] ? sensorDemand : 0;
        if (!steadyAnalogLevel(i, value)) drive(i, value);
        requested[i] = value;
        continue;
      }
    }
    if (!d.profile || (!d.plan.enabled && !sensor)) {
      continue;
    }
    if (!allowed || minute >= 1440 || date < 0) {
      drive(i, 0);
      requested[i] = 0;
      continue;
    }
    if (!d.profile->timed) {
      const unsigned value = founderSchedule::percent(d.plan, minute);
      if (founderOutputs::applied(d.output) != value && drive(i, value)) {
        requested[i] = value;
      }
      continue;
    }
    if (startupRemaining(d.profile->startupLockMs) || founderOutputs::applied(d.output) > 0) {
      continue;
    }
    const auto guard = pulseGuard(i);
    if (sensor) {
      const uint32_t at = guard.recordedAt;
      if (cooldownRemaining(i, at, calendar.epoch)) {
        pulseBlock[i] = calendar.epoch < at ? "PUMP_CLOCK_REVERSED" : "PUMP_COOLDOWN";
        continue;
      }
    }
    auto due = founderSchedule::latest(d.plan, unsigned(date), minute);
    if (sensor) {
      due.token = founderSchedule::token(unsigned(date), minute);
      due.slot = 0;
      due.ageMinutes = 0;
    }
    if (!due.token || (!sensor && due.token < d.plan.sinceToken) ||
        due.token <= guard.token) {
      if (sensor) pulseBlock[i] = due.token ? "PUMP_MINUTE_USED" : "WAIT_TIME";
      continue;
    }
    founderSchedule::Slot slot;
    if (sensor) {
      slot.runtimeMs = d.automation.pulseMs;
    } else if (d.plan.interval.enabled) {
      slot.runtimeMs = d.plan.interval.runtimeMs;
    } else {
      slot = d.plan.slots[due.slot];
    }
    PlanLedger next = planLedger;
    next.token[i] = due.token;
    next.last[i] = RunRecord{};
    auto& record = next.last[i];
    record.token = due.token;
    record.requestedMs = slot.runtimeMs;
    record.output = d.output;
    strcpy(record.name, d.name);
    record.recordedAt = calendar.epoch;
    const bool eligible = sensor || due.ageMinutes <= d.plan.catchUpMinutes;
    if (eligible) {
      if (const auto* blocker = budgetBlocker(d, slot.runtimeMs, calendar.epoch)) {
        pulseBlock[i] = blocker->code;
        continue;
      }
    }
    record.state = unsigned(eligible ? RunState::Reserved : RunState::Skipped);
    // Consume only the latest occurrence; never replay a queue of missed doses.
    if (!savePlanLedger(next)) {
      stopAll();
      restMode_setEnabled(true, true);
      return;
    }
    if (!eligible) {
      continue;
    }
    if (!chargeBudget(d, slot.runtimeMs, calendar.epoch)) {
      next.last[i].state = unsigned(RunState::StartFailed);
      if (!savePlanLedger(next)) {
        stopAll();
        restMode_setEnabled(true, true);
        return;
      }
      continue;
    }
    if (!occurrenceStillDue(d, calendar.epoch, due.token)) pulseBlock[i] = "PUMP_TIME_CHANGED";
    else if (sensor && !samePulseInputs(d.automation, ruleRuntime[i].decision)) pulseBlock[i] = "PUMP_INPUT_CHANGED";
    activeAt[i] = millis();
    const bool started = !pulseBlock[i] && founderOutputs::pulseDevice(i, d.output, slot.runtimeMs);
    next = planLedger;
    auto& updated = next.last[i];
    const uint32_t observedAt = getEpochSeconds();
    // A new clock sample after the reservation write can precede its timestamp.
    if (observedAt > updated.recordedAt) updated.recordedAt = observedAt;
    updated.commandStartedAt = started ? updated.recordedAt : 0;
    updated.state = unsigned(started ? RunState::Started : RunState::StartFailed);
    activeRuns[i] = started;
    if (!savePlanLedger(next)) {
      stopAll();
      restMode_setEnabled(true, true);
      return;
    }
    if (started) {
      requested[i] = 100;
    }
  }
}
void stopAll() {
  clearTemporaryOperation();
  for (unsigned n = 0; n < 2; ++n) {
    fanManual[n] = 0;
    fan_setDemand(n + 1, 0);
  }
  // Physical OFF precedes history writes, which may take time or fail.
  // Clearing demand alone would leave the last PWM until the next fan loop.
  fan_forceOff();
  for (unsigned i = 0; i < Count; ++i) {
    if (devices[i].profile) {
      drive(i, 0);
      requested[i] = 0;
    }
  }
  const uint32_t stoppedAt = getEpochSeconds();
  for (unsigned i = 0; i < Count; ++i) {
    if (activeRuns[i]) {
      if (plansOk) {
        finishRun(i, RunState::Interrupted, stoppedAt);
      } else {
        activeRuns[i] = false;
      }
    }
  }
  if (!plansOk) {
    restMode_setEnabled(true, true);
  }
}
static bool automationTimeAllows(uint32_t epoch, unsigned slot) {
  return epoch || (clockLossArmed[slot] && !wifiOTA_provisioningActive());
}
void recordEvents(const founderClock::CalendarTime& calendar) {
  founderEvents::operation(restMode_isEnabled());
  const uint32_t now = millis();
  const bool allowed = manualAllowed();
  for (unsigned n = 0; n < Count; ++n) {
    const auto& d = devices[n];
    founderEvents::overrideState(n, d.name, overrides[n].active, overrides[n].percent, now, calendar.epoch);
    founderEvents::observe(n, d.name, d.automation, d.profile && d.automatic,
                           allowed && !overrides[n].active && !pulseBlock[n] && automationTimeAllows(calendar.epoch, n) &&
                           (!d.profile || !startupRemaining(d.profile->startupLockMs)));
  }
  for (unsigned n = 0; n < 2; ++n) {
    const auto& f = fanPorts[n];
    const auto& overlay = overrides[Count + n];
    founderEvents::overrideState(Count + n, f.name, overlay.active, overlay.percent, now, calendar.epoch);
    founderEvents::observe(Count + n, f.name, f.automation, f.enabled && f.automatic,
                           allowed && !overlay.active && automationTimeAllows(calendar.epoch, Count + n) &&
                           !fan_getTachoFault(n + 1));
  }
}
static unsigned countUnsupportedPhysicalReferences(const founderAutomation::Config& config) {
  unsigned unsupported = 0;
  for (unsigned n = 0; n < config.count; ++n) {
    const auto& rule = config.rules[n];
    if (founderVirtualSensors::isNamedSource(rule.source)) continue;
    const bool supported = rule.signal == founderAutomation::AirVpdSignal
        ? founderDevices::supportsReference({rule.source, SIGNAL_CLIMATE_TEMPERATURE_C}) &&
          founderDevices::supportsReference({rule.source, SIGNAL_CLIMATE_HUMIDITY_PCT})
        : founderAutomation::isPhysicalQuantity(rule.signal) &&
          founderDevices::supportsReference({rule.source, founderAutomation::physicalSignalId(rule.signal)});
    if (!supported) ++unsupported;
  }
  return unsupported;
}

bool appendJson(String& out, uint32_t epoch) {
  JsonDocument root;
  const char* const sharedBlock = operationBlock();
  const auto automationBlock = [&](unsigned slot) {
    if (sharedBlock) return sharedBlock;
    if (!automationTimeAllows(epoch, slot)) return "WAIT_TIME";
    return overrideRemaining(slot) ? "MANUAL_OVERRIDE" : nullptr;
  };
  root["equipment_settings_ok"] = settingsReady();
  unsigned missingVirtualRuleReferences = 0, unsupportedPhysicalRuleReferences = 0;
  const auto inspectReferences = [&](const founderAutomation::Config& config) {
    missingVirtualRuleReferences += countMissingNamedSignals(config);
    unsupportedPhysicalRuleReferences += countUnsupportedPhysicalReferences(config);
  };
  for (const auto& fan : fanPorts) {
    if (fan.enabled && fan.automatic) inspectReferences(fan.automation);
  }
  for (const auto& device : devices) {
    if (device.profile && device.automatic) inspectReferences(device.automation);
  }
  root["missing_virtual_rule_references"] = missingVirtualRuleReferences;
  root["unsupported_physical_rule_references"] = unsupportedPhysicalRuleReferences;
  auto fans = root["fan_ports"].to<JsonArray>();
  for (const auto& fan : fanPorts) {
    auto row = fans.add<JsonObject>();
    row["enabled"] = fan.enabled;
    row["name"] = fan.name;
    if (*fan.zone) row["zone"] = fan.zone;
    row["override_remaining_s"] = (overrideRemaining(Count + (&fan - fanPorts)) + 999) / 1000;
    row["mode"] = fan.automatic ? "automatic" : fan.plan.enabled ? "scheduled" : "manual";
    if (fan.continueOnClockLoss) row[ContinueOnClockLoss] = true;
    row["automation_ready"] = fan.automation.count > 0;
    appendAutomation(row, fan.automation, fan.role, true, false);
    if (fan.automatic) {
      const unsigned n = &fan - fanPorts;
      const char* block = sharedBlock;
      if (!block && !fan.enabled) {
        block = "DISABLED";
      }
      if (!block && fan_getTachoFault(n + 1)) {
        block = "TACHO_FAULT";
      }
      if (!block) block = automationBlock(Count + n);
      founderAutomation::appendDecision(row, ruleRuntime[Count + n].decision, fan.automation, block);
      row["automation_status"]["clock_loss_candidate"] =
          fan.enabled && clockLossCandidate(fan.automation, false);
      if (fan.continueOnClockLoss) row["automation_status"]["continuing_without_clock"] = !epoch && !block;
    }
    appendPlan(row, fan.plan, false);
  }
  if (!founderJson::appendObject(out, root, founderJson::ObjectLayout::Members)) return false;
  root.clear();
  if (!out.concat(',')) return false;

  auto catalog = root["device_catalog"].to<JsonArray>();
  unsigned count;
  const auto* all = profiles(count);
  for (unsigned i = 0; i < count; ++i) {
    auto row = catalog.add<JsonObject>();
    row["id"] = all[i].id;
    row["label"] = all[i].label;
    row["connection"] = all[i].kind == Kind::PwmLight ? "led_pwm_12v" :
                        all[i].analog ? "0_10v" : "dc_switch";
    row["timed"] = all[i].timed;
    row["optional_power"] = all[i].optionalPower;
    row["max_runtime_ms"] = all[i].maxRuntimeMs;
    row["startup_lock_ms"] = all[i].startupLockMs;
    auto protection = row["protections"].to<JsonArray>();
    protection.add("rest_setup_ota_off");
    protection.add("exclusive_output");
    protection.add("voltage_type_check");
    if (all[i].timed) {
      protection.add("timer_cutoff");
      protection.add("persistent_recent_event_ids");
    }
    if (all[i].startupLockMs) {
      protection.add("boot_startup_lock");
    }
    row["feedback_required"] = false;
    auto missing = row["missing_protections"].to<JsonArray>();
    missing.add("current_monitoring");
    missing.add("overtemperature_monitoring");
    if (all[i].kind == Kind::Pump) {
      missing.add("dry_run_detection");
      missing.add("flow_monitoring");
      missing.add("water_level_detection");
    }
    if (all[i].kind == Kind::SwitchedFan || all[i].kind == Kind::AnalogFan) {
      missing.add("tacho_feedback");
    }
    row["physical_acceptance"] = "OPEN";
    row["plan_kind"] = all[i].timed ? "pulse" : "windows";
    row["plan_max_slots"] = founderSchedule::MaxSlots;
  }
  auto caps = root["output_capabilities"].to<JsonArray>();
  for (int i = 0; i < 5; ++i) {
    auto row = caps.add<JsonObject>();
    row["id"] = channels()[i].id;
    row["kind"] = channels()[i].analog ? "0_10v" : "dc_switch";
    row["supply_voltage"] = channels()[i].voltage;
    if (founderOutputs::ledCapable(i)) row["led_pwm_12v"] = true;
    row["max_current_a"] = nullptr;
    row["electrical_type"] = channels()[i].analog ? "0_10v_control" : "low_side_switch";
    if (channels()[i].analog) {
      row["control_min_v"] = 0;
      row["control_max_v"] = 10;
    }
  }
  if (!founderJson::appendObject(out, root, founderJson::ObjectLayout::Members)) return false;
  if (!out.concat(',') || !out.concat("\"equipment\":[")) return false;
  auto row = root.to<JsonObject>();
  bool comma = false;
  for (unsigned i = 0; i < Count; ++i) {
    if (devices[i].profile) {
      const auto& d = devices[i];
      // Reuse the document's slot storage across configured devices.
      row.clear();
      char id[5];
      snprintf(id, sizeof(id), "dev%u", i + 1);
      row["id"] = id;
      row["name"] = d.name;
      if (*d.zone) row["zone"] = d.zone;
      row["profile"] = d.profile->id;
      row["output"] = channels()[d.output].id;
      row["mode"] = d.automatic ? "automatic" : d.plan.enabled ? "scheduled" : "manual";
      if (d.continueOnClockLoss) row[ContinueOnClockLoss] = true;
      row["automation_ready"] = d.automation.count > 0;
      appendAutomation(row, d.automation, d.role,
                       d.profile->kind == Kind::SwitchedFan || d.profile->kind == Kind::AnalogFan,
                       d.profile->timed);
      if (d.automatic) {
        const char* block = automationBlock(i);
        if (!block && startupRemaining(d.profile->startupLockMs)) {
          block = "STARTUP_LOCK";
        }
        founderAutomation::appendDecision(row, ruleRuntime[i].decision, d.automation, block ? block : pulseBlock[i]);
        row["automation_status"]["clock_loss_candidate"] =
            clockLossCandidate(d.automation, d.profile->timed);
        if (d.continueOnClockLoss) row["automation_status"]["continuing_without_clock"] = !epoch && !block;
        if (d.profile->timed) {
          row["automation_status"]["cooldown_remaining_s"] =
              cooldownRemaining(i, pulseGuard(i).recordedAt, epoch);
        }
      }
      appendPlan(row, d.plan, d.profile->timed);
      if (d.profile->timed) {
        const auto& r = planLedger.last[i];
        auto last = row["last_run"].to<JsonObject>();
        last["state"] = runStateName(r.state);
        last["scheduled_date_key"] = r.token / 1440;
        last["scheduled_minute"] = r.token % 1440;
        last["requested_ms"] = r.requestedMs;
        if (r.state == unsigned(RunState::Completed) ||
            r.state == unsigned(RunState::Interrupted) || r.state == unsigned(RunState::Skipped) ||
            r.state == unsigned(RunState::StartFailed)) {
          last["command_elapsed_ms"] = r.elapsedMs;
        } else {
          last["command_elapsed_ms"] = nullptr;
        }
        last["durable"] = plansOk;
        last["command_started_at_s"] = r.commandStartedAt;
        last["recorded_at_s"] = r.recordedAt;
        last["name"] = r.name;
        if (r.state == unsigned(RunState::None) || r.state == unsigned(RunState::LegacyUnknown)) {
          last["output"] = nullptr;
        } else {
          last["output"] = channels()[r.output].id;
        }
        last["water_delivery_verified"] = false;
      }
      if (!d.profile->analog) {
        row["voltage"] = d.voltage;
      }
      if (d.power >= 0) {
        row["power_output"] = channels()[d.power].id;
        row["power_voltage"] = d.voltage;
      }
      row["max_runtime_ms"] = d.maxRuntime;
      if (d.dailyLimitMs) {
        row["max_daily_runtime_ms"] = d.dailyLimitMs;
        row["runtime_budget_ready"] = budgetReady && budgetPresent;
        if (budgetReady && budgetPresent) {
          const auto& budget = pumpBudget.ports[d.output];
          row["runtime_budget_utc_day"] = budget.day;
          row["runtime_budget_reserved_ms"] = budget.reservedMs;
          if (epoch && epoch / 86400 >= budget.day) {
            const auto used = epoch / 86400 == budget.day ? budget.reservedMs : 0;
            row["runtime_budget_remaining_ms"] = used < d.dailyLimitMs ? d.dailyLimitMs - used : 0;
          }
        }
      }
      row["startup_lock_ms"] = d.profile->startupLockMs;
      row["startup_remaining_ms"] = startupRemaining(d.profile->startupLockMs);
      row["requested_percent"] = d.profile->kind == Kind::PwmLight ?
                                 founderOutputs::ledTarget(d.output) : requested[i];
      row["override_remaining_s"] = (overrideRemaining(i) + 999) / 1000;
      row["applied_percent"] = founderOutputs::applied(d.output);
      row["remaining_ms"] = founderOutputs::remainingMs(d.output);
      row["reason"] = founderOutputs::inhibited()                          ? "OTA"
                      : restMode_isEnabled()                               ? "REST"
                      : !settingsReady()                                   ? "STORAGE"
                      : !founderOutputs::ready() || founderOutputs::ledFault(d.output) ? "OUTPUT_INIT"
                      : (d.plan.enabled || d.automatic) && !automationTimeAllows(epoch, i) ? "WAIT_TIME"
                      : pulseBlock[i]                                      ? pulseBlock[i]
                      : overrideRemaining(i)                               ? "MANUAL_OVERRIDE"
                      : d.automatic                                        ? "AUTO"
                      : d.plan.enabled                                     ? "SCHEDULE"
                      : founderOutputs::applied(d.output) > 0              ? "MANUAL"
                      : requested[i] > 0 && d.profile->timed               ? "RUNTIME_COMPLETE"
                                                                           : "OFF";
      if ((comma && !out.concat(',')) || !founderJson::appendObject(out, root)) return false;
      comma = true;
    }
  }
  return out.concat(']');
}
}  // namespace founderEquipment
