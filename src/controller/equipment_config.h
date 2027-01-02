#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "controller/automation_policy.h"
#include "controller/device_profiles.h"
#include "controller/schedule_policy.h"

namespace founderEquipment {

constexpr uint32_t DayMs = 86400000;
constexpr char ContinueOnClockLoss[] = "continue_on_clock_loss";

// A zone belongs to the same saved row as its rules. Existing slot and
// companion allocation keep every physical resource exclusive.
using ZoneId = char[49];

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

struct WorkingConfiguration {
  Device devices[Count];
  FanPort fans[2];
};

inline const char* completeText(JsonVariantConst value) {
  const auto text = value.as<JsonString>();
  return text && strlen(text.c_str()) == text.size() ? text.c_str() : nullptr;
}

inline int slot(const char* id) {
  return id && strlen(id) == 4 && !strncmp(id, "dev", 3) && id[3] >= '1' && id[3] <= '5'
             ? id[3] - '1'
             : -1;
}

bool supportedConfigurationSchema(JsonVariantConst value);
bool parseDevices(JsonObjectConst root, Device (&next)[Count], String& error);
bool parseFans(JsonObjectConst root, FanPort (&next)[2], String& error);
bool usesBudget(const Device (&rows)[Count]);
bool clockLossCandidate(const founderAutomation::Config& config, bool timed);

// Status and persisted configurations share plan and rule representations.
void appendAutomation(JsonObject row, const founderAutomation::Config& config, uint8_t role,
                      bool fan, bool pulse);
void appendPlan(JsonObject row, const founderSchedule::Plan& plan, bool timed);
void appendConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
                         uint32_t version, JsonObject root);
bool serializeConfiguration(const Device (&next)[Count], const FanPort (&nextFans)[2],
                            uint32_t version, String& bytes);
// Decoding may restore the opening brace in the caller's private buffer.
bool decodeConfiguration(char* bytes, size_t size, JsonDocument& configuration);
}  // namespace founderEquipment
