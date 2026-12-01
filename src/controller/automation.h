#pragma once
#include <ArduinoJson.h>

#include "controller/automation_policy.h"
namespace founderAutomation {
constexpr unsigned ConfigMaxBytes = 12288;
bool parse(JsonVariantConst value, Config& next, bool analog, bool pulse, unsigned maxRuntime,
           String& error, bool allowClimateSignals = false);
const char* quantityName(unsigned signal);
const char* quantityUnit(unsigned signal);
bool knowsNamedSignal(unsigned signal, const char* source);
void append(JsonObject row, const Config& config);
void appendDecision(JsonObject row, const Decision& decision, const Config& config,
                    const char* block = nullptr);
Reading read(unsigned signal, const char* source);
enum class ConditionOp : uint8_t {
  Gt, Ge, Lt, Le, Eq, Ne, Within, Outside, Valid, Invalid, AboveTarget, BelowTarget, And, Or, Not
};
enum class ConditionResult : uint8_t { False, True, Unknown };
struct ConditionNode {
  ConditionOp op{};
  uint8_t rule = 0, rightRule = MaxRules, end = 0;
  float value = 0, upper = 0;
};
struct Condition {
  static constexpr unsigned MaxNodes = 15;
  ConditionNode nodes[MaxNodes];
  uint8_t count = 0;
};
bool parseCondition(JsonObjectConst expression, const Config& config, Condition& condition);
void appendCondition(JsonObject expression, const Condition& condition);
ConditionResult evaluateCondition(const Condition& condition, const Config& config, const Decision& decision);
const char* conditionLabel(ConditionResult result);
const char* previewCondition(JsonObjectConst expression, const Config& config, const Decision& decision);
}  // namespace founderAutomation
