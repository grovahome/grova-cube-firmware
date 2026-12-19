#pragma once
#include <Arduino.h>

#include "controller/automation_policy.h"
#include "modules/signal_registry.h"
namespace founderDevices {
constexpr size_t SourceIdBytes = 40;

inline bool validSourceId(const char* source, size_t length) {
  if (!length || length >= SourceIdBytes) {
    return false;
  }
  for (size_t i = 0; i < length; ++i) {
    const char c = source[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '@' || c == '/')) {
      return false;
    }
  }
  return true;
}
// A physical signal uses the persisted source ID together with a quantity.
struct SignalRef {
  const char* source;
  SignalId quantity;
};
struct SignalSample {
  float value = NAN;
  uint32_t sampledAtMs = 0;
  uint32_t ageMs = UINT32_MAX;
  grovaSignal::Quality quality = grovaSignal::Quality::Missing;
  bool sampleTimeKnown = true;
};

struct RootScanStatus {
  uint32_t completed = 0;
  uint32_t scopeFailures = 0;
  uint32_t transportFailures = 0;
  uint32_t completedAtMs = 0;
};
RootScanStatus rootScanStatus();

// Validate against supported connector and sensor combinations before discovery.
bool supportsReference(SignalRef ref);
bool knowsInstance(SignalRef ref);
bool matchesSerial(const char* source, const char* serial);
bool confirmReplacement(const char* source, const char* previous, const char* current, uint32_t replacements);
SignalSample readInstance(SignalRef ref, uint32_t now = millis());
founderAutomation::Reading readSignal(SignalId signal, const char* source);
using MeasurementVisitor = void (*)(const char*, SignalId, const SignalSample&);
void forEachSignal(uint32_t now, MeasurementVisitor visitor);
using SourceQualityVisitor = bool (*)(void* context, const char* source, const char* quality);
bool visitSourceQuality(const char* quantity, uint32_t now, SourceQualityVisitor visitor, void* context);
void begin();
void loop();
bool descriptorJson(String& output, const char* cubeId, const char* boot);
bool appendJson(String& json, uint32_t now = millis());
}  // namespace founderDevices
