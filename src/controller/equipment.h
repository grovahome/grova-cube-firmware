#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
namespace founderClock { struct CalendarTime; }
namespace founderStorage { struct RestoreSize; }
namespace founderEquipment {
enum class LocalMode { Manual, Scheduled, Sensor };
constexpr unsigned LocalDeviceCount = 7;
struct LocalDevice {
  const char* name;
  LocalMode mode;
  bool timed;
  bool variable;
  unsigned percent;
  unsigned overrideSeconds;
};
struct NextAction {
  const char* name = nullptr;
  unsigned minute = 0, minutesUntil = 1441, percent = 0, daysAhead = 0;
  bool pulse = false, variable = false, tomorrow = false;
};
uint32_t localRevision();
bool pumpBudgetRepairNeeded();
bool repairPumpBudget(JsonVariantConst expectedRevision, uint32_t epoch, String& message);
bool localDevice(unsigned index, LocalDevice& device);
bool fixedRateLoad(unsigned channel, bool flow);
bool canSetLocalLevel(unsigned index, const LocalDevice& device);
bool setLocalLevel(unsigned index, unsigned percent);
bool cancelLocalOverride(unsigned index);
bool stopLocalTimed(unsigned index);
NextAction nextAction(const founderClock::CalendarTime& calendar, JsonObject perPort = {});
void begin();
bool settingsReady();
void appendStorageChecks(JsonObject checks);
void appendPumpRecords(JsonObject records);
bool requiresExtendedPlanLedger();
bool hasAssignments();
bool fanEnabled(unsigned fan);
bool usesSensor(const char* source);
bool usesVirtualSource(const char* source, int signal = -1);
bool setFanManual(unsigned fan, unsigned percent);
bool fanControlled(unsigned fan);
constexpr unsigned BackupMaxBytes = 16384;
// Fills an empty object. The caller checks overflow in the owning document.
bool buildBackupConfiguration(JsonObject config);
bool releaseFingerprint(uint32_t& value);
bool backup(String& output);
int previewAutomation(unsigned slot, String& output);
int previewAutomationDraft(const String& body, String& output);
bool restoreBackup(JsonObjectConst request, String& message, bool validateOnly = false,
                   founderStorage::RestoreSize* estimate = nullptr, JsonObject previewReply = {});
bool configure(JsonObjectConst request, String& message, bool validateOnly = false, bool restoringBackup = false,
               founderStorage::RestoreSize* estimate = nullptr);
bool resetAssignments(uint32_t expectedRevision, String& message);
bool validDeviceId(JsonVariantConst id);
bool validPulseFields(JsonObjectConst request);
bool operate(JsonObjectConst request, String& message, uint32_t commandEpoch, bool remote);
enum class ActionResult { Rejected, Applied, Failed };
ActionResult applyActions(JsonArrayConst actions, String& message, uint32_t commandEpoch, uint32_t expiry);
void stopAll();
void loop(const founderClock::CalendarTime& calendar);
void recordEvents(const founderClock::CalendarTime& calendar);
bool hasPlans();
bool planEnabled(const char* id);
bool appendJson(String& json, uint32_t epoch);
}  // namespace founderEquipment
