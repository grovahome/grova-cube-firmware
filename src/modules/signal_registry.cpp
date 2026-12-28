#include <Arduino.h>
#include <limits.h>
#include <math.h>
#include "modules/signal_registry.h"

static SignalValue signals[SIGNAL_COUNT];

static bool isValidId(SignalId id) {
  return id >= 0 && id < SIGNAL_COUNT;
}

void signalRegistry_begin() {
  for (int i = 0; i < SIGNAL_COUNT; i++) {
    signals[i] = SignalValue{};
  }
}

void signalRegistry_publish(SignalId id, float value, const char* source) {
  signalRegistry_publishAt(id,value,source,millis());
}
void signalRegistry_publishAt(SignalId id, float value, const char* source, unsigned long sampledAtMs) {
  if (!isValidId(id)) return;
  if (!isfinite(value)) {
    signalRegistry_invalidate(id);
    return;
  }

  SignalValue& signal = signals[id];
  signal.value = value;
  signal.valid = true;
  signal.updatedAtMs = sampledAtMs;
  signal.source = source != nullptr ? source : "UNKNOWN";
}

void signalRegistry_invalidate(SignalId id) {
  if (!isValidId(id)) return;
  signals[id].value = NAN;
  signals[id].valid = false;
  signals[id].updatedAtMs = 0;
  signals[id].source = "NONE";
}

SignalValue signalRegistry_read(SignalId id) {
  return isValidId(id) ? signals[id] : SignalValue{};
}

unsigned long signalRegistry_ageMs(SignalId id) {
  if (!isValidId(id) || !signals[id].valid) return ULONG_MAX;
  return millis() - signals[id].updatedAtMs;
}

const char* signalRegistry_name(SignalId id) {
  const auto* signal = physicalSignals::find(id);
  return signal ? signal->name : "unknown";
}

const char* signalRegistry_unit(SignalId id) {
  const auto* signal = physicalSignals::find(id);
  return signal ? signal->unit : "";
}

bool signalRegistry_idFromName(const char* name, SignalId& id) {
  if (name == nullptr) return false;
  for (int i = 0; i < SIGNAL_COUNT; i++) {
    const SignalId candidate = static_cast<SignalId>(i);
    if (strcmp(name, signalRegistry_name(candidate)) == 0) {
      id = candidate;
      return true;
    }
  }
  return false;
}
