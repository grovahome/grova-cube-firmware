#pragma once

#include "boards/grova_core_s3.h"
#include "controller/ltr390_sensor.h"
#include "controller/single_sensor.h"
#include "controller/vl53l0x_sensor.h"
#include "modules/signal_registry.h"

namespace founderDevices {
enum Type : uint8_t { SHT, AHT, BOSCH, VEML, SCD, LTR, SINGLE };

namespace catalog {
constexpr int ChannelCount = 8;
constexpr unsigned LaneCount = ChannelCount + 1;  // Include the direct bus.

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

// Indexed by Type for the built-in protocols. Both Bosch variants share a probe and driver.
constexpr Model Models[] = {
    {"SHT4x", 0, true, SIGNAL_COUNT},
    {"AHT20", 1, true, SIGNAL_COUNT},
    {"BME280", 3, true, SIGNAL_CLIMATE_PRESSURE_HPA},
    {"VEML7700", NoClimate, false, SIGNAL_LIGHT_LUX},
    {"SCD41", 2, true, SIGNAL_CLIMATE_CO2_PPM},
    {"LTR390", NoClimate, false, SIGNAL_LIGHT_UV_INDEX}};
constexpr Model Bmp280 = {"BMP280", Models[BOSCH].climateRank, false, Models[BOSCH].extra};
static_assert(sizeof(Models) / sizeof(Models[0]) == SINGLE, "Missing built-in sensor");

// Probe order breaks ties between equal-priority sources. The binding slot
// is part of the persisted sensor identity and must not follow array order.
constexpr uint8_t NoBinding = 0xff;
constexpr unsigned BindingsPerLane = 3;
struct Candidate {
  Type type;
  uint8_t address;
  uint8_t bindingSlot;
  Model model;
  SingleSensor& (*onLane)(unsigned);
  constexpr Candidate(Type driver, uint8_t addr, uint8_t slot = NoBinding)
      : type(driver), address(addr), bindingSlot(slot), model(Models[driver]), onLane(nullptr) {}
  constexpr Candidate(uint8_t addr, Model spec, SingleSensor& (*factory)(unsigned))
      : type(SINGLE), address(addr), bindingSlot(NoBinding), model(spec), onLane(factory) {}
};

template <class Driver> SingleSensor& onLane(unsigned lane) {
  static Driver sensors[LaneCount];
  return sensors[lane];
}

// A single-value driver needs one registration. No device-loop dispatch changes.
template <class Driver> constexpr Candidate single(const char* name, SignalId signal) {
  return Candidate(Driver::Address, {name, NoClimate, false, signal}, onLane<Driver>);
}
constexpr Candidate Candidates[] = {
    {SHT, 0x44, 0}, {SHT, 0x45, 1}, {AHT, 0x38},    {BOSCH, 0x76},
    {BOSCH, 0x77},  {VEML, 0x10},   {SCD, 0x62, 2}, {LTR, ltr390::Address},
    single<Vl53l0xSensor>("VL53L0X", SIGNAL_DISTANCE_MM)};
constexpr unsigned CandidateCount = sizeof(Candidates) / sizeof(Candidates[0]);
constexpr unsigned DeviceCount = LaneCount * CandidateCount;

// Keep source IDs machine-readable and leave room for "@root0/0xNN" and NUL.
constexpr bool validModelName(const char* name, unsigned n = 0) {
  return !name[n] ? n > 0 : n < 28 &&
      ((name[n] >= 'a' && name[n] <= 'z') || (name[n] >= 'A' && name[n] <= 'Z') ||
       (name[n] >= '0' && name[n] <= '9')) && validModelName(name, n + 1);
}
constexpr bool sensorAddress(uint8_t address) {
  return address >= 0x08 && address < 0x78 && address != founder::MUX_ADDRESS &&
         address != founder::RTC_ADDRESS && address != 0x3C && address != 0x3D;  // OLED
}
constexpr bool uniqueAddress(unsigned i, unsigned n) {
  return n == 0 || (Candidates[i].address != Candidates[n - 1].address && uniqueAddress(i, n - 1));
}
constexpr bool validCandidates(unsigned n) {
  return n == 0 || (sensorAddress(Candidates[n - 1].address) &&
                    validModelName(Candidates[n - 1].model.name) &&
                    uniqueAddress(n - 1, n - 1) &&
                    (Candidates[n - 1].type != SINGLE || Candidates[n - 1].model.extra < SIGNAL_COUNT) &&
                    (Candidates[n - 1].bindingSlot == NoBinding ||
                     Candidates[n - 1].bindingSlot < BindingsPerLane) && validCandidates(n - 1));
}
static_assert(CandidateCount && validCandidates(CandidateCount),
              "Check sensor names, quantities, serial slots and duplicate or reserved I2C addresses");
static_assert(BindingsPerLane == 3 && LaneCount == 9, "Migrate persisted serial positions before resizing");
}  // namespace catalog
}  // namespace founderDevices
