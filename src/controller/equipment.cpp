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
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/json_response.h"
#include "controller/nvs_capacity.h"
#include "controller/outputs.h"
#include "controller/profile_bindings.h"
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
static constexpr unsigned MaxConfigurationSchema = 9;
static constexpr uint32_t DayMs = 86400000;
static constexpr uint32_t LastBudgetDay = UINT32_MAX / 86400;

static uint32_t startupRemaining(uint32_t lockMs) {
  if (!lockMs) return 0;
  const uint64_t uptimeMs = uint64_t(esp_timer_get_time()) / 1000;
  return uptimeMs < lockMs ? lockMs - uint32_t(uptimeMs) : 0;
}
static constexpr char ContinueOnClockLoss[] = "continue_on_clock_loss";
// A zone belongs to the same saved row as its rules. Existing slot and
// companion allocation keep every physical resource exclusive.
using ZoneId = char[49];
static bool parseZone(JsonObjectConst root, JsonVariantConst value, bool automatic, ZoneId& zone, String& error) {
  zone[0] = 0;
  if (value.isUnbound()) return true;
  const auto name = value.as<JsonString>();
  if (!automatic || (!root["schema"].isUnbound() && root["schema"] != 9) ||
      !name || name.size() >= sizeof(zone) || !founderProfile::validZoneId(name)) {
    error = "Expected one valid zone per assigned automatic device";
    return false;
  }
  strcpy(zone, name.c_str());
  return true;
}
struct Device {
  const Profile* profile = nullptr;
  ZoneId zone{};
  char name[40] = {};
  int output = -1, power = -1;
  unsigned voltage = 0, maxRuntime = 0, dailyLimitMs = 0;
  founderSchedule::Plan plan;
  bool automatic = false;
  bool continueOnClockLoss = false;
  uint8_t role = 0;
  founderAutomation::Config automation;
};
static Device devices[Count];
static bool cleanText(const char*, size_t);
static const char* completeText(JsonVariantConst value) {
  const auto text = value.as<JsonString>();
  return text && strlen(text.c_str()) == text.size() ? text.c_str() : nullptr;
}
struct FanPort {
  bool enabled = false;
  ZoneId zone{};
  char name[40] = {};
  bool automatic = false;
  bool continueOnClockLoss = false;
  uint8_t role = 0;
  founderAutomation::Config automation;
  founderSchedule::Plan plan;
};
static unsigned fanManual[2] = {};
static founderAutomation::State deviceAutomationState[Count], fanAutomationState[2];
static founderAutomation::Decision deviceDecision[Count], fanDecision[2];
static bool parseAutomation(JsonObjectConst row, founderAutomation::Config& next, uint8_t& role,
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
  return founderAutomation::parse(row["automation"], next, analog, pulse, maximum, error, allowClimateSignals);
}
static const char* roleName(unsigned role) {
  return role == 1 ? "intake" : role == 2 ? "exhaust" : "circulation";
}
static void appendAutomation(JsonObject row, const founderAutomation::Config& config, uint8_t role,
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
static bool parsePlan(JsonVariantConst, Device&, String&);
static void appendPlan(JsonObject, const Device&);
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
static bool clockLossCandidate(const founderAutomation::Config& config, bool timed) {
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

static bool supportedConfigurationSchema(JsonVariantConst value) {
  const unsigned schema = value | 0U;
  return value.is<unsigned>() && schema >= 1 && schema <= MaxConfigurationSchema;
}
struct WorkingConfiguration {
  Device devices[Count];
  FanPort fans[2];
};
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
static bool parseFans(JsonObjectConst root, FanPort (&next)[2], String& error) {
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
    if (!parseAutomation(row.as<JsonObjectConst>(), next[i].automation, next[i].role, true, false,
                         0, error, true)) {
      return false;
    }
    Device temporary;
    temporary.profile = profile("fan_0_10v");
    if (!parseMode(row["mode"], next[i].automatic, error) ||
        !parsePlan(row["plan"], temporary, error)) {
      return false;
    }
    next[i].plan = temporary.plan;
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
struct Action {
  char id[48];
  uint8_t slot;
};
struct Ledger {
  uint32_t schema;
  uint32_t next;
  Action actions[16];
  uint32_t checksum;
};
static Ledger ledger;
enum class RunState : uint32_t {
  None,
  Reserved,
  Started,
  Completed,
  InterruptedUnknown,
  StartFailed,
  Skipped,
  LegacyUnknown,
  Interrupted
};
struct RunRecord {
  uint32_t token = 0, state = 0, requestedMs = 0, elapsedMs = 0;
  uint32_t commandStartedAt = 0, recordedAt = 0, output = 0;
  char name[40] = {};
};
struct LegacyPlanLedger {
  uint32_t schema = 1, token[Count] = {}, checksum = 0;
};
struct PulseGuard {
  uint32_t token = 0, recordedAt = 0;
  void include(uint32_t minute, uint32_t epoch) {
    token = std::max(token, minute);
    recordedAt = std::max(recordedAt, epoch);
  }
};
struct PlanLedger {
  uint32_t schema = 2, token[Count] = {};
  RunRecord last[Count];
  uint32_t checksum = 0;
  // Only schema 3 has this tail. Keep schema 2 while the slot records
  // themselves carry every physical port's high-water marks.
  PulseGuard displaced[3];
  uint32_t extendedChecksum = 0;
};
constexpr size_t SlotLedgerSize = offsetof(PlanLedger, displaced);
static PlanLedger planLedger;
static PulseGuard portGuard(const PlanLedger& ledger, unsigned output) {
  PulseGuard guard;
  if (output >= 3) return guard;
  guard = ledger.displaced[output];
  for (const auto& r : ledger.last) {
    // Empty and migrated records have no physical identity.
    if (r.recordedAt && r.output == output) guard.include(r.token, r.recordedAt);
  }
  return guard;
}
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
static bool validPlanToken(uint32_t token) {
  // A missing or impossible date can sort before an already consumed occurrence.
  // The local calendar is derived from a 32-bit Unix timestamp.
  const unsigned date = token / 1440;
  const unsigned year = date / 1000;
  return year >= 1970 && year <= 2106 && date <= founderSchedule::previousDate((year + 1) * 1000);
}
static bool validRunRecord(const RunRecord& r, uint32_t token) {
  if (r.state > unsigned(RunState::Interrupted) || r.token != token || r.name[39] != 0 ||
      r.output >= 3 || r.requestedMs > 10000 || r.elapsedMs > r.requestedMs) return false;
  const auto state = static_cast<RunState>(r.state);
  if (state == RunState::None || state == RunState::LegacyUnknown) {
    // An unused slot is empty. Migration adds only the schema 1 token and state.
    if (r.requestedMs || r.elapsedMs || r.commandStartedAt || r.recordedAt || r.output) return false;
    for (char c : r.name) if (c) return false;
    return state == RunState::None ? token == 0 : validPlanToken(token);
  }
  if (!validPlanToken(token)) return false;
  // A real reservation always records the calendar epoch. Zero would bypass sensor cooldown.
  // The writer only advances recordedAt, including after a backward clock correction.
  if (!r.requestedMs || !r.recordedAt || r.recordedAt < r.commandStartedAt) return false;
  // Only finishRun records a duration. Recovery can observe a reservation
  // either before or after the start was persisted, never a partial duration.
  switch (state) {
    case RunState::Reserved:
    case RunState::Skipped:
    case RunState::StartFailed:
      return !r.commandStartedAt && !r.elapsedMs;
    case RunState::Started:
      return r.commandStartedAt && !r.elapsedMs;
    case RunState::InterruptedUnknown:
      return !r.elapsedMs;
    case RunState::Interrupted:
      return r.commandStartedAt != 0;
    case RunState::Completed:
      return r.commandStartedAt && r.elapsedMs == r.requestedMs;
    default:
      return false;
  }
}
static uint32_t planChecksum(const PlanLedger& l) {
  return founderStorage::bytesChecksum(&l, offsetof(PlanLedger, checksum));
}
static uint32_t extendedPlanChecksum(const PlanLedger& l) {
  return founderStorage::bytesChecksum(&l, offsetof(PlanLedger, extendedChecksum));
}
static bool validPlanLedger(const PlanLedger& saved, size_t length) {
  if (saved.checksum != planChecksum(saved)) return false;
  if (length == SlotLedgerSize) return saved.schema == 2;
  if (saved.schema != 3 || saved.extendedChecksum != extendedPlanChecksum(saved)) return false;
  bool present = false;
  for (const auto& guard : saved.displaced) {
    if (!guard.token && !guard.recordedAt) continue;
    if (!validPlanToken(guard.token) || !guard.recordedAt) return false;
    present = true;
  }
  return present;
}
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
static bool usesBudget(const Device (&rows)[Count]) {
  for (const auto& row : rows) if (row.dailyLimitMs) return true;
  return false;
}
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
  // Reusing a slot for a different pump can erase the only record for
  // its old port. Carry both maxima in the same verified write until
  // another slot record covers them, even across a clock correction.
  next.schema = 2;
  for (unsigned p = 0; p < 3; ++p) {
    const auto before = portGuard(planLedger, p);
    next.displaced[p] = {};
    const auto after = portGuard(next, p);
    if (before.token > after.token || before.recordedAt > after.recordedAt) {
      next.displaced[p] = before;
      next.schema = 3;
    }
  }
  next.checksum = planChecksum(next);
  next.extendedChecksum = next.schema == 3 ? extendedPlanChecksum(next) : 0;
  const size_t length = next.schema == 3 ? sizeof(next) : SlotLedgerSize;
  if (founderStorage::writeVerified(settings, "plan-ledger", &next, length) != StorageWrite::Confirmed ||
      !schedulePresence.confirm()) {
    plansOk = false;
    return false;
  }
  planLedger = next;
  return true;
}
static const char* runStateName(uint32_t state) {
  static const char* names[] = {
      "NONE",         "RESERVED", "STARTED",        "COMPLETED",  "INTERRUPTED_UNKNOWN",
      "START_FAILED", "SKIPPED",  "LEGACY_UNKNOWN", "INTERRUPTED"};
  return state <= unsigned(RunState::Interrupted) ? names[state] : "INVALID";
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
static uint32_t checksum(const Ledger& l) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(&l);
  uint32_t hash = 2166136261UL;
  for (size_t i = 0; i < offsetof(Ledger, checksum); ++i) {
    hash ^= bytes[i];
    hash *= 16777619UL;
  }
  return hash;
}
static bool cleanText(const char* s, size_t limit) {
  if (!s || !*s || strlen(s) > limit) {
    return false;
  }
  bool nonblank = false;
  for (const char* p = s; *p; ++p) {
    if (*p != ' ') {
      nonblank = true;
    }
    if (uint8_t(*p) < 32) {
      return false;
    }
  }
  return nonblank;
}
static bool validEventLedger(const Ledger& saved) {
  if (saved.schema != 1 || saved.next >= 16 || saved.checksum != checksum(saved)) return false;
  // Before the first wrap only a contiguous prefix is occupied. The writer
  // zeroes each slot before copying an ID, including the unused suffix.
  unsigned used = 0;
  for (unsigned i = 0; i < 16; ++i) {
    const auto& action = saved.actions[i];
    const auto& id = action.id;
    if (id[sizeof(id) - 1] || action.slot >= Count) return false;
    const size_t length = strlen(id);
    for (size_t n = length + 1; n < sizeof(id); ++n) {
      if (id[n]) return false;
    }
    if (!length) {
      if (action.slot) return false;
      continue;
    }
    if (i != used || !cleanText(id, sizeof(id) - 1)) return false;
    for (unsigned prior = 0; prior < used; ++prior) {
      const auto& other = saved.actions[prior];
      if (action.slot == other.slot && !strcmp(id, other.id)) return false;
    }
    ++used;
  }
  return used == 16 || saved.next == used;
}
static int slot(const char* id) {
  return id && strlen(id) == 4 && !strncmp(id, "dev", 3) && id[3] >= '1' && id[3] <= '5'
             ? id[3] - '1'
             : -1;
}
static bool parsePlan(JsonVariantConst value, Device& device, String& error) {
  if (value.isNull()) {
    return true;  // Existing configurations remain manual.
  }
  if (!value.is<JsonObjectConst>() || !value["enabled"].is<bool>() ||
      !value["slots"].is<JsonArrayConst>() || value["slots"].size() > founderSchedule::MaxSlots) {
    error = "Invalid daily plan";
    return false;
  }
  auto& plan = device.plan;
  plan.enabled = value["enabled"];
  if (!value["since_token"].isNull()) {
    if (!value["since_token"].is<uint32_t>()) {
      error = "Invalid plan baseline";
      return false;
    }
    plan.sinceToken = value["since_token"];
    // The runtime cursor is excluded from the portable release fingerprint.
    // Only the waiting-for-time sentinel may lack a valid calendar day.
    if (device.profile->timed && plan.sinceToken != UINT32_MAX && !validPlanToken(plan.sinceToken)) {
      error = "Invalid plan baseline";
      return false;
    }
  }
  if (!value["catch_up_minutes"].isNull()) {
    if (!device.profile->timed || !value["catch_up_minutes"].is<unsigned>() ||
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
    if (device.profile->timed) {
      if (!v["runtime_ms"].is<unsigned>() || v["runtime_ms"].as<unsigned>() > device.maxRuntime) {
        error = "Invalid interval pulse";
        return false;
      }
      i.runtimeMs = v["runtime_ms"];
    } else {
      if (!v["duration_minutes"].is<unsigned>() || v["duration_minutes"].as<unsigned>() > 1440 ||
          !v["percent"].is<unsigned>() || v["percent"].as<unsigned>() > 100 ||
          (!device.profile->analog && v["percent"].as<unsigned>() != 100)) {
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
    if (device.profile->timed) {
      if (!item["runtime_ms"].is<unsigned>() ||
          item["runtime_ms"].as<unsigned>() > device.maxRuntime || !item["end_minute"].isNull() ||
          !item["percent"].isNull()) {
        error = "Invalid pulse plan";
        return false;
      }
      slot.runtimeMs = item["runtime_ms"];
    } else {
      if (!item["end_minute"].is<unsigned>() || item["end_minute"].as<unsigned>() > 1440 ||
          !item["percent"].is<unsigned>() || item["percent"].as<unsigned>() > 100 ||
          (!device.profile->analog && item["percent"].as<unsigned>() != 100) ||
          !item["runtime_ms"].isNull()) {
        error = "Invalid on/off window";
        return false;
      }
      slot.end = item["end_minute"];
      slot.percent = item["percent"];
    }
  }
  if (!founderSchedule::valid(plan, device.profile->timed, device.maxRuntime)) {
    error = "Daily plan is empty, overlapping or exceeds runtime limits";
    return false;
  }
  return true;
}
static void appendPlan(JsonObject row, const Device& device) {
  auto p = row["plan"].to<JsonObject>();
  p["enabled"] = device.plan.enabled;
  if (device.profile->timed) {
    p["catch_up_minutes"] = device.plan.catchUpMinutes;
    p["since_token"] = device.plan.sinceToken;
  }
  if (device.plan.interval.enabled) {
    const auto& i = device.plan.interval;
    auto v = p["interval"].to<JsonObject>();
    v["anchor_minute"] = i.anchor;
    v["every_minutes"] = i.everyMinutes;
    if (device.profile->timed) {
      v["runtime_ms"] = i.runtimeMs;
    } else {
      v["duration_minutes"] = i.durationMinutes;
      v["percent"] = i.percent;
    }
  }
  auto slots = p["slots"].to<JsonArray>();
  for (unsigned n = 0; n < device.plan.count; ++n) {
    const auto& s = device.plan.slots[n];
    auto item = slots.add<JsonObject>();
    item["start_minute"] = s.start;
    if (device.profile->timed) {
      item["runtime_ms"] = s.runtimeMs;
    } else {
      item["end_minute"] = s.end;
      item["percent"] = s.percent;
    }
  }
}
static bool parse(JsonObjectConst root, Device (&next)[Count], String& error) {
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
        !parseAutomation(row, device.automation, device.role, p->analog, p->timed,
                         device.maxRuntime, error, p->kind == Kind::AnalogFan)) {
      return false;
    }
    if (!parsePlan(row["plan"], device, error)) {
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
    deviceAutomationState[i] = {};
    deviceDecision[i] = {};
  }
}

// Keep the record valid JSON for older readers. Use the space previously
// occupied by the two derived fan readiness flags for the first member.
using ConfigurationHeader = char[sizeof("{\"_fnv1\":\"00000000\",")];
constexpr size_t HeaderBytes = sizeof(ConfigurationHeader) - 1;
static bool configurationHeader(ConfigurationHeader& header, uint32_t checksum) {
  return snprintf(header, sizeof(header), "{\"_fnv1\":\"%08lx\",",
                  static_cast<unsigned long>(checksum)) == static_cast<int>(HeaderBytes);
}
static bool readStoredConfiguration(JsonDocument& configuration) {
  const size_t size = settings.getBytesLength("configuration");
  if (!size || size > founderAutomation::ConfigMaxBytes) return false;
  std::unique_ptr<char[]> bytes(new (std::nothrow) char[size]);
  if (!bytes || settings.getBytes("configuration", bytes.get(), size) != size) return false;
  const char* json = bytes.get();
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

void begin() {
  fingerprintReady = false;
  founderEvents::begin();
  founderHistory::begin();
  fanManual[0] = fanManual[1] = 0;
  for (unsigned n = 0; n < 2; ++n) {
    fanAutomationState[n] = {};
    fanDecision[n] = {};
  }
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
               parse(root.as<JsonObjectConst>(), initial, error) &&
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
                old.schema == 1 &&
                old.checksum == founderStorage::bytesChecksum(&old, offsetof(LegacyPlanLedger, checksum));
      if (plansOk) {
        for (auto token : old.token) {
          if (token && !validPlanToken(token)) plansOk = false;
        }
      }
      if (plansOk) {
        for (unsigned i = 0; i < Count; ++i) {
          planLedger.token[i] = old.token[i];
          planLedger.last[i].token = old.token[i];
          if (old.token[i]) {
            planLedger.last[i].state = unsigned(RunState::LegacyUnknown);
          }
        }
        rewrite = true;
      }
    } else {
      PlanLedger saved;
      plansOk = (length == SlotLedgerSize || length == sizeof(saved)) &&
                settings.getBytes("plan-ledger", &saved, length) == length && validPlanLedger(saved, length);
      if (plansOk) {
        for (unsigned i = 0; i < Count; ++i) {
          if (!validRunRecord(saved.last[i], saved.token[i])) plansOk = false;
        }
        if (plansOk) {
          planLedger = saved;
        }
      }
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
static void appendConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
                                uint32_t version, JsonObject root) {
  unsigned schema = 1;
  bool zoned = false;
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
    Device temporary;
    temporary.profile = profile("fan_0_10v");
    temporary.plan = fan.plan;
    appendPlan(row, temporary);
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
      appendPlan(row, next[i]);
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
  root["schema"] = zoned ? 9 : usesSourcePolicy ? 8 : usesBudget(next) ? 7 : clockLossConfigured ? 6 : schema;
}
static bool serializeConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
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
        return {inputs[i].as<float>(), true, 0};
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
  if (!parseFans(request, nextFans, message) || !parse(request, next, message)) {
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
    }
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
  for (unsigned i = 0; i < Count; ++i) {
    if (!next[i].profile || !next[i].profile->timed) {
      continue;
    }
    const auto& old = devices[i];
    bool unchanged = old.profile == next[i].profile && old.output == next[i].output &&
                     old.maxRuntime == next[i].maxRuntime &&
                     old.plan.enabled == next[i].plan.enabled &&
                     old.plan.count == next[i].plan.count &&
                     founderSchedule::same(old.plan.interval, next[i].plan.interval);
    for (unsigned n = 0; unchanged && n < next[i].plan.count; ++n) {
      unchanged = old.plan.slots[n].start == next[i].plan.slots[n].start &&
                  old.plan.slots[n].runtimeMs == next[i].plan.slots[n].runtimeMs;
    }
    next[i].plan.sinceToken =
        unchanged ? old.plan.sinceToken
                  : (calendar.epoch && calendar.dayKey >= 0
                         ? founderSchedule::token(calendar.dayKey, calendar.minute)
                         : UINT32_MAX);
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
  for (unsigned n = 0; n < 2; ++n) {
    fanAutomationState[n] = {};
    fanDecision[n] = {};
  }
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
  next.checksum = checksum(next);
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
  auto simulationState = fan ? fanAutomationState[index] : deviceAutomationState[index];
  const int code = writeAutomationPreview(slot, config, simulationState, device.variable, device.timed, output);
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

NextAction nextAction(const founderClock::CalendarTime& calendar) {
  NextAction result;
  if (!manualAllowed() || !calendar.epoch) return result;
  const unsigned minute = calendar.minute;
  // nextChange skips deltas through this many minute boundaries. A lock
  // expiring exactly on a boundary permits the action at that boundary.
  const auto blockedMinutes = [&](uint32_t remainingMs) -> unsigned {
    if (!remainingMs) return 0;
    return (uint64_t(calendar.epoch % 60) * 1000 + remainingMs - 1) / 60000;
  };
  founderClock::OffsetTransition transition;
  bool checkedTransition = false;
  auto consider = [&](const founderSchedule::Plan& plan, const char* name, bool timed, bool variable,
                      unsigned wait, uint32_t consumed) {
    if (!plan.enabled) return;
    if (!checkedTransition) {
      transition = founderClock::nextOffsetTransition(calendar.epoch, founderClock::calendarAt);
      checkedTransition = true;
    }
    const founderSchedule::PreviewClock clock{minute, unsigned(calendar.dayKey), transition.delta,
                                             transition.shift, transition.dateKey};
    auto change = founderSchedule::nextCalendarChange(plan, clock, timed, wait, consumed, plan.sinceToken);
    if (change.delta < result.minutesUntil) {
      result.name = name;
      result.minute = change.minute;
      result.minutesUntil = change.delta;
      const int shift = change.delta >= transition.delta ? transition.shift : 0;
      result.daysAhead = (int(minute + change.delta) + shift) / 1440;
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
    consider(device.plan, device.name, device.profile->timed, device.profile->analog, wait, pulseGuard(i).token);
  }
  for (unsigned n = 0; n < 2; ++n) {
    const auto& fan = fanPorts[n];
    if (fanEnabled(n + 1) && !fan.automatic && !fan_getTachoFault(n + 1)) {
      consider(fan.plan, fan.name, false, true, blockedMinutes(overrideRemaining(Count + n)), 0);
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
    unsigned value = 0;
    if (fanEnabled(n + 1) && !restMode_isEnabled() && !wifiOTA_requiresSetup() &&
        !wifiOTA_isTesting() && !founderOutputs::inhibited()) {
      if (fan.automatic) {
        const founderAutomation::ReadingAt read{uint32_t(millis())};
        fanDecision[n] = founderAutomation::evaluate(fan.automation, fanAutomationState[n],
                                                     read.now, true, read);
        founderAutomation::applyConfiguredCondition(fan.automation, fanDecision[n], localTime);
        founderEvents::observeExclusiveDemand(Count + n, fan.name, fan.automation, fanDecision[n], calendar.epoch);
        value = allowed || clockLossArmed[Count + n] ? fanDecision[n].percent : 0;
      } else {
        value = fan.plan.enabled
                    ? (allowed && minute < 1440 ? founderSchedule::percent(fan.plan, minute) : 0)
                    : fanManual[n];
      }
    }
    if (overrides[Count + n].active) {
      if (fan_getTachoFault(n + 1)) {
        overrides[Count + n] = {};
        value = 0;
      } else {
        value = overrides[Count + n].percent;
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
    if (overrides[i].active) {
      setAssignedLevel(i, overrides[i].percent);
      continue;
    }
    const bool sensor = d.profile && d.automatic;
    unsigned sensorDemand = 0;
    if (sensor) {
      const founderAutomation::ReadingAt read{uint32_t(millis())};
      deviceDecision[i] =
          founderAutomation::evaluate(d.automation, deviceAutomationState[i], read.now,
                                      d.profile->analog, read);
      founderAutomation::applyConfiguredCondition(d.automation, deviceDecision[i], localTime);
      founderEvents::observeExclusiveDemand(i, d.name, d.automation, deviceDecision[i], calendar.epoch);
      sensorDemand = deviceDecision[i].percent;
      if (d.profile->timed && !sensorDemand) {
        drive(i, 0);
        requested[i] = 0;
        if (activeRuns[i] && !finishOrPause(i, RunState::Interrupted)) return;
      }
      if (!d.profile->timed) {
        const unsigned value = allowed || clockLossArmed[i] ? sensorDemand : 0;
        drive(i, value);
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
      if (!sensorDemand) continue;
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
    else if (sensor && !samePulseInputs(d.automation, deviceDecision[i])) pulseBlock[i] = "PUMP_INPUT_CHANGED";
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
        : rule.signal < founderAutomation::PhysicalSignalCount &&
          founderDevices::supportsReference({rule.source, static_cast<SignalId>(rule.signal)});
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
      founderAutomation::appendDecision(row, fanDecision[n], fan.automation, block);
      row["automation_status"]["clock_loss_candidate"] =
          fan.enabled && clockLossCandidate(fan.automation, false);
      if (fan.continueOnClockLoss) row["automation_status"]["continuing_without_clock"] = !epoch && !block;
    }
    Device temporary;
    temporary.profile = profile("fan_0_10v");
    temporary.plan = fan.plan;
    appendPlan(row, temporary);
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
        founderAutomation::appendDecision(row, deviceDecision[i], d.automation, block ? block : pulseBlock[i]);
        row["automation_status"]["clock_loss_candidate"] =
            clockLossCandidate(d.automation, d.profile->timed);
        if (d.continueOnClockLoss) row["automation_status"]["continuing_without_clock"] = !epoch && !block;
        if (d.profile->timed) {
          row["automation_status"]["cooldown_remaining_s"] =
              cooldownRemaining(i, pulseGuard(i).recordedAt, epoch);
        }
      }
      appendPlan(row, d);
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
