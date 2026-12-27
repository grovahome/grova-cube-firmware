#pragma once

#include "controller/ltr390_sensor.h"
#include "modules/signal_registry.h"

namespace founderDevices {
enum Type : uint8_t { SHT, AHT, BOSCH, VEML, SCD, LTR };

namespace catalog {
constexpr int ChannelCount = 8;
constexpr unsigned LaneCount = ChannelCount + 1;  // Include the direct bus.

// Probe order breaks ties between equal-priority sources. The binding slot
// is part of the persisted sensor identity and must not follow array order.
constexpr uint8_t NoBinding = 0xff;
constexpr unsigned BindingsPerLane = 3;
struct Candidate {
  Type type;
  uint8_t address;
  uint8_t bindingSlot;
  constexpr Candidate(Type driver, uint8_t addr, uint8_t slot = NoBinding)
      : type(driver), address(addr), bindingSlot(slot) {}
};
constexpr Candidate Candidates[] = {
    {SHT, 0x44, 0}, {SHT, 0x45, 1}, {AHT, 0x38},    {BOSCH, 0x76},
    {BOSCH, 0x77},  {VEML, 0x10},   {SCD, 0x62, 2}, {LTR, ltr390::Address}};
constexpr unsigned CandidateCount = sizeof(Candidates) / sizeof(Candidates[0]);
constexpr unsigned DeviceCount = LaneCount * CandidateCount;

// Lower ranks win temperature and humidity independently. A driver may
// provide one more quantity through Device::extra.
constexpr uint8_t NoClimate = 0xff;
struct Model {
  const char* name;
  uint8_t climateRank;
  bool humidity;
  SignalId extra;

  bool supports(SignalId id) const {
    return (id == SIGNAL_CLIMATE_TEMPERATURE_C && climateRank != NoClimate) ||
           (id == SIGNAL_CLIMATE_HUMIDITY_PCT && humidity) ||
           (extra != SIGNAL_COUNT && id == extra);
  }
};

// Indexed by Type. Both Bosch variants share a probe and driver.
constexpr Model Models[] = {
    {"SHT4x", 0, true, SIGNAL_COUNT},
    {"AHT20", 1, true, SIGNAL_COUNT},
    {"BME280", 3, true, SIGNAL_CLIMATE_PRESSURE_HPA},
    {"VEML7700", NoClimate, false, SIGNAL_LIGHT_LUX},
    {"SCD41", 2, true, SIGNAL_CLIMATE_CO2_PPM},
    {"LTR390", NoClimate, false, SIGNAL_LIGHT_UV_INDEX}};
constexpr Model Bmp280 = {"BMP280", Models[BOSCH].climateRank, false, Models[BOSCH].extra};
// Keep invalid array indices out of the scan, including in firmware-only builds.
constexpr bool validCandidates(unsigned n) {
  return n == 0 || (Candidates[n - 1].address < 128 &&
                    Candidates[n - 1].type < sizeof(Models) / sizeof(Models[0]) &&
                    (Candidates[n - 1].bindingSlot == NoBinding ||
                     Candidates[n - 1].bindingSlot < BindingsPerLane) && validCandidates(n - 1));
}
static_assert(CandidateCount && validCandidates(CandidateCount), "Invalid physical sensor catalog");
static_assert(BindingsPerLane == 3 && LaneCount == 9, "Migrate persisted serial positions before resizing");
}  // namespace catalog
}  // namespace founderDevices
