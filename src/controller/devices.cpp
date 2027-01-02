#include "controller/devices.h"

#include <SensirionI2cScd4x.h>
#include <Wire.h>
#include <math.h>

#include <new>

#include "controller/bosch280_sensor.h"
#include "controller/i2c_bus.h"
#include "controller/mqtt_inputs.h"
#include "controller/sensor_binding.h"
#include "controller/sensor_catalog.h"
#include "controller/sensor_offsets.h"
#include "controller/sensor_source.h"
#include "controller/sensor_profile_probe.h"
#include "controller/soil_ports.h"
#include "controller/climate_memory.h"
#include "controller/virtual_climate.h"
#include "modules/json_append.h"
#include "modules/sensors.h"
#include "modules/signal_registry.h"
namespace founderDevices {
using catalog::CandidateCount;
using catalog::Candidates;
enum class AhtPhase : uint8_t { Idle, Reset, Calibration, Measurement };
enum class VemlPhase : uint8_t { Idle, PowerSave, Enable, Verify };
// Keep the short built-in source buffers. Only installed profiles need
// room for a 28-character user model and their own protocol state.
struct ProfileDevice {
  char source[SourceIdBytes] = {};
  catalog::Model model{};
  founderProfiles::Sensor sensor;
  bool rootChecked = false;
};
static ProfileDevice profiles[founderProfiles::Capacity];
static founderProfiles::Probe profileProbe;
static SoilPorts soilPorts;
static ClimateMemory climateMemory[catalog::ChannelCount];
struct Device {
  int lane;
  Type type;
  uint8_t address, bindingSlot, catalogIndex;
  bool present = false, ready = false, valid = false;
  bool probed = false, isBmp = false;
  bool shtPending = false, ltrResetPending = false, expired = false;
  AhtPhase ahtPhase = AhtPhase::Idle;
  VemlPhase vemlPhase = VemlPhase::Idle;
  uint32_t sampled = 0, probeAt = 0;
  // Each catalogue slot has one protocol. Its SHT/AHT conversion start,
  // VEML warm-up or SCD poll is independent of the retained sample time.
  uint32_t driverTick = 0;
  float temperature = NAN, humidity = NAN, extra = NAN;
  grovaClimate::AirValues climate;
  char source[catalog::LocalSourceBytes] = {};
  Bosch280Sensor* bosch = nullptr;
  SensirionI2cScd4x* scd = nullptr;

  void configure(unsigned index) {
    catalogIndex = index;
    const auto& c = Candidates[index];
    type = c.type;
    address = c.address;
    bindingSlot = c.bindingSlot;
  }
  bool custom() const { return catalogIndex >= CandidateCount; }
  ProfileDevice& profile() const { return profiles[catalogIndex - CandidateCount]; }
  const char* key() const { return custom() ? profile().source : source; }
  SingleSensor& sensor() const {
    if (custom()) return profile().sensor;
    return Candidates[catalogIndex].onLane(lane + 1);
  }
  // An ACK from another chip at the same address is not identification.
  bool listed() const { return present && (type != SINGLE || ready); }
};
static struct DeviceList {
  Device items[catalog::DeviceCount + founderProfiles::Capacity];
  unsigned count = catalog::DeviceCount;
  uint32_t profileRevision = 0;
  Device* begin() { return items; }
  Device* end() { return items + count; }
  Device& operator[](unsigned n) { return items[n]; }
} devices;

static void reloadProfiles() {
  const auto& data = founderProfiles::registry();
  devices.profileRevision = data.ready ? data.table.revision : 0;
  // Keep protocol state and source strings in their stable storage slots.
  // Only the scheduler list is compact, in slot order for source priority.
  unsigned pos = catalog::DeviceCount;
  for (unsigned index = 0; index < founderProfiles::Capacity; ++index) {
    const auto& e = data.table.entries[index];
    const bool existing = pos < devices.count && devices[pos].catalogIndex == CandidateCount + index;
    if (!data.ready || !e.active()) {
      if (existing) {
        --devices.count;
        for (unsigned n = pos; n < devices.count; ++n) devices[n] = devices[n + 1];
      }
      continue;
    }
    if (!existing) {
      for (unsigned n = devices.count; n > pos; --n) devices[n] = devices[n - 1];
      ++devices.count;
    }
    auto& d = devices[pos++];
    auto& p = profiles[index];
    p.rootChecked = false;
    if (existing && d.lane == int(e.channel) && p.sensor.matches(e.profile)) continue;
    p.sensor.configure(e.profile);
    p.model = {e.profile.model, catalog::NoClimate, false, e.profile.signal};
    e.source(p.source);
    d = Device{};
    d.type = SINGLE;
    d.lane = e.channel;
    d.address = e.profile.address;
    d.bindingSlot = catalog::NoBinding;
    d.catalogIndex = CandidateCount + index;
  }
}
// Each lane has two possible SHT addresses and one SCD address.
struct Descriptor {
  uint64_t serial = 0;
  uint32_t replacements = 0;
  bool known = false;
  SensorBinding binding;
};
static Descriptor descriptors[catalog::LaneCount][catalog::BindingsPerLane];

static bool hasSerial(const Device& d) { return d.bindingSlot != catalog::NoBinding; }
static unsigned position(const Device& d) { return catalog::BindingsPerLane * (d.lane + 1) + d.bindingSlot; }
static Descriptor& descriptor(const Device& device) {
  return descriptors[device.lane + 1][device.bindingSlot];
}
static bool bound(const Device& d) {
  return !hasSerial(d) || (descriptor(d).known && descriptor(d).binding.allows(descriptor(d).serial));
}
static void loadBinding(const Device& d) {
  if (!d.ready || !hasSerial(d)) return;
  auto& info = descriptor(d);
  if (info.known && info.binding.unseen()) info.binding.bind(position(d), info.serial);
}

static void rememberSerial(Device& device, uint64_t serial) {
  auto& current = descriptor(device);
  if (current.known && current.serial != serial) {
    if (current.replacements < UINT32_MAX) ++current.replacements;
    device.valid = false;
    device.temperature = device.humidity = device.extra = NAN;
    device.climate = {};
  }
  current.serial = serial;
  current.known = true;
}
static bool root[128] = {};
static bool rootInventoryKnown = false;
static uint32_t refreshed = 0;
static unsigned cursor = 0;
static bool stepsPending = false;
static unsigned rootProbe = CandidateCount;
static bool rootScan[CandidateCount] = {};
static RootScanStatus scanStatus;

RootScanStatus rootScanStatus() {
  return scanStatus;
}
static const catalog::Model& model(const Device& d) {
  if (d.custom()) return d.profile().model;
  return d.isBmp ? catalog::Bmp280 : Candidates[d.catalogIndex].model;
}
static uint8_t crc(const uint8_t* b) {
  uint8_t c = 0xff;
  for (int i = 0; i < 2; ++i) {
    c ^= b[i];
    for (int j = 0; j < 8; ++j) {
      c = (c & 0x80) ? (c << 1) ^ 0x31 : c << 1;
    }
  }
  return c;
}
static bool startShtCommand(Device& d) {
  Wire.beginTransmission(d.address);
  Wire.write(uint8_t(d.ready ? 0xFD : 0x89));
  if (Wire.endTransmission() != 0) return false;
  d.driverTick = millis();
  d.shtPending = true;
  return true;
}
static bool readShtResponse(Device& d, uint8_t* data) {
  if (Wire.requestFrom(d.address, uint8_t(6)) != 6) {
    return false;
  }
  for (int i = 0; i < 6; ++i) {
    data[i] = Wire.read();
  }
  return crc(data) == data[2] && crc(data + 3) == data[5];
}
static constexpr uint8_t VemlConfig = 0x00, VemlPowerSave = 0x03, VemlAls = 0x04;
static constexpr uint16_t VemlGainEighth100ms = 0x1000;
static constexpr float VemlLuxPerCount = 0.4608f;

static bool writeVeml(const Device& d, uint8_t reg, uint16_t value) {
  Wire.beginTransmission(d.address);
  Wire.write(reg);
  Wire.write(uint8_t(value));
  Wire.write(uint8_t(value >> 8));
  return Wire.endTransmission() == 0;
}
static bool readVeml(const Device& d, uint8_t reg, uint16_t& value) {
  Wire.beginTransmission(d.address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(d.address, uint8_t(2)) != 2) {
    return false;
  }
  const auto low = uint8_t(Wire.read());
  const auto high = uint8_t(Wire.read());
  value = uint16_t(low | (uint16_t(high) << 8));
  return true;
}
static void release(Device& d) {
  if (d.type == SHT && d.lane >= 0 && d.address == 0x44) climateMemory[d.lane] = {};
  if (d.type == SINGLE) {
    d.sensor().reset();
    d.valid = false;  // A lost target or sensor must retire the previous range.
  }
  delete d.bosch;
  delete d.scd;
  d.bosch = nullptr;
  d.scd = nullptr;
  // Other drivers keep their last sample through transient failures/reinitialization.
  // Its original timestamp bounds reuse; neither failure nor probe refreshes it.
  d.ready = false;
  d.shtPending = false;
  d.ltrResetPending = false;
  d.ahtPhase = AhtPhase::Idle;
  d.vemlPhase = VemlPhase::Idle;
}

static void disconnect(Device& d) {
  release(d);
  d.present = false;
}

static void markReady(Device& d) {
  d.ready = true;
  if (d.custom()) return;  // Stable for the entire lifetime of the installed profile.
  char previousSource[sizeof(d.source)];
  strcpy(previousSource, d.source);
  catalog::formatSource(model(d), d.lane, d.address, d.source);
  if (strcmp(previousSource, d.source)) {
    d.valid = false;
    d.temperature = d.humidity = d.extra = NAN;
  }
}

static bool serviceVeml(Device& d) {
  switch (d.vemlPhase) {
    case VemlPhase::Idle:
      if (!writeVeml(d, VemlConfig, VemlGainEighth100ms | 1U)) return false;
      d.vemlPhase = VemlPhase::PowerSave;
      return true;
    case VemlPhase::PowerSave:
      if (!writeVeml(d, VemlPowerSave, 0)) return false;
      d.vemlPhase = VemlPhase::Enable;
      return true;
    case VemlPhase::Enable:
      if (!writeVeml(d, VemlConfig, VemlGainEighth100ms)) return false;
      d.driverTick = millis();
      d.vemlPhase = VemlPhase::Verify;
      return true;
    case VemlPhase::Verify: {
      // Verify the gain, integration time and shutdown bit before trusting lux.
      constexpr uint16_t ConfigMask = 0x1BC1;
      uint16_t config = 0;
      if (!readVeml(d, VemlConfig, config) || (config & ConfigMask) != VemlGainEighth100ms) return false;
      d.vemlPhase = VemlPhase::Idle;
      markReady(d);
      return true;
    }
  }
  return false;
}

static bool init(Device& d) {
  if (!d.scd && !d.ltrResetPending) release(d);
  uint8_t bytes[6];
  bool ok = false;
  switch (d.type) {
    case SHT:
      ok = readShtResponse(d, bytes);
      if (ok) rememberSerial(d, uint32_t(bytes[0]) << 24 | uint32_t(bytes[1]) << 16 |
                               uint32_t(bytes[3]) << 8 | bytes[4]);
      break;  // Serial number + CRC identifies supported protocol.
    case SINGLE:
    case AHT:
      return false;  // Serviced separately by the cooperative loop.
    case BOSCH:
      d.bosch = new (std::nothrow) Bosch280Sensor();
      if (!d.bosch || !d.bosch->reset(d.address)) break;
      // A replacement at the same address must never inherit the previous model's values.
      if (d.isBmp != d.bosch->isBmp()) {
        d.isBmp = d.bosch->isBmp();
        d.valid = false;
        d.source[0] = 0;
      }
      return false;
    case VEML:
      return false;  // Initialized cooperatively by serviceVeml().
    case SCD:
      if (!d.scd) {
        d.scd = new (std::nothrow) SensirionI2cScd4x();
        if (!d.scd) break;
        d.scd->begin(Wire, d.address);
        // Sensirion stop_periodic_measurement (0x3f86). The next probe of
        // an unready device is at least 1 s away, exceeding its 500 ms wait.
        Wire.beginTransmission(d.address);
        Wire.write(uint8_t(0x3f));
        Wire.write(uint8_t(0x86));
        Wire.endTransmission();
        return false;
      }
      {
        uint64_t serial = 0;
        ok = d.scd->getSerialNumber(serial) == 0;
        if (ok) {
          rememberSerial(d, serial);
          ok = d.scd->startPeriodicMeasurement() == 0;
        }
        if (ok) d.driverTick = millis();
      }
      break;
    case LTR:
      if (!d.ltrResetPending) {
        d.ltrResetPending = ltr390::startReset();
        return false;  // Unready probes are 1 s apart, well beyond the 10 ms reset wait.
      }
      d.ltrResetPending = false;
      ok = ltr390::enableUv();
      break;
  }
  if (!ok) {
    release(d);
    return false;
  }
  markReady(d);
  return true;
}

static void saveSample(Device& d, float t, float h, float x, uint32_t sampledAt) {
  d.sampled = sampledAt;
  if (!bound(d)) {
    d.valid = false;
    return;  // Require a new measurement after confirmation.
  }
  d.temperature = t;
  d.humidity = h;
  d.extra = x;
  d.climate = grovaClimate::airValues(t, h);
  d.expired = false;
  d.valid = true;
}

static bool validClimate(float t, float h) {
  return isfinite(t) && t >= -40 && t <= 85 && isfinite(h) && h >= 0 && h <= 100;
}

static bool ahtPollDue(const Device& d) {
  const uint32_t elapsed = uint32_t(millis()) - d.driverTick;
  switch (d.ahtPhase) {
    case AhtPhase::Idle: return false;
    case AhtPhase::Reset: return elapsed >= 20;
    case AhtPhase::Calibration: return elapsed >= 10;
    case AhtPhase::Measurement: return elapsed >= 80;
  }
  return false;
}

static bool startAhtPhase(Device& d, AhtPhase phase, uint8_t command, uint8_t parameter = 0) {
  Wire.beginTransmission(d.address);
  Wire.write(command);
  if (phase != AhtPhase::Reset) {
    Wire.write(parameter);
    Wire.write(uint8_t(0));
  }
  const bool acknowledged = Wire.endTransmission() == 0;
  // Some revisions reject the calibration command when already calibrated.
  if (!acknowledged && phase != AhtPhase::Calibration) return false;
  d.ahtPhase = phase;
  d.driverTick = millis();
  return true;
}

static bool serviceAht(Device& d) {
  constexpr uint8_t Busy = 0x80, Calibrated = 0x08;
  constexpr uint32_t PhaseTimeoutMs = 250;
  if (d.ahtPhase == AhtPhase::Idle) {
    if (d.ready) return startAhtPhase(d, AhtPhase::Measurement, 0xAC, 0x33);
    return startAhtPhase(d, AhtPhase::Reset, 0xBA);
  }
  const uint32_t elapsed = uint32_t(millis()) - d.driverTick;
  if (Wire.requestFrom(d.address, uint8_t(1)) != 1) return false;
  const uint8_t status = Wire.read();
  if (status & Busy) return elapsed < PhaseTimeoutMs;
  if (d.ahtPhase == AhtPhase::Reset && !(status & Calibrated)) {
    return startAhtPhase(d, AhtPhase::Calibration, 0xBE, 0x08);
  }
  if (!(status & Calibrated)) return false;
  if (d.ahtPhase == AhtPhase::Measurement) {
    if (elapsed >= founderAutomation::InputMaxAgeMs) return false;
    uint8_t data[6];
    if (Wire.requestFrom(d.address, uint8_t(sizeof(data))) != sizeof(data)) return false;
    for (uint8_t& byte : data) byte = Wire.read();
    if ((data[0] & (Busy | Calibrated)) != Calibrated) return false;
    const uint32_t humidity = (uint32_t(data[1]) << 12) | (uint32_t(data[2]) << 4) | (data[3] >> 4);
    const uint32_t temperature = (uint32_t(data[3] & 0x0F) << 16) | (uint32_t(data[4]) << 8) | data[5];
    const float t = temperature * (200.0f / 0x100000) - 50.0f;
    const float h = humidity * (100.0f / 0x100000);
    if (!validClimate(t, h)) return false;
    saveSample(d, t, h, NAN, d.driverTick);
  } else {
    markReady(d);
  }
  d.ahtPhase = AhtPhase::Idle;
  return true;
}

static bool sample(Device& d) {
  float t = NAN, h = NAN, x = NAN;
  bool ok = false;
  switch (d.type) {
    case SHT: {
      uint8_t b[6];
      ok = readShtResponse(d, b);
      // Consume a late reply, but keep the previous timestamp and start a new conversion next pass.
      if (ok && uint32_t(millis()) - d.driverTick >= founderAutomation::InputMaxAgeMs) return false;
      if (ok) {
        t = -45.0f + 175.0f * uint16_t((b[0] << 8) | b[1]) / 65535.0f;
        h = constrain(-6.0f + 125.0f * uint16_t((b[3] << 8) | b[4]) / 65535.0f, 0.0f, 100.0f);
      }
    } break;
    case SINGLE:
    case AHT:
      return false;
    case BOSCH:
      ok = d.bosch->sample(t, h, x);
      break;
    case VEML: {
      uint16_t raw = 0;
      ok = readVeml(d, VemlAls, raw);
      if (ok) x = raw * VemlLuxPerCount;
      break;
    }
    case SCD: {
      uint16_t co2 = 0;
      bool ready = false;
      d.driverTick = millis();
      if (d.scd->getDataReadyStatus(ready) != 0) {
        release(d);
        return false;
      }
      if (!ready) {
        return d.valid;  // Preserve real sample timestamp until new data arrives.
      }
      ok = d.scd->readMeasurement(co2, t, h) == 0 && co2 > 0;
      x = co2;
    } break;
    case LTR: {
      const auto result = ltr390::sample(x);
      if (result == ltr390::Reading::Waiting) return d.valid;
      ok = result == ltr390::Reading::Sample;
      break;
    }
  }
  if ((d.type == SHT || d.type == SCD) && !validClimate(t, h)) {
    ok = false;
  }
  if ((!isnan(t) && (!isfinite(t) || t < -40 || t > 85)) ||
      (!isnan(h) && (!isfinite(h) || h < 0 || h > 100))) {
    ok = false;
  }
  if (ok) {
    saveSample(d, t, h, x, d.type == SHT ? d.driverTick : uint32_t(millis()));
  } else if (d.type == SCD || d.type == BOSCH) {
    // Reidentify and restart, including stop_periodic_measurement for the SCD.
    release(d);
  } else {
    d.ready = false;
  }
  return ok;
}
static uint32_t sampleAgeMs(const Device& d, uint32_t now = millis()) {
  return now - d.sampled;
}
static bool samplingDue(const Device& d) {
  if (!d.ready) return false;
  if (d.type == SCD) return uint32_t(millis()) - d.driverTick >= 1000;
  if (d.type == VEML && uint32_t(millis()) - d.driverTick < 200) return false;
  return sampleAgeMs(d) >= 2000;
}
// A stale sample cannot become fresh by wrapping its 32-bit age. Keep
// reporting STALE while the age is meaningful, then discard the sample.
static bool hasSample(const Device& d, uint32_t now) {
  return d.valid && (!d.expired || sampleAgeMs(d, now) >= founderAutomation::InputMaxAgeMs);
}
static bool usable(const Device& d, uint32_t now) {
  return d.valid && !d.expired && sampleAgeMs(d, now) < founderAutomation::InputMaxAgeMs;
}
static float measurement(const Device& d, SignalId id) {
  if (id == SIGNAL_CLIMATE_TEMPERATURE_C) return d.temperature;
  if (id == SIGNAL_CLIMATE_HUMIDITY_PCT) return d.humidity;
  return id != SIGNAL_COUNT && model(d).extra == id ? d.extra : NAN;
}
static void publish() {
  const uint32_t now = millis();
  const Device* selected[SIGNAL_COUNT] = {};
  uint8_t bestTemperature = catalog::NoClimate, bestHumidity = catalog::NoClimate;
  for (Device& d : devices) {
    if (!d.valid) continue;
    if (sampleAgeMs(d, now) >= founderAutomation::InputMaxAgeMs) {
      d.expired = true;
    } else if (d.expired) {
      d.valid = false;
    } else {
      const auto& spec = model(d);
      if (spec.climateRank < bestTemperature && isfinite(d.temperature)) {
        selected[SIGNAL_CLIMATE_TEMPERATURE_C] = &d;
        bestTemperature = spec.climateRank;
      }
      if (spec.humidity && spec.climateRank < bestHumidity && isfinite(d.humidity)) {
        selected[SIGNAL_CLIMATE_HUMIDITY_PCT] = &d;
        bestHumidity = spec.climateRank;
      }
      if (spec.extra != SIGNAL_COUNT && !selected[spec.extra]) selected[spec.extra] = &d;
    }
  }
  for (int n = 0; n < SIGNAL_COUNT; ++n) {
    const auto id = static_cast<SignalId>(n);
    const auto* d = selected[n];
    if (!d) {
      signalRegistry_invalidate(id);
      continue;
    }
    // Do not make an old sample look fresh by publishing it on every loop.
    const auto current = signalRegistry_read(id);
    if (current.source != d->key() || current.updatedAtMs != d->sampled) {
      signalRegistry_publishAt(id, measurement(*d, id), d->key(), d->sampled);
    }
  }
}
void begin() {
  soilPorts.invalidate();
  for (auto& memory : climateMemory) memory = {};
  int i = 0;
  for (int lane = -1; lane < catalog::ChannelCount; ++lane) {
    for (unsigned n = 0; n < CandidateCount; ++n) {
      Device& d = devices[i++];
      d.lane = lane;
      d.configure(n);
    }
  }
  devices.count = catalog::DeviceCount;
  reloadProfiles();
  refreshed = millis() - 10000;
  rootProbe = CandidateCount;
  rootInventoryKnown = false;
}
static void scanRootAddress() {
  founderBus::Scope bus;
  if (!bus) {
    soilPorts.invalidate();
    ++scanStatus.scopeFailures;
    rootProbe = CandidateCount;
    return;
  }
  using founderBus::ProbeResult;
  const auto result = founderBus::probeAddress(Candidates[rootProbe].address);
  if (result == ProbeResult::Failed) {
    soilPorts.invalidate();
    ++scanStatus.transportFailures;
    rootProbe = CandidateCount;
    return;
  }
  rootScan[rootProbe] = result == ProbeResult::Present;
  if (++rootProbe == CandidateCount) {
    for (unsigned n = 0; n < CandidateCount; ++n) root[Candidates[n].address] = rootScan[n];
    rootInventoryKnown = true;
    soilPorts.checkRoot();
    ++scanStatus.completed;
    scanStatus.completedAtMs = millis();
  }
}
// Interleave short conversion steps with the normal scan. Even a stuck
// sensor cannot starve the other ports. Each pass still opens just one scope.
static Device& nextDevice() {
  static unsigned pendingCursor = 0;
  static bool regularTurn = false;
  if (stepsPending && !regularTurn) {
    for (unsigned n = 0; n < devices.count; ++n) {
      auto& device = devices[pendingCursor++ % devices.count];
      if (device.type == SINGLE && device.sensor().pending()) {
        regularTurn = true;
        return device;
      }
    }
    stepsPending = false;
  }
  regularTurn = false;
  return devices[cursor++ % devices.count];
}

static void serviceSingle(Device& d) {
  using Progress = SingleSensor::Progress;
  float value = NAN;
  uint32_t at = 0;
  switch (d.sensor().step(millis(), value, at)) {
    case Progress::Waiting: stepsPending = true; return;
    case Progress::Ready:
      markReady(d);
      if (d.sensor().pending()) stepsPending = true;
      return;
    case Progress::Sample: {
      if (!d.ready || !isfinite(value)) {
        d.valid = false;
        return;
      }
      const auto quantity = model(d).extra;
      saveSample(d, quantity == SIGNAL_CLIMATE_TEMPERATURE_C ? value : NAN,
                 quantity == SIGNAL_CLIMATE_HUMIDITY_PCT ? value : NAN, value, at);
      return;
    }
    case Progress::Invalid:
      d.valid = false;
      d.sampled = millis();  // Pace the retry even when the object is out of range.
      return;
    case Progress::Failed: release(d); return;
  }
}

// Limit optional Climate memory checks to one address or page in an idle turn.
// The next turn may be for a different SHT, independently of its sampling rate.
static bool pollClimateMemory() {
  static unsigned next = 0;
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now - last < 30 || !soilPorts.moduleBusReady()) return false;
  last = now;
  for (unsigned i = 0; i < catalog::DeviceCount; ++i) {
    auto& sensor = devices[next++ % catalog::DeviceCount];
    if (sensor.type == SHT && sensor.address == 0x44 && sensor.lane >= 0 && sensor.ready &&
        descriptor(sensor).known && !sensor.shtPending &&
        climateMemory[sensor.lane].poll(sensor.lane, now, descriptor(sensor).serial)) return true;
  }
  return false;
}

void loop() {
  const auto& data = founderProfiles::registry();
  if (devices.profileRevision != (data.ready ? data.table.revision : 0)) reloadProfiles();
  if (profileProbe.poll()) {
    publish();
    return;
  }
  if (rootProbe < CandidateCount) {
    scanRootAddress();
    publish();
    return;
  }
  if (millis() - refreshed >= 10000) {
    refreshed = millis();
    founderBus::refresh();
    // Custom addresses need a fresh isolation check even if a built-in probe fails.
    for (auto& p : profiles) p.rootChecked = false;
    rootProbe = 0;
    publish();
    return;
  }
  if (soilPorts.serviceSweep()) {
    publish();
    return;
  }
  Device& d = nextDevice();
  // The built-in inventory never probes custom addresses. Each profile has
  // its own isolation check below, even when the first inventory fails.
  const bool rootBlocked = d.custom() ? (d.profile().rootChecked && root[d.address])
                                      : (!rootInventoryKnown || root[d.address]);
  if (d.lane >= 0 && (!founderBus::hasMux() || rootBlocked)) {
    if (d.present) disconnect(d);
    publish();
    return;
  }
  if (d.custom() && !d.profile().rootChecked) {
    // Recheck bus isolation before touching an installed downstream device.
    // Never issue its protocol to a chip responding on the system bus.
    founderBus::Scope bus;
    root[d.address] = !bus || founderBus::probeAddress(d.address) != founderBus::ProbeResult::Absent;
    d.profile().rootChecked = true;
    if (root[d.address]) disconnect(d);
    publish();
    return;
  }
  // A fixed-duration conversion needs no bus selection until the read is due.
  if (d.custom() && d.profile().sensor.waiting(millis())) {
    publish();
    return;
  }
  bool probeDue = !d.probed || millis() - d.probeAt >= (d.ready ? 10000U : 1000U);
  const bool sampleDue = samplingDue(d);
  const bool singleDue = d.type == SINGLE && (d.sensor().pending() || sampleDue || (!d.ready && probeDue));
  const bool shtReadDue = d.shtPending && uint32_t(millis()) - d.driverTick >= 10;
  const bool boschDue = d.bosch && d.bosch->pollDue(millis());
  const bool vemlDue = d.type == VEML && (d.vemlPhase != VemlPhase::Idle || (!d.ready && probeDue));
  const bool ahtDue = d.type == AHT &&
      (ahtPollDue(d) || (d.ahtPhase == AhtPhase::Idle && (sampleDue || (!d.ready && probeDue))));
  if (probeDue || (d.type != AHT && sampleDue) || shtReadDue || ahtDue || boschDue || vemlDue || singleDue) {
    founderBus::Scope bus(d.lane);
    if (probeDue) {
      d.probed = true;
      d.probeAt = millis();
      d.present = bool(bus) && founderBus::probe(d.address);
    }
    if (!bus || !d.present) {
      disconnect(d);
    } else if (d.type == SINGLE) {
      if (singleDue) serviceSingle(d);
    } else if (d.type == AHT) {
      if (ahtDue && !serviceAht(d)) release(d);
    } else if (d.type == VEML) {
      if (vemlDue && !serviceVeml(d)) release(d);
      if (sampleDue) sample(d);
    } else if (d.bosch && !d.ready) {
      // A presence probe during warm-up must not restart the reset sequence.
      if (boschDue) {
        const auto progress = d.bosch->poll();
        if (progress == Bosch280Sensor::Progress::Ready) markReady(d);
        else if (progress == Bosch280Sensor::Progress::Failed) release(d);
      }
    } else if (d.type == SHT) {
      if (shtReadDue) {
        d.shtPending = false;
        if (d.ready) sample(d);
        else init(d);
      } else if (!d.shtPending && ((!d.ready && probeDue) || sampleDue)) {
        if (!startShtCommand(d)) release(d);
      }
    } else {
      if (!d.ready && probeDue) {
        init(d);
      }
      if (samplingDue(d)) {
        sample(d);
      }
    }
  } else if (!pollClimateMemory()) {
    soilPorts.poll();
  }
  // Never open preferences while a mux channel is selected.
  loadBinding(d);
  publish();
}
static bool supported(const Device& d, SignalId id) {
  return model(d).supports(id);
}
bool supportsReference(SignalRef ref) {
  if (!ref.source) return false;
  if (founderMqttInputs::isSource(ref.source)) return founderMqttInputs::supportsReference(ref);
  return catalog::supportsPhysicalReference(ref) || founderProfiles::supports(ref);
}
static SignalSample readMeasurement(const Device& device, SignalId quantity, uint32_t now) {
  if (!hasSample(device, now)) {
    return {};
  }
  SignalSample sample;
  sample.value = measurement(device, quantity);
  sample.sampledAtMs = device.sampled;
  sample.ageMs = now - device.sampled;
  sample.quality = grovaSignal::classify(sample.value, device.valid, sample.ageMs,
                                         founderAutomation::InputMaxAgeMs);
  return sample;
}

void forEachSignal(uint32_t now, MeasurementVisitor visitor) {
  const auto& inputs = founderMqttInputs::bank();
  for (unsigned i = 0; i < inputs.count; ++i) {
    const auto& input = inputs.entries[i];
    visitor(input.source, input.signal, inputs.sample(input, now));
  }
  for (const auto& d : devices) {
    // Keep history aligned with exact rules and VPD while a removed source is still fresh.
    if (!*d.key() || (!d.listed() && !usable(d, now))) {
      continue;
    }
    for (int n = 0; n < SIGNAL_COUNT; ++n) {
      auto id = static_cast<SignalId>(n);
      if (!supported(d, id)) {
        continue;
      }
      const auto sample = readMeasurement(d, id, now);
      visitor(d.key(), id, sample);
    }
  }
}
static const Device* findSignal(SignalRef ref) {
  if (ref.source && *ref.source) {
    for (const auto& device : devices) {
      if (*device.key() && !strcmp(device.key(), ref.source) && supported(device, ref.quantity)) {
        return &device;
      }
    }
  }
  return nullptr;
}

bool knowsInstance(SignalRef ref) {
  return findSignal(ref) != nullptr || founderMqttInputs::bank().find(ref);
}

SignalSample readInstance(SignalRef ref, uint32_t now) {
  const auto& inputs = founderMqttInputs::bank();
  if (const auto* input = inputs.find(ref)) return inputs.sample(*input, now);
  const auto* device = findSignal(ref);
  return device ? readMeasurement(*device, ref.quantity, now) : SignalSample{};
}

static bool supportsAirVpd(const Device& device) {
  return supported(device, SIGNAL_CLIMATE_TEMPERATURE_C) && supported(device, SIGNAL_CLIMATE_HUMIDITY_PCT);
}

static founderVirtualClimate::Reading cachedClimate(const Device& device, uint32_t now) {
  founderVirtualClimate::Reading reading;
  if (!hasSample(device, now)) {
    return reading;
  }
  reading.sampledAtMs = device.sampled;
  reading.ageMs = now - device.sampled;
  reading.newestAgeMs = reading.ageMs;
  reading.quality = grovaSignal::classify(device.climate.vpdKpa, true, reading.ageMs,
                                         founderAutomation::InputMaxAgeMs);
  if (reading.quality == grovaSignal::Quality::Valid) {
    reading.values = device.climate;
  }
  return reading;
}

founderVirtualClimate::Reading readClimate(const char* source, uint32_t now) {
  const auto* device = findSignal({source, SIGNAL_CLIMATE_HUMIDITY_PCT});
  return device && supportsAirVpd(*device) ? cachedClimate(*device, now) : founderVirtualClimate::Reading{};
}

void forEachAirVpd(uint32_t now, AirVpdVisitor visitor) {
  for (const auto& device : devices) {
    if (!*device.key() || !supportsAirVpd(device)) {
      continue;
    }
    const auto climate = cachedClimate(device, now);
    if (climate.quality == grovaSignal::Quality::Valid) {
      visitor(device.key(), climate.values.vpdKpa, climate.ageMs);
    }
  }
}

founderAutomation::Reading readSignal(SignalId id, const char* source) {
  const auto sample = readInstance({source, id});
  return {sample.value, sample.quality == grovaSignal::Quality::Valid, sample.ageMs, sample.sampleTimeKnown};
}

bool visitSourceQuality(const char* quantity, uint32_t now, SourceQualityVisitor visitor, void* context) {
  const bool airVpd = !strcmp(quantity, "climate.air_vpd_kpa");
  int id = SIGNAL_CLIMATE_HUMIDITY_PCT;
  if (!airVpd) {
    for (id = 0; id < SIGNAL_COUNT; ++id) {
      if (!strcmp(quantity, signalRegistry_name(static_cast<SignalId>(id)))) break;
    }
    if (id == SIGNAL_COUNT) return true;
  }
  const auto signal = static_cast<SignalId>(id);
  for (const auto& device : devices) {
    if (!device.listed() || !*device.key()) continue;
    if (airVpd ? !supportsAirVpd(device) : !supported(device, signal)) continue;
    const char* quality = airVpd
        ? (cachedClimate(device, now).quality == grovaSignal::Quality::Valid ? "OK" : "UNAVAILABLE")
        : grovaSignal::label(readMeasurement(device, signal, now).quality);
    if (!visitor(context, device.key(), quality)) return false;
  }
  return true;
}

static void formatSerial(const Device& device, uint64_t number, char (&serial)[17]) {
  snprintf(serial, sizeof(serial), device.type == SHT ? "%08llX" : "%012llX",
           static_cast<unsigned long long>(number));
}
static void serialText(const Device& device, char (&serial)[17]) {
  formatSerial(device, descriptor(device).serial, serial);
}

bool confirmReplacement(const char* source, const char* previous, const char* current, uint32_t replacements) {
  for (const auto& d : devices) {
    if (!d.present || !d.ready || !hasSerial(d) || strcmp(d.key(), source)) continue;
    auto& info = descriptor(d);
    if (!info.known || !info.binding.readable() || bound(d) ||
        replacements == UINT32_MAX || info.replacements != replacements) return false;
    char accepted[17], observed[17];
    formatSerial(d, info.binding.accepted(), accepted);
    serialText(d, observed);
    if (strcmp(previous, accepted) || strcmp(current, observed)) return false;
    return info.binding.bind(position(d), info.serial, true);
  }
  return false;
}

bool matchesSerial(const char* source, const char* serial) {
  for (const auto& d : devices) {
    if (!d.present || !d.ready || !hasSerial(d) || !descriptor(d).known ||
        strcmp(d.key(), source)) continue;
    char current[17];
    serialText(d, current);
    return bound(d) && !strcmp(current, serial);
  }
  return false;
}

static void appendReferenceReading(JsonAppender& json, const Device& device, const char* serial,
                                   SignalId id, uint32_t now) {
  const auto sample = readMeasurement(device, id, now);
  json += "{\"signal\":\"";
  json += signalRegistry_name(id);
  json += "\",\"quality\":\"";
  json += grovaSignal::label(sample.quality);
  json += "\",\"raw_value\":";
  if (sample.quality == grovaSignal::Quality::Valid) json.fixed<3>(sample.value);
  else json += "null";
  if (const auto* offset = founderOffsets::lookup(device.key(), serial, id)) {
    json += ",\"offset_milli\":";
    json += offset->milli;
    json += ",\"corrected_value\":";
    const float corrected = sample.value + offset->milli / 1000.0f;
    if (sample.quality == grovaSignal::Quality::Valid && founderOffsets::inRange(offset->channel, sample.value) &&
        founderOffsets::inRange(offset->channel, corrected)) json.fixed<3>(corrected);
    else json += "null";
  }
  json += ",\"sampled_at_ms\":";
  if (sample.ageMs == UINT32_MAX) json += "null"; else json += sample.sampledAtMs;
  json += ",\"age_ms\":";
  if (sample.ageMs == UINT32_MAX) json += "null"; else json += sample.ageMs;
  json += '}';
}

// Report this build's capabilities even when no chip is connected.
// Discovery and exact source validation use these same model definitions.
static void appendDriver(JsonAppender& json, const catalog::Model& model, uint8_t address) {
  json += "{\"model\":\"";
  json += model.name;
  json += "\",\"address\":";
  json += unsigned(address);
  json += ",\"signals\":[";
  bool comma = false;
  for (unsigned n = 0; n < SIGNAL_COUNT; ++n) {
    const auto id = static_cast<SignalId>(n);
    if (!model.supports(id)) continue;
    if (comma) json += ',';
    json += '"';
    json += signalRegistry_name(id);
    json += '"';
    comma = true;
  }
  json += "]}";
}

bool descriptorJson(String& output, const char* cubeId, const char* boot) {
  const auto now = millis();
  JsonAppender json(output);
  json += "{\"version\":1,\"cube_id\":\"";
  json += cubeId;
  json += "\",\"boot_session_id\":\"";
  json += boot;
  json += "\",\"max_sample_age_ms\":";
  json += founderAutomation::InputMaxAgeMs;
  json += ",\"i2c_drivers\":[";
  for (unsigned n = 0; n < CandidateCount; ++n) {
    const auto& candidate = Candidates[n];
    if (n) json += ',';
    appendDriver(json, candidate.model, candidate.address);
    if (candidate.type == BOSCH) {
      json += ',';
      appendDriver(json, catalog::Bmp280, candidate.address);
    }
  }
  json += ']';
  if (!json.ok() || !founderProfiles::appendProfiles(output)) return false;
  const auto& offsets = founderOffsets::registry();
  json += ",\"display_offsets\":{\"revision\":";
  json += offsets.table.revision;
  json += ",\"settings_ok\":";
  json += offsets.ready ? "true" : "false";
  json += ",\"items\":[";
  bool firstOffset = true;
  if (offsets.ready) {
    for (const auto& row : offsets.table.entries) {
      if (row.channel == founderOffsets::Channel::Empty) continue;
      if (!firstOffset) json += ',';
      firstOffset = false;
      json += "{\"source\":\"";
      json += row.source;
      json += "\",\"serial_hex\":\"";
      json += row.serial;
      json += "\",\"signal\":\"";
      json += signalRegistry_name(row.channel == founderOffsets::Channel::Temperature ?
                                  SIGNAL_CLIMATE_TEMPERATURE_C : SIGNAL_CLIMATE_HUMIDITY_PCT);
      json += "\",\"offset_milli\":";
      json += row.milli;
      json += '}';
    }
  }
  json += "]}";
  json += ",\"items\":[";
  bool comma = false;
  for (const auto& d : devices) {
    if (!d.present || !d.ready || !hasSerial(d)) continue;
    const auto& info = descriptor(d);
    if (!info.known) continue;
    char serial[17];
    serialText(d, serial);
    if (comma) json += ',';
    comma = true;
    json += "{\"source\":\"";
    json += d.key();
    json += "\",\"serial_hex\":\"";
    json += serial;
    json += "\",\"replacements_since_boot\":";
    json += info.replacements;
    if (!info.binding.readable()) {
      json += ",\"binding_error\":true";
    } else if (!bound(d)) {
      char accepted[17];
      formatSerial(d, info.binding.accepted(), accepted);
      json += ",\"previous_serial_hex\":\"";
      json += accepted;
      json += '"';
    }
    json += ",\"reference_readings\":[";
    if (d.type == SCD) {
      appendReferenceReading(json, d, serial, SIGNAL_CLIMATE_CO2_PPM, now);
      json += ',';
    }
    appendReferenceReading(json, d, serial, SIGNAL_CLIMATE_TEMPERATURE_C, now);
    json += ',';
    appendReferenceReading(json, d, serial, SIGNAL_CLIMATE_HUMIDITY_PCT, now);
    json += ']';
    json += '}';
  }
  json += ']';
  const auto& inputs = founderMqttInputs::bank();
  if (inputs.count) {
    json += ",\"mqtt_inputs\":[";
    for (unsigned i = 0; i < inputs.count; ++i) {
      const auto& input = inputs.entries[i];
      const auto* range = founderMqttInputs::limits(input.signal);
      if (!range) return false;
      if (i) json += ',';
      json += "{\"source\":\""; json += input.source;
      json += "\",\"signal\":\""; json += signalRegistry_name(input.signal);
      json += "\",\"unit\":\""; json += signalRegistry_unit(input.signal);
      json += "\",\"minimum\":"; json += range->minimum;
      json += ",\"maximum\":"; json += range->maximum;
      json += ",\"timestamp_resolution_ms\":1000}";
    }
    json += ']';
  }
  json += '}';
  return json.ok();
}

bool appendJson(String& output, uint32_t now) {
  JsonAppender j(output);
  j += "\"devices\":[";
  bool comma = false;
  for (const Device& d : devices) {
    if (d.listed()) {
      if (comma) {
        j += ',';
      }
      comma = true;
      j += "{\"type\":\"";
      j += model(d).name;
      j += "\",\"channel\":";
      j += d.lane;
      j += ",\"address\":";
      j += d.address;
      j += ",\"ready\":";
      j += d.ready ? "true" : "false";
      if (d.ready && !bound(d)) j += ",\"binding_required\":true";
      if (d.type == SHT && d.lane >= 0 && d.address == 0x44 && d.ready && descriptor(d).known)
        climateMemory[d.lane].append(j, descriptor(d).serial, now);
      if (d.type == SINGLE && !d.valid) {
        switch (d.sensor().readingIssue()) {
          case SingleSensor::Issue::None: break;
          case SingleSensor::Issue::InvalidRange: j += ",\"reading_issue\":\"invalid_range\""; break;
          case SingleSensor::Issue::OutOfRange: j += ",\"reading_issue\":\"out_of_range\""; break;
        }
      }
      const bool fresh = usable(d, now);
      j += ",\"valid\":";
      j += fresh ? "true" : "false";
      j += ",\"age_ms\":";
      if (hasSample(d, now)) {
        j += sampleAgeMs(d, now);
      } else {
        j += "null";
      }
      j += ",\"temperature_c\":";
      if (fresh && isfinite(d.temperature)) j.fixed<2>(d.temperature);
      else j += "null";
      j += ",\"humidity_pct\":";
      if (fresh && isfinite(d.humidity)) j.fixed<2>(d.humidity);
      else j += "null";
      if (*d.key() && supportsAirVpd(d)) {
        const auto climate = cachedClimate(d, now);
        j += ",\"air_vpd_kpa\":";
        if (climate.quality == grovaSignal::Quality::Valid) j.fixed<3>(climate.values.vpdKpa);
        else j += "null";
      }
      j += ",\"source\":\"";
      j += d.key();
      j += "\",\"signals\":[";
      bool signalComma = false;
      for (int id = 0; id < SIGNAL_COUNT; ++id) {
        if (!j.ok()) return false;
        const auto signal = static_cast<SignalId>(id);
        if (!supported(d, signal)) {
          continue;
        }
        if (signalComma) {
          j += ',';
        }
        signalComma = true;
        const auto sample = readMeasurement(d, signal, now);
        const bool valid = sample.quality == grovaSignal::Quality::Valid;
        j += "{\"id\":\"";
        j += signalRegistry_name(signal);
        j += "\",\"unit\":\"";
        j += signalRegistry_unit(signal);
        j += "\",\"valid\":";
        j += valid ? "true" : "false";
        j += ",\"value\":";
        if (valid) j.fixed<3>(sample.value);
        else j += "null";
        j += ",\"quality\":\"";
        j += grovaSignal::label(sample.quality);
        j += "\",\"age_ms\":";
        if (sample.ageMs == UINT32_MAX) {
          j += "null,\"sampled_at_ms\":null";
        } else {
          j += sample.ageMs;
          j += ",\"sampled_at_ms\":";
          j += sample.sampledAtMs;
        }
        j += '}';
      }
      j += "]}";
      if (!j.ok()) return false;
    }
  }
  j += ']';
  soilPorts.append(j, now);
  return j.ok();
}
}  // namespace founderDevices
// Shared fan layer depends on this abstract health contract, never a sensor driver.
bool sensors_hasFault() {
  return !signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).valid &&
         !signalRegistry_read(SIGNAL_CLIMATE_HUMIDITY_PCT).valid;
}
