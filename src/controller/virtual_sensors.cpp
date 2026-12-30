#include "controller/virtual_sensors.h"

#include <Preferences.h>
#include <stddef.h>
#include <esp_system.h>
#include <utility>

#include "controller/equipment.h"
#include "controller/json_response.h"
#include "controller/strict_json.h"
#include "controller/storage_readback.h"
#include "controller/virtual_climate.h"

namespace founderVirtualSensors {
namespace {
constexpr unsigned Capacity = 8;
constexpr uint32_t RefreshMs = 250;
constexpr char StorageKey[] = "virtual-sensors";

struct Definition {
  uint32_t id = 0;
  char name[40] = {};
  char temperature[founderDevices::SourceIdBytes] = {};
  char humidity[founderDevices::SourceIdBytes] = {};
};

struct Settings {
  uint32_t version = 1;
  uint32_t revision = 0;
  uint32_t nextId = 1;
  Definition definitions[Capacity];
};

struct Token {
  uint32_t high = 0, low = 0;
  bool empty() const { return !high && !low; }
};
struct MarginInputs {
  char surface[founderDevices::SourceIdBytes] = {};
  uint32_t dewPointId = 0;
};
bool sameMargin(const MarginInputs& a, const MarginInputs& b) {
  return a.dewPointId == b.dewPointId && !strcmp(a.surface, b.surface);
}
enum class LeafMode : uint32_t { Off, Measured, Estimated };
struct LeafInputs {
  LeafMode mode = LeafMode::Off;
  char temperature[founderDevices::SourceIdBytes] = {};
  float offsetK = 0;
};
bool sameLeaf(const LeafInputs& a, const LeafInputs& b) {
  return a.mode == b.mode && a.offsetK == b.offsetK && !strcmp(a.temperature, b.temperature);
}
bool leafRuleBound(const char* source) {
  return founderEquipment::usesVirtualSource(source, founderAutomation::LeafVpdSignal) ||
         founderEquipment::usesVirtualSource(source, founderAutomation::EstimatedLeafVpdSignal);
}
bool dryingRuleBound(const char* source) {
  return founderEquipment::usesVirtualSource(source, founderAutomation::DryingPotentialSignal) ||
         founderEquipment::usesVirtualSource(source, founderAutomation::EstimatedDryingPotentialSignal);
}
bool comparisonRuleBound(const char* source) {
  return founderEquipment::usesVirtualSource(source, founderAutomation::TemperatureDifferenceSignal) ||
         founderEquipment::usesVirtualSource(source, founderAutomation::HumidityDifferenceSignal) ||
         dryingRuleBound(source);
}
struct Co2Inputs {
  char source[founderDevices::SourceIdBytes] = {};
  char reference[founderDevices::SourceIdBytes] = {};
  bool enabled() const { return *source || *reference; }
  friend bool sameCo2(const Co2Inputs& first, const Co2Inputs& second) {
    return !strcmp(first.source, second.source) && !strcmp(first.reference, second.reference);
  }
};
enum class PressureMode : uint32_t { Off, Standard, Measured };
struct DryingInputs {
  PressureMode mode = PressureMode::Off;
  char local[founderDevices::SourceIdBytes] = {};
  char reference[founderDevices::SourceIdBytes] = {};
};
bool sameDrying(const DryingInputs& a, const DryingInputs& b) {
  return a.mode == b.mode && !strcmp(a.local, b.local) && !strcmp(a.reference, b.reference);
}
struct StoredSettings {
  Settings definitions;
  Token tokens[Capacity];
  MarginInputs margins[Capacity];
  LeafInputs leaves[Capacity];
  uint32_t references[Capacity] = {};
  Co2Inputs co2[Capacity];
  DryingInputs drying[Capacity];
  uint32_t leafAir[Capacity] = {};
};
constexpr uint32_t CurrentStorageVersion = 8;
// Append-only layout. Keep previously persisted prefixes byte-compatible.
constexpr size_t StorageSizes[] = {
    sizeof(Settings), offsetof(StoredSettings, margins), offsetof(StoredSettings, leaves),
    offsetof(StoredSettings, references), offsetof(StoredSettings, co2),
    offsetof(StoredSettings, drying), offsetof(StoredSettings, leafAir), sizeof(StoredSettings),
};
static_assert(sizeof(StorageSizes) / sizeof(StorageSizes[0]) == CurrentStorageVersion,
              "Every storage version needs its persisted size");
constexpr unsigned MaxGraphDepth = 3;
constexpr char TemperatureQuantity[] = "climate.temperature_c";
constexpr char DewPointQuantity[] = "climate.dew_point_c";
constexpr char VaporQuantity[] = "climate.vapor_pressure_kpa";

bool hasNamedLeafAir(const StoredSettings& candidate) {
  for (auto id : candidate.leafAir) {
    if (id) return true;
  }
  return false;
}

// Retain the v7 record layout unless a named leaf air input is actually selected.
uint32_t storageVersion(const StoredSettings& candidate) {
  return hasNamedLeafAir(candidate) ? CurrentStorageVersion : 7;
}

StoredSettings stored;
Settings& settings = stored.definitions;
founderVirtualClimate::Reading readings[Capacity];
founderDevices::SignalSample margins[Capacity];
founderDevices::SignalSample leafVpd[Capacity];
founderDevices::SignalSample temperatureDifferences[Capacity], humidityDifferences[Capacity];
founderDevices::SignalSample co2Differences[Capacity], dryingPotentials[Capacity];
struct Graph {
  uint8_t dependency[Capacity] = {};
  uint8_t leafAir[Capacity] = {};
  uint8_t reference[Capacity] = {};
  uint8_t order[Capacity] = {};
  unsigned count = 0;
};
Graph graph;
char boardSuffix[13] = {};
char keys[Capacity][founderDevices::SourceIdBytes] = {};

void formatKey(char (&key)[founderDevices::SourceIdBytes], uint32_t id, const Token& token) {
  if (!id) {
    key[0] = 0;
  } else if (token.empty()) {
    snprintf(key, sizeof(key), "virtual/%s/%lu", boardSuffix, static_cast<unsigned long>(id));
  } else {
    snprintf(key, sizeof(key), "virtual/%08lX%08lX/%lu",
             static_cast<unsigned long>(token.high), static_cast<unsigned long>(token.low),
             static_cast<unsigned long>(id));
  }
}

void updateKeys() {
  for (unsigned i = 0; i < Capacity; ++i) {
    formatKey(keys[i], settings.definitions[i].id, stored.tokens[i]);
  }
}

unsigned findSource(const char* source) {
  if (source && *source) {
    for (unsigned i = 0; i < Capacity; ++i) {
      if (*keys[i] && !strcmp(keys[i], source)) {
        return i;
      }
    }
  }
  return Capacity;
}
Preferences* storage = nullptr;
bool settingsValid = false;
// Keep the last validated graph available for backup and explicit repair.
// A later unverified write must not authorize a new schedule release.
bool writeUnverified = false;
constexpr uint32_t EmptyFingerprint = 2166136261U;
uint32_t registryFingerprint = EmptyFingerprint;

uint32_t fingerprintBytes(const StoredSettings& settingsBlob, size_t length) {
  const auto* bytes = reinterpret_cast<const unsigned char*>(&settingsBlob);
  uint32_t hash = EmptyFingerprint;
  for (size_t i = 0; i < length; ++i) hash = (hash ^ bytes[i]) * 16777619U;
  return hash;
}
uint32_t readAt = 0;
bool hasRead = false;

bool validName(const char* text, size_t length) {
  if (!length || length >= sizeof(Definition::name) || text[0] == ' ' || text[length - 1] == ' ') {
    return false;
  }
  for (size_t i = 0; i < length; ++i) {
    const uint8_t c = text[i];
    if (c < 32 || c == 127) {
      return false;
    }
  }
  return true;
}

bool validSettings(const Settings& candidate) {
  if (candidate.version != CurrentStorageVersion || !candidate.nextId) {
    return false;
  }
  for (unsigned i = 0; i < Capacity; ++i) {
    const auto& entry = candidate.definitions[i];
    if (!entry.id) {
      continue;
    }
    if (entry.id >= candidate.nextId ||
        !validName(entry.name, strnlen(entry.name, sizeof(entry.name))) ||
        !founderDevices::validSourceId(entry.temperature, strnlen(entry.temperature, sizeof(entry.temperature))) ||
        !founderDevices::validSourceId(entry.humidity, strnlen(entry.humidity, sizeof(entry.humidity)))) {
      return false;
    }
    for (unsigned j = 0; j < i; ++j) {
      const auto& prior = candidate.definitions[j];
      if (prior.id && (prior.id == entry.id || !strcmp(prior.name, entry.name))) {
        return false;
      }
    }
  }
  return true;
}

unsigned findDefinition(const Settings& definitions, uint32_t id) {
  for (unsigned i = 0; id && i < Capacity; ++i) {
    if (definitions.definitions[i].id == id) {
      return i;
    }
  }
  return Capacity;
}

bool visit(unsigned slot, Graph& next, uint8_t (&depths)[Capacity]) {
  constexpr uint8_t Visiting = 255;
  auto& depth = depths[slot];
  if (depth) {
    return depth != Visiting;
  }
  depth = Visiting;
  uint8_t levels = 1;
  for (const unsigned dependency : {next.dependency[slot], next.leafAir[slot]}) {
    if (dependency >= Capacity) continue;
    if (!visit(dependency, next, depths)) return false;
    if (depths[dependency] >= levels) levels = depths[dependency] + 1;
  }
  depth = levels;
  if (depth > MaxGraphDepth) {
    return false;
  }
  next.order[next.count++] = slot;
  return true;
}

bool validLeaf(const LeafInputs& leaf) {
  switch (leaf.mode) {
    case LeafMode::Off: return !*leaf.temperature && leaf.offsetK == 0;
    case LeafMode::Measured:
      return founderDevices::validSourceId(leaf.temperature, strnlen(leaf.temperature, sizeof(leaf.temperature))) &&
             strncmp(leaf.temperature, "virtual/", 8) != 0 && leaf.offsetK == 0;
    case LeafMode::Estimated:
      return !*leaf.temperature && isfinite(leaf.offsetK) && fabsf(leaf.offsetK) <= 100.0f;
  }
  return false;
}

bool validCo2(const Co2Inputs& co2) {
  return founderDevices::validSourceId(co2.source, strnlen(co2.source, sizeof(co2.source))) &&
         founderDevices::validSourceId(co2.reference, strnlen(co2.reference, sizeof(co2.reference))) &&
         !isNamedSource(co2.source) && !isNamedSource(co2.reference) && strcmp(co2.source, co2.reference);
}

bool validDrying(const DryingInputs& drying) {
  switch (drying.mode) {
    case PressureMode::Off:
    case PressureMode::Standard:
      return !*drying.local && !*drying.reference;
    case PressureMode::Measured:
      return founderDevices::validSourceId(drying.local, strnlen(drying.local, sizeof(drying.local))) &&
             founderDevices::validSourceId(drying.reference, strnlen(drying.reference, sizeof(drying.reference))) &&
             !isNamedSource(drying.local) && !isNamedSource(drying.reference);
  }
  return false;
}

bool compileGraph(const StoredSettings& candidate, Graph& next) {
  for (unsigned i = 0; i < Capacity; ++i) {
    next.dependency[i] = Capacity;
    next.reference[i] = Capacity;
    if (candidate.references[i]) {
      const unsigned reference = findDefinition(candidate.definitions, candidate.references[i]);
      if (!candidate.definitions.definitions[i].id || reference == i || reference == Capacity) {
        return false;
      }
      next.reference[i] = reference;
    }
    const auto& drying = candidate.drying[i];
    if (!validDrying(drying) || (drying.mode != PressureMode::Off && next.reference[i] >= Capacity)) {
      return false;
    }
    const auto& leaf = candidate.leaves[i];
    if (!validLeaf(leaf) || (!candidate.definitions.definitions[i].id && leaf.mode != LeafMode::Off)) {
      return false;
    }
    next.leafAir[i] = findDefinition(candidate.definitions, candidate.leafAir[i]);
    if (candidate.leafAir[i] && (leaf.mode == LeafMode::Off || next.leafAir[i] == Capacity)) {
      return false;
    }
    const auto& co2 = candidate.co2[i];
    if (co2.enabled() && (!candidate.definitions.definitions[i].id || !validCo2(co2))) {
      return false;
    }
    const auto& margin = candidate.margins[i];
    if (!margin.dewPointId && !*margin.surface) {
      continue;
    }
    const unsigned dependency = findDefinition(candidate.definitions, margin.dewPointId);
    if (!candidate.definitions.definitions[i].id || dependency == Capacity ||
        !founderDevices::validSourceId(margin.surface, strnlen(margin.surface, sizeof(margin.surface))) ||
        !strncmp(margin.surface, "virtual/", 8)) {
      return false;
    }
    next.dependency[i] = dependency;
  }
  uint8_t depths[Capacity] = {};
  for (unsigned i = 0; i < Capacity; ++i) {
    if (candidate.definitions.definitions[i].id && !visit(i, next, depths)) {
      return false;
    }
  }
  return true;
}

bool isReferenced(unsigned slot) {
  for (unsigned i = 0; i < graph.count; ++i) {
    const unsigned dependent = graph.order[i];
    if (graph.dependency[dependent] == slot || graph.leafAir[dependent] == slot ||
        graph.reference[dependent] == slot) {
      return true;
    }
  }
  return false;
}

bool copyText(JsonString text, char* output, size_t capacity) {
  if (!text || !text.size() || text.size() >= capacity || strlen(text.c_str()) != text.size()) {
    return false;
  }
  strcpy(output, text.c_str());
  return true;
}

bool readCo2(JsonObjectConst object, Co2Inputs& result) {
  return copyText(object["source"].as<JsonString>(), result.source, sizeof(result.source)) &&
         copyText(object["reference_source"].as<JsonString>(), result.reference, sizeof(result.reference)) &&
         validCo2(result);
}

void appendCo2(JsonObject item, const Co2Inputs& co2) {
  auto target = item["co2_comparison"].to<JsonObject>();
  target["source"] = co2.source;
  target["reference_source"] = co2.reference;
}

bool readDrying(JsonObjectConst object, DryingInputs& drying) {
  if (object["pressure_mode"] == "standard") {
    drying.mode = PressureMode::Standard;
    return object["pressure_source"].isUnbound() && object["reference_pressure_source"].isUnbound();
  }
  if (object["pressure_mode"] == "measured") {
    drying.mode = PressureMode::Measured;
    return copyText(object["pressure_source"].as<JsonString>(), drying.local, sizeof(drying.local)) &&
           copyText(object["reference_pressure_source"].as<JsonString>(), drying.reference,
                    sizeof(drying.reference)) && validDrying(drying);
  }
  return false;
}

void appendDrying(JsonObject item, const DryingInputs& drying) {
  auto output = item["drying_potential"].to<JsonObject>();
  output["pressure_mode"] = drying.mode == PressureMode::Standard ? "standard" : "measured";
  if (drying.mode == PressureMode::Measured) {
    output["pressure_source"] = drying.local;
    output["reference_pressure_source"] = drying.reference;
  }
}

bool readMargin(JsonObjectConst object, MarginInputs& result) {
  if (object.isNull() || object["surface_signal"] != TemperatureQuantity ||
      object["dew_point_signal"] != DewPointQuantity || !object["dew_point_source_id"].is<uint32_t>() ||
      !object["dew_point_source_id"].as<uint32_t>() ||
      !copyText(object["surface_temperature_source"].as<JsonString>(), result.surface, sizeof(result.surface))) {
    return false;
  }
  result.dewPointId = object["dew_point_source_id"];
  return true;
}

void appendMargin(JsonObject item, const MarginInputs& margin) {
  if (!margin.dewPointId) {
    return;
  }
  auto target = item["margin"].to<JsonObject>();
  target["surface_temperature_source"] = margin.surface;
  target["surface_signal"] = TemperatureQuantity;
  target["dew_point_source_id"] = margin.dewPointId;
  target["dew_point_signal"] = DewPointQuantity;
}

bool readLeaf(JsonObjectConst object, LeafInputs& leaf, uint32_t& airId) {
  const auto mode = object["mode"];
  const bool linked = mode == "measured_named_air" || mode == "estimated_named_air";
  if (linked) {
    if (object["vapor_pressure_signal"] != VaporQuantity || !object["vapor_pressure_source_id"].is<uint32_t>() ||
        !object["vapor_pressure_source_id"].as<uint32_t>()) return false;
    airId = object["vapor_pressure_source_id"];
  }
  if ((mode == "measured" || mode == "measured_named_air") && object.size() == (linked ? 5u : 3u)) {
    leaf.mode = LeafMode::Measured;
    return object["temperature_signal"] == TemperatureQuantity &&
           object["offset_k"].isUnbound() &&
           copyText(object["temperature_source"].as<JsonString>(), leaf.temperature,
                    sizeof(leaf.temperature)) && validLeaf(leaf);
  }
  if ((mode == "estimated" || mode == "estimated_named_air") && object.size() == (linked ? 4u : 2u) &&
      object["offset_k"].is<float>() &&
      object["temperature_source"].isUnbound() && object["temperature_signal"].isUnbound()) {
    leaf.mode = LeafMode::Estimated;
    leaf.offsetK = object["offset_k"];
    return validLeaf(leaf);
  }
  return false;
}

void appendLeaf(JsonObject item, const LeafInputs& leaf, uint32_t airId) {
  auto output = item["leaf_vpd"].to<JsonObject>();
  if (airId) {
    output["vapor_pressure_source_id"] = airId;
    output["vapor_pressure_signal"] = VaporQuantity;
  }
  if (leaf.mode == LeafMode::Measured) {
    output["mode"] = airId ? "measured_named_air" : "measured";
    output["temperature_source"] = leaf.temperature;
    output["temperature_signal"] = TemperatureQuantity;
  } else {
    output["mode"] = airId ? "estimated_named_air" : "estimated";
    output["offset_k"] = leaf.offsetK;
  }
}

bool commit(StoredSettings& next, String& message, bool validateOnly = false) {
  Graph plan;
  if (!compileGraph(next, plan)) {
    message = "Invalid virtual dependency: check references, cycles and nesting limit";
    return false;
  }
  if (validateOnly) {
    return true;
  }
  next.definitions.version = storageVersion(next);
  const size_t bytes = StorageSizes[next.definitions.version - 1];
  const auto result = founderStorage::writeVerified(*storage, StorageKey, &next, bytes);
  const auto fingerprint = fingerprintBytes(next, bytes);
  next.definitions.version = CurrentStorageVersion;
  if (result == founderStorage::StorageWrite::Unverified) {
    writeUnverified = true;
    message = "Could not verify virtual sensor settings; review and save again";
    return false;
  }
  if (result != founderStorage::StorageWrite::Confirmed) {
    message = "Could not save virtual sensor settings";
    return false;
  }
  writeUnverified = false;
  registryFingerprint = fingerprint;
  stored = next;
  graph = plan;
  settingsValid = true;
  updateKeys();
  hasRead = false;
  return true;
}

bool sourceAllowed(JsonString source, const char* previous, SignalId quantity) {
  return source && founderDevices::validSourceId(source.c_str(), source.size()) &&
         (!strcmp(previous, source.c_str()) ||
          founderDevices::knowsInstance({source.c_str(), quantity}));
}
constexpr QuantityInfo Quantities[] = {
    {"climate.air_vpd_kpa", "kPa", "air_vpd_kpa", "quality"},
    {"climate.dew_point_c", "C", "dew_point_c", nullptr},
    {"climate.absolute_humidity_g_m3", "g/m³", "absolute_humidity_g_m3", nullptr},
    {"climate.wet_bulb_estimated_c", "C", "wet_bulb_estimated_c", nullptr},
    {"climate.temperature_difference_k", "K", "temperature_difference_k", "temperature_difference_quality"},
    {"climate.humidity_difference_pp", "pp", "humidity_difference_pp", "humidity_difference_quality"},
    {"climate.co2_difference_ppm", "ppm", "co2_difference_ppm", "co2_difference_quality"},
    {"climate.drying_potential_g_kg", "g/kg", "drying_potential_g_kg", "drying_potential_quality"},
    {"climate.drying_potential_estimated_g_kg", "g/kg", "drying_potential_g_kg", "drying_potential_quality"},
    {"climate.dew_point_margin_k", "K", "dew_point_margin_k", "dew_point_margin_quality"},
    {"climate.leaf_vpd_kpa", "kPa", "leaf_vpd_kpa", "leaf_vpd_quality"},
    {"climate.leaf_vpd_estimated_kpa", "kPa", "leaf_vpd_kpa", "leaf_vpd_quality"},
    {"climate.saturation_vapor_pressure_kpa", "kPa", "saturation_vapor_pressure_kpa", nullptr},
    {VaporQuantity, "kPa", "vapor_pressure_kpa", nullptr},
};
static_assert(sizeof(Quantities) / sizeof(Quantities[0]) == unsigned(Quantity::Count),
              "Each named quantity needs metadata");

bool namedSample(unsigned slot, Quantity quantity, uint32_t now, founderDevices::SignalSample& sample) {
  using grovaSignal::Quality;
  const auto& air = readings[slot];
  const founderDevices::SignalSample* derived = nullptr;
  using Air = grovaClimate::AirValues;
  float Air::*field = nullptr;
  switch (quantity) {
    case Quantity::AirVpd: field = &Air::vpdKpa; break;
    case Quantity::DewPoint: field = &Air::dewPointC; break;
    case Quantity::AbsoluteHumidity: field = &Air::absoluteHumidityGm3; break;
    case Quantity::WetBulb: field = &Air::wetBulbEstimatedC; break;
    case Quantity::SaturationVaporPressure: field = &Air::saturationKpa; break;
    case Quantity::VaporPressure: field = &Air::vaporKpa; break;
    case Quantity::TemperatureDifference:
      if (graph.reference[slot] >= Capacity) return false;
      derived = &temperatureDifferences[slot];
      break;
    case Quantity::HumidityDifference:
      if (graph.reference[slot] >= Capacity) return false;
      derived = &humidityDifferences[slot];
      break;
    case Quantity::Co2Difference:
      if (!stored.co2[slot].enabled()) return false;
      derived = &co2Differences[slot];
      break;
    case Quantity::DryingPotential:
    case Quantity::EstimatedDryingPotential:
      if (stored.drying[slot].mode != (quantity == Quantity::DryingPotential
                                         ? PressureMode::Measured : PressureMode::Standard)) return false;
      derived = &dryingPotentials[slot];
      break;
    case Quantity::DewPointMargin:
      if (!stored.margins[slot].dewPointId) return false;
      derived = &margins[slot];
      break;
    case Quantity::LeafVpd:
    case Quantity::EstimatedLeafVpd:
      if (stored.leaves[slot].mode != (quantity == Quantity::LeafVpd
                                         ? LeafMode::Measured : LeafMode::Estimated)) return false;
      derived = &leafVpd[slot];
      break;
    case Quantity::Count: return false;
  }
  if (!derived && !field) return false;
  sample = derived ? *derived : air.signal(field);
  if (sample.quality != Quality::Missing) {
    sample.ageMs = now - sample.sampledAtMs;
    sample.quality = grovaSignal::classify(sample.value, sample.quality == Quality::Valid,
                                          sample.ageMs, founderAutomation::InputMaxAgeMs);
  }
  if (sample.quality != Quality::Valid) {
    sample.value = NAN;
  }
  return true;
}

}  // namespace

bool isNamedSource(const char* source) {
  return source && !strncmp(source, "virtual/", 8);
}

bool sourceMissingFromRegistry(const char* source) {
  return settingsValid && isNamedSource(source) && findSource(source) == Capacity;
}

bool knowsSignal(const char* source, Quantity quantity) {
  const unsigned slot = findSource(source);
  founderDevices::SignalSample sample;
  return slot < Capacity && namedSample(slot, quantity, millis(), sample);
}

const QuantityInfo& quantityInfo(Quantity quantity) {
  return Quantities[unsigned(quantity)];
}

bool visitSourceQuality(const char* quantity, uint32_t now, founderDevices::SourceQualityVisitor visitor, void* context) {
  unsigned id = 0;
  for (; id < unsigned(Quantity::Count); ++id) {
    if (!strcmp(quantity, Quantities[id].id)) break;
  }
  if (id == unsigned(Quantity::Count)) return true;
  for (unsigned slot = 0; slot < Capacity; ++slot) {
    founderDevices::SignalSample sample;
    if (!settings.definitions[slot].id || !namedSample(slot, static_cast<Quantity>(id), now, sample)) continue;
    if (!visitor(context, keys[slot], grovaSignal::label(sample.quality))) return false;
  }
  return true;
}

founderDevices::SignalSample readSample(const char* source, Quantity quantity, uint32_t now) {
  loop(now);
  const unsigned slot = findSource(source);
  founderDevices::SignalSample sample;
  if (slot < Capacity) {
    namedSample(slot, quantity, now, sample);
  }
  return sample;
}
founderAutomation::Reading readSignal(const char* source, Quantity quantity) {
  const auto sample = readSample(source, quantity, millis());
  return {sample.value, sample.quality == grovaSignal::Quality::Valid, sample.ageMs};
}

unsigned namedCount() {
  return graph.count;
}

const char* readClimatePage(unsigned index, grovaClimate::AirValues& values,
                            LeafAndCondensation* detail) {
  const uint32_t now = millis();
  loop(now);
  values = {};
  for (unsigned slot = 0; slot < Capacity; ++slot) {
    if (!*keys[slot]) continue;
    if (index != 0) {
      --index;
      continue;
    }
    const auto read = [&](Quantity quantity) {
      founderDevices::SignalSample sample;
      namedSample(slot, quantity, now, sample);
      return sample.value;
    };
    if (detail) {
      detail->estimatedLeaf = stored.leaves[slot].mode == LeafMode::Estimated;
      detail->leafVpd = read(detail->estimatedLeaf ? Quantity::EstimatedLeafVpd : Quantity::LeafVpd);
      detail->dewPointMargin = read(Quantity::DewPointMargin);
    }
    values.saturationKpa = read(Quantity::SaturationVaporPressure);
    values.vaporKpa = read(Quantity::VaporPressure);
    values.vpdKpa = read(Quantity::AirVpd);
    values.dewPointC = read(Quantity::DewPoint);
    values.absoluteHumidityGm3 = read(Quantity::AbsoluteHumidity);
    values.wetBulbEstimatedC = read(Quantity::WetBulb);
    return settings.definitions[slot].name;
  }
  return nullptr;
}

void forEachSignal(uint32_t now, SignalVisitor visitor) {
  const auto visitRange = [&](unsigned slot, Quantity first, Quantity end) {
    for (unsigned q = unsigned(first); q < unsigned(end); ++q) {
      founderDevices::SignalSample sample;
      const auto quantity = static_cast<Quantity>(q);
      if (namedSample(slot, quantity, now, sample)) {
        visitor(keys[slot], quantity, sample);
      }
    }
  };
  // Keep baseline air series ahead of optional quantities when history is full.
  for (unsigned i = 0; i < Capacity; ++i) {
    if (*keys[i]) visitRange(i, Quantity::AirVpd, Quantity::TemperatureDifference);
  }
  for (unsigned n = 0; n < graph.count; ++n) {
    visitRange(graph.order[n], Quantity::TemperatureDifference, Quantity::DryingPotential);
  }
  for (unsigned n = 0; n < graph.count; ++n) {
    visitRange(graph.order[n], Quantity::DryingPotential, Quantity::DewPointMargin);
  }
  for (unsigned i = 0; i < Capacity; ++i) {
    if (*keys[i]) visitRange(i, Quantity::DewPointMargin, Quantity::LeafVpd);
  }
  for (unsigned i = 0; i < Capacity; ++i) {
    if (*keys[i]) visitRange(i, Quantity::LeafVpd, Quantity::Count);
  }
}

void begin(Preferences& prefs, bool storageReady, const char* controllerSuffix) {
  snprintf(boardSuffix, sizeof(boardSuffix), "%s", controllerSuffix);
  stored = StoredSettings{};
  settings.version = CurrentStorageVersion;
  graph = Graph{};
  updateKeys();
  storage = storageReady ? &prefs : nullptr;
  settingsValid = storageReady;
  writeUnverified = false;
  registryFingerprint = EmptyFingerprint;
  hasRead = false;
  if (!storage) return;
  const auto presence = founderStorage::probeKey(*storage, StorageKey);
  if (presence != founderStorage::KeyState::Present) {
    settingsValid = presence == founderStorage::KeyState::Missing;
    return;
  }
  StoredSettings saved;
  const size_t length = storage->getBytesLength(StorageKey);
  bool found = false;
  for (uint32_t version = 1; version <= CurrentStorageVersion; ++version) {
    if (length == StorageSizes[version - 1]) {
      found = storage->getBytes(StorageKey, &saved, length) == length &&
              saved.definitions.version == version;
      // The v8 writer always records at least one link. An empty suffix
      // would reinterpret named air as local air for the same leaf signal.
      if (found && version == 8 && !hasNamedLeafAir(saved)) found = false;
      break;
    }
  }
  if (found) registryFingerprint = fingerprintBytes(saved, length);
  saved.definitions.version = CurrentStorageVersion;
  Graph plan;
  if (!found || !validSettings(saved.definitions) || !compileGraph(saved, plan)) {
    settingsValid = false;
    return;
  }
  stored = saved;
  graph = plan;
  updateKeys();
}

bool usesSensor(const char* source) {
  for (unsigned i = 0; i < Capacity; ++i) {
    const auto& d = settings.definitions[i];
    if (d.id && (!strcmp(d.temperature, source) || !strcmp(d.humidity, source) ||
        !strcmp(stored.margins[i].surface, source) || !strcmp(stored.leaves[i].temperature, source) ||
        !strcmp(stored.co2[i].source, source) || !strcmp(stored.co2[i].reference, source) ||
        !strcmp(stored.drying[i].local, source) || !strcmp(stored.drying[i].reference, source))) return true;
  }
  return false;
}

bool releaseFingerprint(uint32_t& value) {
  value = registryFingerprint;
  return settingsValid && !writeUnverified;
}

void loop(uint32_t now) {
  if (hasRead && now - readAt < RefreshMs) {
    return;
  }
  readAt = now;
  hasRead = true;
  const auto read = [now](const char* source, SignalId quantity) {
    return founderDevices::readInstance({source, quantity}, now);
  };
  // Capture every air signal first. A comparison can reference a later slot
  // or run in both directions without depending on the opposite comparison.
  for (unsigned n = 0; n < graph.count; ++n) {
    const unsigned i = graph.order[n];
    const auto& entry = settings.definitions[i];
    readings[i] = founderDevices::readClimatePair(entry.temperature, entry.humidity, now);
  }
  for (unsigned n = 0; n < graph.count; ++n) {
    const unsigned i = graph.order[n];
    const auto& entry = settings.definitions[i];
    const unsigned referenceSlot = graph.reference[i];
    if (referenceSlot < Capacity) {
      const auto& reference = settings.definitions[referenceSlot];
      const auto& drying = stored.drying[i];
      temperatureDifferences[i] = founderVirtualClimate::difference(
          read(entry.temperature, SIGNAL_CLIMATE_TEMPERATURE_C),
          read(reference.temperature, SIGNAL_CLIMATE_TEMPERATURE_C));
      humidityDifferences[i] = founderVirtualClimate::difference(
          read(entry.humidity, SIGNAL_CLIMATE_HUMIDITY_PCT),
          read(reference.humidity, SIGNAL_CLIMATE_HUMIDITY_PCT));
      if (drying.mode != PressureMode::Off) {
        founderVirtualClimate::PressurePair pressures;
        if (drying.mode == PressureMode::Measured) {
          pressures.local = read(drying.local, SIGNAL_CLIMATE_PRESSURE_HPA);
          pressures.reference = read(drying.reference, SIGNAL_CLIMATE_PRESSURE_HPA);
        }
        dryingPotentials[i] = founderVirtualClimate::dryingPotential(
            readings[i], readings[referenceSlot], drying.mode == PressureMode::Measured ? &pressures : nullptr);
      }
    }
    const auto& co2 = stored.co2[i];
    if (co2.enabled()) {
      co2Differences[i] = founderVirtualClimate::difference(
          read(co2.source, SIGNAL_CLIMATE_CO2_PPM),
          read(co2.reference, SIGNAL_CLIMATE_CO2_PPM));
    }
    const auto& leaf = stored.leaves[i];
    if (leaf.mode != LeafMode::Off) {
      auto leafTemperature = read(leaf.mode == LeafMode::Measured ? leaf.temperature : entry.temperature,
                                  SIGNAL_CLIMATE_TEMPERATURE_C);
      if (leaf.mode == LeafMode::Estimated) leafTemperature.value += leaf.offsetK;
      const unsigned airSlot = graph.leafAir[i] < Capacity ? graph.leafAir[i] : i;
      leafVpd[i] = founderVirtualClimate::leafVpd(readings[airSlot], leafTemperature);
    } else {
      leafVpd[i] = {};
    }
    const unsigned dependency = graph.dependency[i];
    if (dependency < Capacity) {
      const auto surface = read(stored.margins[i].surface, SIGNAL_CLIMATE_TEMPERATURE_C);
      margins[i] = founderVirtualClimate::dewPointMargin(surface, readings[dependency]);
    } else {
      margins[i] = {};
    }
  }
}

bool change(JsonObjectConst request, bool remove, String& message) {
  const auto revision = request["expected_revision"];
  if (!settingsValid || !revision.is<uint32_t>() || revision.as<uint32_t>() != settings.revision ||
      settings.revision == UINT32_MAX) {
    message = "Virtual sensor settings unavailable or changed; reload before saving";
    return false;
  }
  const auto identifier = request["id"];
  const bool creating = identifier.isUnbound();
  if ((!creating && (!identifier.is<uint32_t>() || !identifier.as<uint32_t>())) ||
      (creating && (remove || settings.nextId == UINT32_MAX))) {
    message = "Invalid virtual sensor id";
    return false;
  }
  StoredSettings nextStore = stored;
  auto& next = nextStore.definitions;
  const uint32_t id = identifier.as<uint32_t>();
  unsigned slot = 0;
  while (slot < Capacity && next.definitions[slot].id != id) {
    ++slot;
  }
  if (slot == Capacity) {
    message = creating ? "Virtual sensor limit reached" : "Virtual sensor not found";
    return false;
  }
  auto& entry = next.definitions[slot];
  const bool inUse = !creating && (founderEquipment::usesVirtualSource(keys[slot]) || isReferenced(slot));
  if (remove) {
    if (inUse) {
      message = "Remove virtual sensor dependencies or fan rule bindings before deleting it";
      return false;
    }
    entry = Definition{};
    nextStore.tokens[slot] = {};
    nextStore.margins[slot] = {};
    nextStore.leaves[slot] = {};
    nextStore.leafAir[slot] = 0;
    nextStore.references[slot] = 0;
    nextStore.co2[slot] = {};
    nextStore.drying[slot] = {};
  } else {
    const auto name = request["name"].as<JsonString>();
    const auto temperature = request["temperature_source"].as<JsonString>();
    const auto humidity = request["humidity_source"].as<JsonString>();
    if (!name || !validName(name.c_str(), name.size()) ||
        !sourceAllowed(temperature, entry.temperature, SIGNAL_CLIMATE_TEMPERATURE_C) ||
        !sourceAllowed(humidity, entry.humidity, SIGNAL_CLIMATE_HUMIDITY_PCT)) {
      message = "Provide a name and compatible physical temperature and humidity sources";
      return false;
    }
    if (inUse && (strcmp(entry.temperature, temperature.c_str()) ||
                  strcmp(entry.humidity, humidity.c_str()))) {
      message = "Remove virtual sensor dependencies or fan rule bindings before changing inputs";
      return false;
    }
    if (creating) {
      entry.id = next.nextId++;
      auto& token = nextStore.tokens[slot];
      esp_fill_random(&token, sizeof(token));
      if (token.empty()) {
        message = "Could not allocate a virtual sensor identity";
        return false;
      }
    }
    const auto requestedMargin = request["margin"];
    if (!requestedMargin.isUnbound()) {
      const auto& previous = stored.margins[slot];
      auto& margin = nextStore.margins[slot];
      margin = {};
      if (!requestedMargin.isNull() &&
          (!readMargin(requestedMargin.as<JsonObjectConst>(), margin) ||
           (strcmp(previous.surface, margin.surface) &&
            !founderDevices::knowsInstance({margin.surface, SIGNAL_CLIMATE_TEMPERATURE_C})))) {
        message = "Select a physical temperature and a named dew point";
        return false;
      }
    }
    if (!creating && founderEquipment::usesVirtualSource(keys[slot], founderAutomation::DewPointMarginSignal) &&
        !sameMargin(stored.margins[slot], nextStore.margins[slot])) {
      message = "Remove fan rule binding before changing dew point margin inputs";
      return false;
    }
    const auto requestedLeaf = request["leaf_vpd"];
    if (!requestedLeaf.isUnbound()) {
      auto& leaf = nextStore.leaves[slot];
      leaf = {};
      nextStore.leafAir[slot] = 0;
      if (!requestedLeaf.isNull() &&
          (!readLeaf(requestedLeaf.as<JsonObjectConst>(), leaf, nextStore.leafAir[slot]) ||
           (leaf.mode == LeafMode::Measured &&
            strcmp(stored.leaves[slot].temperature, leaf.temperature) &&
            !founderDevices::knowsInstance({leaf.temperature, SIGNAL_CLIMATE_TEMPERATURE_C})))) {
        message = "Select a physical leaf temperature or enter an estimated offset";
        return false;
      }
    }
    if (!creating && leafRuleBound(keys[slot]) &&
        (!sameLeaf(stored.leaves[slot], nextStore.leaves[slot]) || stored.leafAir[slot] != nextStore.leafAir[slot])) {
      message = "Remove fan rule binding before changing leaf VPD inputs";
      return false;
    }
    const auto reference = request["comparison_reference_id"];
    if (!reference.isUnbound()) {
      if (!reference.isNull() &&
          (!reference.is<uint32_t>() || !reference.as<uint32_t>())) {
        message = "Select a named climate sensor as the comparison reference";
        return false;
      }
      nextStore.references[slot] = reference.as<uint32_t>();
    }
    if (!creating && comparisonRuleBound(keys[slot]) &&
        stored.references[slot] != nextStore.references[slot]) {
      message = "Remove fan rule binding before changing the climate comparison reference";
      return false;
    }
    const auto requestedCo2 = request["co2_comparison"];
    if (!requestedCo2.isUnbound()) {
      auto& co2 = nextStore.co2[slot];
      const auto& previous = stored.co2[slot];
      co2 = {};
      if (!requestedCo2.isNull() &&
          (!readCo2(requestedCo2.as<JsonObjectConst>(), co2) ||
           !sourceAllowed(requestedCo2["source"].as<JsonString>(), previous.source, SIGNAL_CLIMATE_CO2_PPM) ||
           !sourceAllowed(requestedCo2["reference_source"].as<JsonString>(), previous.reference,
                          SIGNAL_CLIMATE_CO2_PPM))) {
        message = "Select two distinct physical CO2 measurements";
        return false;
      }
    }
    if (!creating &&
        founderEquipment::usesVirtualSource(keys[slot], founderAutomation::Co2DifferenceSignal) &&
        !sameCo2(stored.co2[slot], nextStore.co2[slot])) {
      message = "Remove fan rule binding before changing CO2 comparison inputs";
      return false;
    }
    const auto requestedDrying = request["drying_potential"];
    if (!requestedDrying.isUnbound()) {
      auto& drying = nextStore.drying[slot];
      const auto& previous = stored.drying[slot];
      drying = {};
      if (!requestedDrying.isNull() &&
          (!readDrying(requestedDrying.as<JsonObjectConst>(), drying) ||
           (drying.mode == PressureMode::Measured &&
            (!sourceAllowed(requestedDrying["pressure_source"].as<JsonString>(), previous.local,
                            SIGNAL_CLIMATE_PRESSURE_HPA) ||
             !sourceAllowed(requestedDrying["reference_pressure_source"].as<JsonString>(), previous.reference,
                            SIGNAL_CLIMATE_PRESSURE_HPA))))) {
        message = "Select standard pressure or two physical pressure bindings";
        return false;
      }
    }
    if (!creating && dryingRuleBound(keys[slot]) &&
        !sameDrying(stored.drying[slot], nextStore.drying[slot])) {
      message = "Remove fan rule binding before changing drying potential pressure inputs";
      return false;
    }
    if (nextStore.drying[slot].mode != PressureMode::Off && !nextStore.references[slot]) {
      message = "Select a named climate reference before enabling drying potential";
      return false;
    }
    strcpy(entry.name, name.c_str());
    strcpy(entry.temperature, temperature.c_str());
    strcpy(entry.humidity, humidity.c_str());
  }
  ++next.revision;
  if (!validSettings(next)) {
    message = "Virtual sensor names must be unique";
    return false;
  }
  if (!commit(nextStore, message)) {
    return false;
  }
  message = remove ? "Virtual sensor removed" : "Virtual sensor saved";
  return true;
}

static void fillSnapshotRow(JsonObject row, unsigned i, uint32_t now, bool detailed) {
  const auto& entry = settings.definitions[i];
  row["source"] = keys[i];
  row["name"] = entry.name;
  if (detailed) {
    row["id"] = entry.id;
    const bool bound = founderEquipment::usesVirtualSource(keys[i]);
    row["in_use"] = bound || isReferenced(i);
    if (bound) {
      auto locks = row["rule_input_locks"].to<JsonObject>();
      locks["margin"] = founderEquipment::usesVirtualSource(keys[i], founderAutomation::DewPointMarginSignal);
      locks["leaf_vpd"] = leafRuleBound(keys[i]);
      locks["co2"] = founderEquipment::usesVirtualSource(keys[i], founderAutomation::Co2DifferenceSignal);
      locks["comparison"] = comparisonRuleBound(keys[i]);
      locks["drying"] = dryingRuleBound(keys[i]);
    }
    if (stored.drying[i].mode != PressureMode::Off) appendDrying(row, stored.drying[i]);
    if (stored.co2[i].enabled()) appendCo2(row, stored.co2[i]);
    if (stored.references[i]) row["comparison_reference_id"] = stored.references[i];
    if (stored.margins[i].dewPointId) appendMargin(row, stored.margins[i]);
    if (stored.leaves[i].mode != LeafMode::Off) appendLeaf(row, stored.leaves[i], stored.leafAir[i]);
    row["temperature_source"] = entry.temperature;
    row["humidity_source"] = entry.humidity;
  }
  auto signals = row["signals"].to<JsonArray>();
  for (unsigned q = 0; q < unsigned(Quantity::Count); ++q) {
    const auto quantity = static_cast<Quantity>(q);
    founderDevices::SignalSample sample;
    if (!namedSample(i, quantity, now, sample)) continue;
    const auto& info = quantityInfo(quantity);
    auto signal = signals.add<JsonObject>();
    signal["id"] = info.id;
    signal["unit"] = info.unit;
    signal["quality"] = grovaSignal::label(sample.quality);
    if (sample.quality == grovaSignal::Quality::Valid) {
      signal["value"] = sample.value;
      if (detailed) row[info.statusField] = sample.value;
    } else {
      signal["value"] = nullptr;
      if (detailed) row[info.statusField] = nullptr;
    }
    if (detailed && info.qualityField) row[info.qualityField] = grovaSignal::label(sample.quality);
    if (sample.ageMs == UINT32_MAX) {
      signal["sampled_at_ms"] = nullptr;
      signal["age_ms"] = nullptr;
    } else {
      signal["sampled_at_ms"] = sample.sampledAtMs;
      signal["age_ms"] = sample.ageMs;
    }
    if (detailed && quantity == Quantity::AirVpd) {
      row["sampled_at_ms"] = signal["sampled_at_ms"];
      row["age_ms"] = signal["age_ms"];
    }
  }
}

static bool appendSnapshot(String& output, bool detailed, uint32_t now) {
  constexpr size_t MaxTelemetryBytes = 16 * 1024;
  constexpr char Items[] = ",\"items\":[";
  constexpr char End[] = "]}";
  const size_t start = output.length();
  loop(now);
  JsonDocument document;
  auto row = document.to<JsonObject>();
  if (!detailed) row["version"] = 1;
  row["settings_ok"] = settingsValid && !writeUnverified;
  row["revision"] = settings.revision;
  if (detailed) {
    if (writeUnverified && settingsValid) row["write_unverified"] = true;
    row["backup_restore_available"] = storage != nullptr;
    row["reset_available"] = settingsValid && founderEquipment::settingsReady();
    row["capacity"] = Capacity;
    if (!output.concat("\"virtual_sensors\":")) return false;
  }
  if (!founderJson::appendObject(output, document)) return false;
  output.remove(output.length() - 1);
  if (!output.concat(Items)) return false;
  bool comma = false;
  for (unsigned n = 0; n < Capacity; ++n) {
    if (!settings.definitions[n].id) continue;
    row.clear();
    fillSnapshotRow(row, n, now, detailed);
    if (!detailed) {
      const size_t lengthWithClosing = output.length() + comma + measureJson(row) + sizeof(End) - 1;
      if (lengthWithClosing - start > MaxTelemetryBytes || !output.reserve(lengthWithClosing)) return false;
    }
    if ((comma && !output.concat(',')) || !founderJson::appendObject(output, document)) return false;
    comma = true;
  }
  return output.concat(End);
}

bool appendStatus(String& output, uint32_t now) {
  return appendSnapshot(output, true, now);
}

bool appendTelemetry(String& output, uint32_t now) {
  return appendSnapshot(output, false, now);
}

bool telemetry(String& output) {
  String snapshot;
  if (!appendTelemetry(snapshot)) return false;
  output = std::move(snapshot);
  return true;
}

uint32_t localRevision() {
  return settings.revision;
}

bool reset(JsonVariantConst expectedRevision, String& message) {
  if (!settingsValid || !founderEquipment::settingsReady() || !expectedRevision.is<uint32_t>() ||
      expectedRevision.as<uint32_t>() != settings.revision || settings.revision == UINT32_MAX) {
    message = "Virtual sensor or equipment settings unavailable or changed";
    return false;
  }
  for (unsigned i = 0; i < Capacity; ++i) {
    if (settings.definitions[i].id && founderEquipment::usesVirtualSource(keys[i])) {
      message = "Remove equipment or fan rule bindings before resetting virtual sensors";
      return false;
    }
  }
  if (namedCount() || writeUnverified) {
    StoredSettings next{};
    next.definitions.version = CurrentStorageVersion;
    next.definitions.revision = settings.revision + 1;
    next.definitions.nextId = settings.nextId;
    if (!commit(next, message)) return false;
  }
  message = "Virtual sensors reset; operation remains paused";
  return true;
}

bool backup(String& output) {
  if (!settingsValid) {
    return false;
  }
  JsonDocument root;
  root["format"] = "grova-virtual-climate";
  root["version"] = 1;
  root["controller"] = boardSuffix;
  root["next_id"] = settings.nextId;
  auto items = root["items"].to<JsonArray>();
  for (unsigned i = 0; i < Capacity; ++i) {
    const auto& entry = settings.definitions[i];
    if (!entry.id) {
      continue;
    }
    auto item = items.add<JsonObject>();
    item["id"] = entry.id;
    item["name"] = entry.name;
    item["temperature_source"] = entry.temperature;
    item["humidity_source"] = entry.humidity;
    item["source"] = keys[i];
    item["token_high"] = stored.tokens[i].high;
    item["token_low"] = stored.tokens[i].low;
    if (stored.margins[i].dewPointId) {
      if (root["version"].as<unsigned>() < 2) {
        root["version"] = 2;
      }
      appendMargin(item, stored.margins[i]);
    }
    if (stored.leaves[i].mode != LeafMode::Off) {
      if (root["version"].as<unsigned>() < 3) {
        root["version"] = 3;
      }
      appendLeaf(item, stored.leaves[i], stored.leafAir[i]);
    }
    if (stored.references[i]) {
      if (root["version"].as<unsigned>() < 4) {
        root["version"] = 4;
      }
      item["comparison_reference_id"] = stored.references[i];
    }
    if (stored.co2[i].enabled()) {
      if (root["version"].as<unsigned>() < 5) {
        root["version"] = 5;
      }
      appendCo2(item, stored.co2[i]);
    }
    if (stored.drying[i].mode != PressureMode::Off) {
      root["version"] = 6;
      appendDrying(item, stored.drying[i]);
    }
  }
  if (hasNamedLeafAir(stored)) root["version"] = 7;
  return founderJson::writeBoundedObject(output, root, founderEquipment::BackupMaxBytes);
}

bool restoreBackup(JsonObjectConst request, String& message, bool validateOnly, size_t* recordBytes) {
  const auto revision = request["expected_revision"];
  const auto document = request["backup"].as<JsonObjectConst>();
  const auto items = document["items"].as<JsonArrayConst>();
  if (!storage || !revision.is<uint32_t>() || revision.as<uint32_t>() != settings.revision ||
      settings.revision == UINT32_MAX || document.size() != 5 || document["format"] != "grova-virtual-climate" ||
      !document["version"].is<unsigned>() ||
      document["version"].as<unsigned>() < 1 || document["version"].as<unsigned>() > 7 ||
      document["controller"] != boardSuffix || !document["next_id"].is<uint32_t>() ||
      !document["next_id"].as<uint32_t>() || items.isNull() || items.size() > Capacity) {
    message = "Invalid virtual sensor backup, controller, or revision";
    return false;
  }

  StoredSettings next;
  next.definitions.version = CurrentStorageVersion;
  next.definitions.revision = settings.revision + 1;
  const auto savedNextId = document["next_id"].as<uint32_t>();
  next.definitions.nextId = savedNextId > settings.nextId ? savedNextId : settings.nextId;
  unsigned slot = 0;
  for (JsonObjectConst item : items) {
    auto& entry = next.definitions.definitions[slot];
    auto& token = next.tokens[slot];
    auto& margin = next.margins[slot];
    auto& leaf = next.leaves[slot];
    auto& leafAir = next.leafAir[slot];
    auto& reference = next.references[slot];
    auto& co2 = next.co2[slot];
    auto& drying = next.drying[slot++];
    if (!founderJson::allowedKeys(item, {"id", "name", "temperature_source", "humidity_source", "source",
                                      "token_high", "token_low", "margin", "leaf_vpd", "comparison_reference_id",
                                      "co2_comparison", "drying_potential"}) ||
        !item["id"].is<uint32_t>() || !item["id"].as<uint32_t>() ||
        item["id"].as<uint32_t>() >= savedNextId ||
        !item["token_high"].is<uint32_t>() || !item["token_low"].is<uint32_t>() ||
        !copyText(item["name"].as<JsonString>(), entry.name, sizeof(entry.name)) ||
        !copyText(item["temperature_source"].as<JsonString>(), entry.temperature, sizeof(entry.temperature)) ||
        !copyText(item["humidity_source"].as<JsonString>(), entry.humidity, sizeof(entry.humidity)) ||
        isNamedSource(entry.temperature) || isNamedSource(entry.humidity)) {
      message = "Invalid virtual sensor backup entry";
      return false;
    }
    entry.id = item["id"];
    token.high = item["token_high"];
    token.low = item["token_low"];
    char key[founderDevices::SourceIdBytes];
    formatKey(key, entry.id, token);
    if (!item["margin"].isUnbound() &&
        (document["version"].as<unsigned>() < 2 || item["margin"].size() != 4 || !readMargin(item["margin"].as<JsonObjectConst>(), margin))) {
      message = "Invalid dew point margin in virtual backup";
      return false;
    }
    if (!item["leaf_vpd"].isUnbound() &&
        (document["version"].as<unsigned>() < 3 || !readLeaf(item["leaf_vpd"].as<JsonObjectConst>(), leaf, leafAir) ||
         (leafAir && document["version"].as<unsigned>() < 7))) {
      message = "Invalid leaf VPD source in virtual backup";
      return false;
    }
    if (!item["comparison_reference_id"].isUnbound()) {
      if (document["version"].as<unsigned>() < 4 || !item["comparison_reference_id"].is<uint32_t>() ||
          !item["comparison_reference_id"].as<uint32_t>()) {
        message = "Invalid comparison reference in virtual backup";
        return false;
      }
      reference = item["comparison_reference_id"];
    }
    if (!item["co2_comparison"].isUnbound() &&
        (document["version"].as<unsigned>() < 5 || item["co2_comparison"].size() != 2 || !readCo2(item["co2_comparison"].as<JsonObjectConst>(), co2))) {
      message = "Invalid CO2 comparison in virtual backup";
      return false;
    }
    if (!item["drying_potential"].isUnbound() &&
        (document["version"].as<unsigned>() < 6 || item["drying_potential"].size() != (item["drying_potential"]["pressure_mode"] == "standard" ? 1u : 3u) ||
         !readDrying(item["drying_potential"].as<JsonObjectConst>(), drying))) {
      message = "Invalid drying potential in virtual backup";
      return false;
    }
    if (item["source"] != key) {
      message = "Invalid virtual sensor backup identity";
      return false;
    }
  }
  if (!validSettings(next.definitions)) {
    message = "Invalid or duplicate virtual sensor definitions";
    return false;
  }
  const auto supports = [](const char* source, SignalId quantity) {
    return founderDevices::supportsReference({source, quantity});
  };
  for (unsigned i = 0; i < slot; ++i) {
    const auto& entry = next.definitions.definitions[i];
    const auto& margin = next.margins[i];
    const auto& leaf = next.leaves[i];
    const auto& co2 = next.co2[i];
    const auto& drying = next.drying[i];
    if (!supports(entry.temperature, SIGNAL_CLIMATE_TEMPERATURE_C) ||
        !supports(entry.humidity, SIGNAL_CLIMATE_HUMIDITY_PCT) ||
        (margin.dewPointId && !supports(margin.surface, SIGNAL_CLIMATE_TEMPERATURE_C)) ||
        (leaf.mode == LeafMode::Measured && !supports(leaf.temperature, SIGNAL_CLIMATE_TEMPERATURE_C)) ||
        (co2.enabled() && (!supports(co2.source, SIGNAL_CLIMATE_CO2_PPM) ||
                           !supports(co2.reference, SIGNAL_CLIMATE_CO2_PPM))) ||
        (drying.mode == PressureMode::Measured && (!supports(drying.local, SIGNAL_CLIMATE_PRESSURE_HPA) ||
                                                   !supports(drying.reference, SIGNAL_CLIMATE_PRESSURE_HPA)))) {
      message = "Unsupported physical sensor reference in virtual backup";
      return false;
    }
  }
  bool boundMargin[Capacity] = {};
  bool boundLeaf[Capacity] = {};
  bool boundComparison[Capacity] = {};
  for (unsigned i = 0; i < Capacity; ++i) {
    boundMargin[i] = *keys[i] &&
        founderEquipment::usesVirtualSource(keys[i], founderAutomation::DewPointMarginSignal);
    boundComparison[i] = *keys[i] && comparisonRuleBound(keys[i]);
    boundLeaf[i] = *keys[i] && leafRuleBound(keys[i]);
  }
  for (unsigned i = 0; i < Capacity; ++i) {
    if (!*keys[i]) continue;
    bool used = founderEquipment::usesVirtualSource(keys[i]);
    for (unsigned n = 0; n < Capacity && !used; ++n) {
      const auto id = settings.definitions[i].id;
      used = (boundMargin[n] && stored.margins[n].dewPointId == id) ||
             (boundLeaf[n] && stored.leafAir[n] == id) ||
             (boundComparison[n] && stored.references[n] == id);
    }
    if (!used) continue;
    const bool boundDrying = dryingRuleBound(keys[i]);
    const bool boundCo2 = founderEquipment::usesVirtualSource(keys[i], founderAutomation::Co2DifferenceSignal);
    bool preserved = false;
    for (unsigned j = 0; j < Capacity; ++j) {
      const auto& candidate = next.definitions.definitions[j];
      char key[founderDevices::SourceIdBytes];
      formatKey(key, candidate.id, next.tokens[j]);
      const auto& existing = settings.definitions[i];
      if (!strcmp(keys[i], key) && !strcmp(existing.temperature, candidate.temperature) &&
          !strcmp(existing.humidity, candidate.humidity) &&
          (!boundMargin[i] ||
           sameMargin(stored.margins[i], next.margins[j])) &&
          (!boundLeaf[i] || (sameLeaf(stored.leaves[i], next.leaves[j]) && stored.leafAir[i] == next.leafAir[j])) &&
          (!boundCo2 || sameCo2(stored.co2[i], next.co2[j])) &&
          (!boundComparison[i] || stored.references[i] == next.references[j]) &&
          (!boundDrying || sameDrying(stored.drying[i], next.drying[j]))) {
        preserved = true;
        break;
      }
    }
    if (!preserved) {
      message = "Backup changes a virtual sensor used by a saved fan rule";
      return false;
    }
  }
  if (validateOnly && recordBytes) *recordBytes = StorageSizes[storageVersion(next) - 1];
  return commit(next, message, validateOnly);
}
}  // namespace founderVirtualSensors
