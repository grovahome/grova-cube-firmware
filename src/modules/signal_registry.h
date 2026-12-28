#pragma once

#include <math.h>

#include "modules/physical_signals.h"

struct SignalValue {
  float value = NAN;
  bool valid = false;
  unsigned long updatedAtMs = 0;
  const char* source = "NONE";
};

void signalRegistry_begin();
void signalRegistry_publish(SignalId id, float value, const char* source);
void signalRegistry_invalidate(SignalId id);
SignalValue signalRegistry_read(SignalId id);
unsigned long signalRegistry_ageMs(SignalId id);
const char* signalRegistry_name(SignalId id);
const char* signalRegistry_unit(SignalId id);
bool signalRegistry_idFromName(const char* name, SignalId& id);

// Preserve the actual hardware sample time when a device service publishes.
void signalRegistry_publishAt(SignalId id, float value, const char* source, unsigned long sampledAtMs);
