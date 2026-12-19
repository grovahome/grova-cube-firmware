#pragma once

#include <math.h>

namespace grovaClimate {
struct AirValues {
  float saturationKpa = NAN;
  float vaporKpa = NAN;
  float vpdKpa = NAN;
  float dewPointC = NAN;
  float absoluteHumidityGm3 = NAN;
  float wetBulbEstimatedC = NAN;
};

constexpr float MinimumC = -40.0f;
constexpr float MaximumC = 60.0f;
constexpr float MagnusA = 17.625f, MagnusB = 243.04f, MagnusP0Kpa = 0.61094f;

inline bool temperatureSupported(float temperatureC) {
  return isfinite(temperatureC) && temperatureC >= MinimumC && temperatureC <= MaximumC;
}

// Magnus approximation over liquid water, Alduchov and Eskridge (1996).
inline float magnusExponent(float temperatureC) {
  return MagnusA * temperatureC / (MagnusB + temperatureC);
}

inline float leafVpd(float leafTemperatureC, float airVaporKpa) {
  if (!temperatureSupported(leafTemperatureC) || !isfinite(airVaporKpa) || airVaporKpa < 0) {
    return NAN;
  }
  return MagnusP0Kpa * expf(magnusExponent(leafTemperatureC)) - airVaporKpa;
}

// Stull (2011), Eq. 1, at standard sea-level pressure. Keep this fit
// in the non-freezing dry-bulb range to exclude the cold, dry corner.
inline float wetBulbEstimatedC(float temperatureC, float humidityPct) {
  if (!isfinite(temperatureC) || !isfinite(humidityPct) ||
      temperatureC < 0 || temperatureC > 50 || humidityPct < 5 || humidityPct > 100) {
    return NAN;
  }
  if (humidityPct == 100) {
    return temperatureC;
  }
  const float rh = fminf(humidityPct, 99.0f);
  const float estimate = temperatureC * atanf(0.151977f * sqrtf(rh + 8.313659f)) +
                         atanf(temperatureC + rh) - atanf(rh - 1.676331f) +
                         0.00391838f * rh * sqrtf(rh) * atanf(0.023101f * rh) -
                         4.686035f;
  const float bounded = fminf(estimate, temperatureC);
  // Connect the end of the published fit to exact saturation.
  return bounded + (humidityPct - rh) * (temperatureC - bounded);
}

constexpr float StandardPressureHpa = 1013.25f;

inline float mixingRatioFromVaporGKg(float vaporKpa, float pressureHpa) {
  if (!isfinite(vaporKpa) || vaporKpa < 0 || !isfinite(pressureHpa) || pressureHpa <= 0) {
    return NAN;
  }
  const float vaporHpa = 10.0f * vaporKpa;
  // NWS mixing ratio, grams of water vapor per kilogram of dry air.
  return pressureHpa > vaporHpa ? 621.97f * vaporHpa / (pressureHpa - vaporHpa) : NAN;
}

inline AirValues airValues(float temperatureC, float relativeHumidityPct) {
  if (!temperatureSupported(temperatureC) ||
      !isfinite(relativeHumidityPct) || relativeHumidityPct < 0 || relativeHumidityPct > 100) {
    return {};
  }

  constexpr float waterVaporGasConstant = 461.52f;  // J/(kg K)
  const float exponent = magnusExponent(temperatureC);
  const float rh = relativeHumidityPct / 100.0f;
  AirValues values;
  values.saturationKpa = MagnusP0Kpa * expf(exponent);
  values.vaporKpa = rh * values.saturationKpa;
  values.vpdKpa = (1.0f - rh) * values.saturationKpa;
  values.absoluteHumidityGm3 =
      1000000.0f * values.vaporKpa / (waterVaporGasConstant * (temperatureC + 273.15f));
  values.wetBulbEstimatedC = wetBulbEstimatedC(temperatureC, relativeHumidityPct);
  if (relativeHumidityPct == 100) {
    values.dewPointC = temperatureC;
  } else if (rh > 0) {
    const float gamma = exponent + logf(rh);
    const float dewPoint = MagnusB * gamma / (MagnusA - gamma);
    if (dewPoint >= MinimumC) {
      values.dewPointC = dewPoint;
    }
  }
  return values;
}

inline float mixingRatioGKg(float temperatureC, float humidityPct, float pressureHpa) {
  return mixingRatioFromVaporGKg(airValues(temperatureC, humidityPct).vaporKpa, pressureHpa);
}
}  // namespace grovaClimate
