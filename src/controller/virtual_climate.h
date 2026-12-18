#pragma once

#include "controller/devices.h"
#include "modules/climate_math.h"

namespace founderVirtualClimate {
constexpr uint32_t MaxInputSkewMs = founderAutomation::MaxPolicySkewMs;
struct Reading {
  grovaClimate::AirValues values;
  grovaSignal::Quality quality = grovaSignal::Quality::Missing;
  uint32_t sampledAtMs = 0;
  uint32_t ageMs = UINT32_MAX;
  // ageMs is the oldest input. Keep the other end for dependent readings.
  uint32_t newestAgeMs = UINT32_MAX;
};

inline founderDevices::SignalSample pairTiming(const founderDevices::SignalSample& a,
                                                const founderDevices::SignalSample& b) {
  using grovaSignal::Quality;
  founderDevices::SignalSample result;
  if (!a.sampleTimeKnown || !b.sampleTimeKnown || a.quality == Quality::Missing || b.quality == Quality::Missing) {
    return result;
  }
  const auto& older = a.ageMs >= b.ageMs ? a : b;
  result.ageMs = older.ageMs;
  result.sampledAtMs = older.sampledAtMs;
  if (a.quality == Quality::Stale || b.quality == Quality::Stale) {
    result.quality = Quality::Stale;
    return result;
  }
  const uint32_t forward = a.sampledAtMs - b.sampledAtMs;
  const uint32_t backward = b.sampledAtMs - a.sampledAtMs;
  result.quality = a.quality == Quality::Valid && b.quality == Quality::Valid &&
                           isfinite(a.value) && isfinite(b.value) &&
                           (forward <= MaxInputSkewMs || backward <= MaxInputSkewMs)
                       ? Quality::Valid : Quality::Invalid;
  return result;
}

inline founderDevices::SignalSample difference(const founderDevices::SignalSample& local,
                                               const founderDevices::SignalSample& reference) {
  auto result = pairTiming(local, reference);
  if (result.quality == grovaSignal::Quality::Valid) {
    result.value = local.value - reference.value;
    if (!isfinite(result.value)) {
      result.quality = grovaSignal::Quality::Invalid;
    }
  }
  return result;
}

inline founderDevices::SignalSample dewPointMargin(const founderDevices::SignalSample& surface,
                                                  const Reading& air) {
  using grovaSignal::Quality;
  founderDevices::SignalSample dewPoint;
  dewPoint.value = air.values.dewPointC;
  dewPoint.quality = air.quality;
  dewPoint.ageMs = air.ageMs;
  dewPoint.sampledAtMs = air.sampledAtMs;
  auto result = difference(surface, dewPoint);
  // difference checks the surface against the older air input. An earlier
  // surface must also be close enough to the more recent air input.
  if (result.quality == Quality::Valid && result.ageMs - air.newestAgeMs > MaxInputSkewMs) {
    result.quality = Quality::Invalid;
    result.value = NAN;
  }
  return result;
}

struct MoistAirSamples {
  founderDevices::SignalSample temperature;
  founderDevices::SignalSample humidity;
  founderDevices::SignalSample pressure;
};

inline founderDevices::SignalSample dryingPotential(const MoistAirSamples& local,
                                                    const MoistAirSamples& reference,
                                                    bool estimated) {
  using grovaSignal::Quality;
  const founderDevices::SignalSample* inputs[] = {
      &local.temperature, &local.humidity, &reference.temperature, &reference.humidity,
      &local.pressure, &reference.pressure,
  };
  const unsigned inputCount = estimated ? 4 : 6;
  const auto* oldest = inputs[0];
  uint32_t newestAge = oldest->ageMs;
  bool stale = false, invalid = false;
  for (unsigned i = 0; i < inputCount; ++i) {
    const auto& input = *inputs[i];
    if (!input.sampleTimeKnown || input.quality == Quality::Missing) {
      return {};
    }
    if (input.ageMs > oldest->ageMs) {
      oldest = &input;
    }
    if (input.ageMs < newestAge) {
      newestAge = input.ageMs;
    }
    stale |= input.quality == Quality::Stale;
    invalid |= input.quality != Quality::Valid || !isfinite(input.value);
  }
  founderDevices::SignalSample result;
  result.sampledAtMs = oldest->sampledAtMs;
  result.ageMs = oldest->ageMs;
  if (stale || invalid || result.ageMs - newestAge > MaxInputSkewMs) {
    result.quality = stale ? Quality::Stale : Quality::Invalid;
    return result;
  }
  const auto ratio = [estimated](const MoistAirSamples& air) {
    return grovaClimate::mixingRatioGKg(air.temperature.value, air.humidity.value,
        estimated ? grovaClimate::StandardPressureHpa : air.pressure.value);
  };
  result.value = ratio(local) - ratio(reference);
  result.quality = isfinite(result.value) ? Quality::Valid : Quality::Invalid;
  return result;
}

// Derive a read-only snapshot from two exact readings. The older input limits
// the derived sample lifetime. All timestamps share the current boot epoch.
inline Reading evaluate(const founderDevices::SignalSample& temperature,
                        const founderDevices::SignalSample& humidity) {
  using grovaSignal::Quality;
  Reading reading;
  const auto timing = pairTiming(temperature, humidity);
  reading.ageMs = timing.ageMs;
  reading.sampledAtMs = timing.sampledAtMs;
  reading.quality = timing.quality;
  if (reading.quality != Quality::Valid) {
    return reading;
  }
  reading.newestAgeMs = temperature.ageMs < humidity.ageMs ? temperature.ageMs : humidity.ageMs;
  reading.values = grovaClimate::airValues(temperature.value, humidity.value);
  reading.quality = isfinite(reading.values.vpdKpa) ? Quality::Valid : Quality::Invalid;
  return reading;
}
inline founderDevices::SignalSample leafVpd(const Reading& air,
    const founderDevices::SignalSample& temperature, const founderDevices::SignalSample& humidity,
    const founderDevices::SignalSample& leaf) {
  using grovaSignal::Quality;
  founderDevices::SignalSample vapor;
  vapor.value = air.values.vaporKpa;
  vapor.quality = air.quality;
  vapor.sampledAtMs = air.sampledAtMs;
  vapor.ageMs = air.ageMs;
  auto result = pairTiming(vapor, leaf);
  if (result.quality != Quality::Valid) {
    return result;
  }
  if (pairTiming(temperature, leaf).quality != Quality::Valid ||
      pairTiming(humidity, leaf).quality != Quality::Valid) {
    result.quality = Quality::Invalid;
    return result;
  }
  result.value = grovaClimate::leafVpd(leaf.value, vapor.value);
  if (!isfinite(result.value)) {
    result.quality = Quality::Invalid;
  }
  return result;
}
}  // namespace founderVirtualClimate

namespace founderDevices {
founderVirtualClimate::Reading readClimate(const char* source, uint32_t now = millis());
inline founderVirtualClimate::Reading readClimatePair(const char* temperatureSource,
                                                     const char* humiditySource, uint32_t now) {
  if (!temperatureSource || !humiditySource) return {};
  if (!strcmp(temperatureSource, humiditySource)) return readClimate(temperatureSource, now);
  return founderVirtualClimate::evaluate(
      readInstance({temperatureSource, SIGNAL_CLIMATE_TEMPERATURE_C}, now),
      readInstance({humiditySource, SIGNAL_CLIMATE_HUMIDITY_PCT}, now));
}
using AirVpdVisitor = void (*)(const char* source, float value, uint32_t ageMs);
void forEachAirVpd(uint32_t now, AirVpdVisitor visitor);
}  // namespace founderDevices
