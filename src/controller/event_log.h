#pragma once
#include <Arduino.h>

#include "controller/automation_policy.h"
namespace founderEvents {
const char* resetReasonName();
bool resetAllowsScheduleResume(const char* reason);
void begin();
void configuration(uint32_t revision);
void operation(bool paused);
void observe(unsigned device, const char* name, const founderAutomation::Config& config,
             bool enabled, bool canRun);
bool snapshot(String& output);
bool appendJson(String& out);
}  // namespace founderEvents
