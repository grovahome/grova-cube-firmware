#pragma once
#include <Arduino.h>

#include "controller/event_log_policy.h"
namespace founderEvents {
const char* resetReasonName();
bool resetAllowsScheduleResume(const char* reason);
void begin();
void configuration(uint32_t revision);
void operation(bool paused);
void observeExclusiveDemand(unsigned slot, const char* name, const founderAutomation::Config& config,
                            const founderAutomation::Decision& decision, uint32_t epoch);
void overrideState(unsigned slot, const char* name, bool active, unsigned percent, uint32_t now, uint32_t epoch);
void observe(unsigned device, const char* name, const founderAutomation::Config& config,
             bool enabled, bool canRun);
bool snapshot(String& output);
struct Page {
  uint64_t beforeSequence;
  unsigned limit;
  const char* bootSession;
};
bool snapshotPage(String& output, Page page);
bool appendJson(String& out);
}  // namespace founderEvents
