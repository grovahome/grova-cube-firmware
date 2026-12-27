#pragma once

#include <math.h>

enum SignalId {
  SIGNAL_CLIMATE_TEMPERATURE_C = 0,
  SIGNAL_CLIMATE_HUMIDITY_PCT,
  SIGNAL_CLIMATE_PRESSURE_HPA,
  SIGNAL_CLIMATE_CO2_PPM,
  SIGNAL_LIGHT_LUX,
  SIGNAL_LIGHT_UV_INDEX,
#if defined(GROVA_FOUNDER_APP) || !defined(ARDUINO)
  // The frozen Arduino V1 fan policy has only the original six inputs.
  SIGNAL_DISTANCE_MM,
#endif
  SIGNAL_COUNT
};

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
