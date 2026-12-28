#pragma once
#include <ArduinoJson.h>

#include "controller/automation_policy.h"
#include "controller/devices.h"
namespace founderApp {
bool readSourcePolicy(JsonObjectConst obj, SignalId& signal, founderAutomation::SourcePolicy& policy);
}
namespace founderAutomation {
constexpr unsigned ConfigMaxBytes = 12288;
const char* quorumIssue(const SourcePolicy& policy);
bool parse(JsonVariantConst value, Config& next, bool analog, bool pulse, unsigned maxRuntime,
           String& error, bool allowClimateSignals = false);
bool quantityId(const char* name, unsigned& id);
founderDevices::SignalSample readSample(unsigned signal, const char* source, uint32_t now);
const char* quantityName(unsigned signal);
const char* quantityUnit(unsigned signal);
bool knowsNamedSignal(unsigned signal, const char* source);
void append(JsonObject row, const Config& config);
void appendDecision(JsonObject row, const Decision& decision, const Config& config,
                    const char* block = nullptr);
struct ReadingAt {
  uint32_t now;
  Reading operator()(unsigned signal, const char* source) const;
};
bool parseCondition(JsonObjectConst expression, const Config& config, Condition& condition);
void appendCondition(JsonObject expression, const Condition& condition);
struct ConditionTime {
  ConditionTime(int minute = -1, int weekday = -1, unsigned date = 0)
      : minute(minute), weekday(weekday), date(date) {}
  int minute;
  int weekday;
  unsigned date;
};
struct ConditionTrace {
  ConditionResult results[Condition::MaxNodes];
  JsonObject evidenceOwner;
};
ConditionResult evaluateCondition(const Condition& condition, const Config& config,
                                  const Decision& decision, ConditionTime local = {}, ConditionTrace* trace = nullptr);
ConditionTime conditionTimeAt(uint32_t epoch);
void appendCalendarPreview(JsonObject parent, const Condition& condition, const Config& config,
                           const Decision& decision, uint32_t epoch, ConditionResult current);
const char* conditionLabel(ConditionResult result);
void applyConfiguredCondition(const Config& config, Decision& decision, ConditionTime local = {}, ConditionTrace* trace = nullptr);
const char* previewCondition(JsonObjectConst expression, const Config& config, const Decision& decision);
}  // namespace founderAutomation
