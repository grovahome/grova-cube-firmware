#pragma once
#include <ArduinoJson.h>
#include <stdint.h>

namespace founderMonitor {
// Called only by the Founder loop task. Status reads never trigger a measurement.
void begin();
void recordLoop(uint32_t durationUs);
void append(JsonObject monitor);
}  // namespace founderMonitor
