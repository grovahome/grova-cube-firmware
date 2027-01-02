#pragma once

#include <ArduinoJson.h>

#include "controller/devices.h"
#include "modules/climate_math.h"

class Preferences;

namespace founderVirtualSensors {
void begin(Preferences& prefs, bool storageReady, const char* controllerSuffix);
bool usesSensor(const char* source);
bool isNamedSource(const char* source);
bool sourceMissingFromRegistry(const char* source);
enum class Quantity : uint8_t {
  AirVpd, DewPoint, AbsoluteHumidity, WetBulb, TemperatureDifference, HumidityDifference, Co2Difference,
  DryingPotential, EstimatedDryingPotential, DewPointMargin, LeafVpd, EstimatedLeafVpd,
  SaturationVaporPressure, VaporPressure, Count,
};

struct QuantityInfo {
  const char* id;
  const char* unit;
  const char* statusField;
  const char* qualityField;
};

const QuantityInfo& quantityInfo(Quantity quantity);
bool knowsSignal(const char* source, Quantity quantity);
founderDevices::SignalSample readSample(const char* source, Quantity quantity, uint32_t now);
founderAutomation::Reading readSignal(const char* source, Quantity quantity);
using SignalVisitor = void (*)(const char*, Quantity, const founderDevices::SignalSample&);
void forEachSignal(uint32_t now, SignalVisitor visitor);
bool visitSourceQuality(const char* quantity, uint32_t now, founderDevices::SourceQualityVisitor visitor, void* context);
unsigned namedCount();
bool releaseFingerprint(uint32_t& value);
struct LeafAndCondensation {
  float leafVpd = NAN;
  float dewPointMargin = NAN;
  bool estimatedLeaf = false;
};
const char* readClimatePage(unsigned index, grovaClimate::AirValues& values,
                            LeafAndCondensation* detail = nullptr);
void loop(uint32_t now = millis());
bool change(JsonObjectConst request, bool remove, String& message);
bool appendStatus(String& output, uint32_t now = millis());
bool appendTelemetry(String& output, uint32_t now = millis());
bool telemetry(String& output);
bool backup(String& output);
uint32_t localRevision();
bool reset(JsonVariantConst expectedRevision, String& message);
bool restoreBackup(JsonObjectConst request, String& message, bool validateOnly, size_t* recordBytes = nullptr);
}  // namespace founderVirtualSensors
