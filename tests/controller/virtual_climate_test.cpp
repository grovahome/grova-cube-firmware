#include "controller/virtual_climate.h"

#include <cassert>
#include <iostream>

using grovaClimate::airValues;
using grovaSignal::Quality;

static void near(float actual, float expected) {
  assert(isfinite(actual) && fabsf(actual - expected) < 0.00005f);
}

int main() {
  // Reference vectors evaluated separately in double precision.
  auto air = airValues(20, 50);
  near(air.saturationKpa, 2.333441f);
  near(air.vaporKpa, 1.166720f);
  near(air.vpdKpa, 1.166720f);
  near(air.dewPointC, 9.261107f);
  near(air.absoluteHumidityGm3, 8.623555f);
  near(air.wetBulbEstimatedC, 13.699342f);
  near(grovaClimate::wetBulbEstimatedC(30, 80), 27.129692f);
  near(grovaClimate::wetBulbEstimatedC(0, 5), -4.586136f);
  assert(grovaClimate::wetBulbEstimatedC(50, 99) == 50);
  assert(grovaClimate::wetBulbEstimatedC(20, 100) == 20);
  near(grovaClimate::wetBulbEstimatedC(20, 99.5f), 19.942980f);
  for (float humidity : {0.0f, 4.9f, 101.0f, NAN, INFINITY}) {
    assert(isnan(grovaClimate::wetBulbEstimatedC(20, humidity)));
  }
  for (float temperature : {-0.1f, 50.1f, NAN, INFINITY}) {
    assert(isnan(grovaClimate::wetBulbEstimatedC(temperature, 50)));
  }
  air = airValues(30, 80);
  near(air.vpdKpa, 0.847330f);
  near(air.dewPointC, 26.170903f);
  near(air.absoluteHumidityGm3, 24.225040f);
  air = airValues(-10, 80);
  near(air.dewPointC, -12.795104f);
  near(air.absoluteHumidityGm3, 1.889010f);

  air = airValues(20, 0);
  assert(air.vaporKpa == 0 && air.absoluteHumidityGm3 == 0 &&
         air.vpdKpa == air.saturationKpa && isnan(air.dewPointC));
  for (float boundary : {-40.0f, 60.0f}) {
    air = airValues(boundary, 100);
    assert(air.vpdKpa == 0 && air.vaporKpa == air.saturationKpa && air.dewPointC == boundary);
  }
  assert(isnan(airValues(-39, 10).dewPointC));
  for (float temperature : {-41.0f, 61.0f, NAN, INFINITY}) {
    assert(isnan(airValues(temperature, 50).vpdKpa));
  }
  for (float humidity : {-1.0f, 101.0f, NAN, INFINITY}) {
    assert(isnan(airValues(20, humidity).absoluteHumidityGm3));
  }

  founderDevices::SignalSample t, h;
  t.value = 20;
  t.sampledAtMs = UINT32_MAX - 999;
  t.ageMs = 2200;
  t.quality = Quality::Valid;
  h.value = 50;
  h.sampledAtMs = 1000;  // Exactly 2000 ms after T across wrap.
  h.ageMs = 200;
  h.quality = Quality::Valid;
  auto reading = founderVirtualClimate::evaluate(t, h);
  assert(reading.quality == Quality::Valid && reading.ageMs == 2200 &&
         reading.sampledAtMs == t.sampledAtMs);
  near(reading.values.vpdKpa, 1.166720f);
  auto surface = t;
  const auto aligned = founderVirtualClimate::dewPointMargin(surface, reading);
  assert(aligned.quality == Quality::Valid && aligned.ageMs == 2200);
  near(aligned.value, 10.738893f);
  --surface.sampledAtMs;
  ++surface.ageMs;
  const auto tooEarly = founderVirtualClimate::dewPointMargin(surface, reading);
  assert(tooEarly.quality == Quality::Invalid && isnan(tooEarly.value));
  assert(tooEarly.ageMs == 2201 && tooEarly.sampledAtMs == surface.sampledAtMs);
  surface.quality = Quality::Stale;
  assert(founderVirtualClimate::dewPointMargin(surface, reading).quality == Quality::Stale);
  assert(founderVirtualClimate::dewPointMargin({}, reading).quality == Quality::Missing);
  assert(founderVirtualClimate::evaluate(t, {}).quality == Quality::Missing);
  ++h.sampledAtMs;
  assert(founderVirtualClimate::evaluate(t, h).quality == Quality::Invalid);
  t.quality = Quality::Stale;
  reading = founderVirtualClimate::evaluate(t, h);
  assert(reading.quality == Quality::Stale && isnan(reading.values.vpdKpa));
  t.quality = Quality::Invalid;
  assert(founderVirtualClimate::evaluate(t, h).quality == Quality::Invalid);
  t.quality = Quality::Valid;
  h.sampledAtMs = t.sampledAtMs;
  h.value = 105;
  assert(founderVirtualClimate::evaluate(t, h).quality == Quality::Invalid);
  h.value = 9.25f;
  t.value = 8.0f;
  auto margin = founderVirtualClimate::difference(t, h);
  assert(margin.quality == Quality::Valid);
  near(margin.value, -1.25f);
  t.value = h.value;
  margin = founderVirtualClimate::difference(t, h);
  assert(margin.quality == Quality::Valid && margin.value == 0);
  h.value = NAN;
  margin = founderVirtualClimate::difference(t, h);
  assert(margin.quality == Quality::Invalid && isnan(margin.value));
  near(grovaClimate::leafVpd(18, airValues(20, 50).vaporKpa), 0.8930088f);
  near(grovaClimate::leafVpd(10, airValues(20, 100).vaporKpa), -1.1074200f);
  for (float leafC : {-40.0f, 60.0f}) {
    near(grovaClimate::leafVpd(leafC, airValues(leafC, 100).vaporKpa), 0);
  }
  assert(isnan(grovaClimate::leafVpd(-40.01f, 1)));
  assert(isnan(grovaClimate::leafVpd(20, -0.01f)));
  assert(isnan(grovaClimate::leafVpd(61, 1)) && isnan(grovaClimate::leafVpd(20, NAN)));
  t.value = 20;
  h.value = 50;
  t.sampledAtMs = 2000;
  h.sampledAtMs = 3000;
  t.ageMs = 2000;
  h.ageMs = 1000;
  auto leaf = t;
  leaf.value = 18;
  leaf.sampledAtMs = 500;
  leaf.ageMs = 3500;
  assert(founderVirtualClimate::leafVpd(founderVirtualClimate::evaluate(t, h), leaf).quality ==
         Quality::Invalid);  // The leaf aligns with T, but not RH.
  near(grovaClimate::mixingRatioGKg(20, 50, 1013.25f), 7.245183f);
  near(grovaClimate::mixingRatioGKg(20, 50, 900), 8.168842f);
  assert(grovaClimate::mixingRatioGKg(20, 0, 1013.25f) == 0);
  // At 0 C and saturation, the Magnus exponent is zero and vapor pressure is 6.1094 hPa.
  const float saturatedHpa = 10 * grovaClimate::MagnusP0Kpa;
  assert(isnan(grovaClimate::mixingRatioGKg(0, 100, saturatedHpa)));
  assert(isnan(grovaClimate::mixingRatioGKg(0, 100, nextafterf(saturatedHpa, 0))));
  assert(isfinite(grovaClimate::mixingRatioGKg(0, 100, nextafterf(saturatedHpa, INFINITY))));
  for (float pressure : {1.0f, 0.0f, -1.0f, NAN, INFINITY}) {
    assert(isnan(grovaClimate::mixingRatioGKg(20, 50, pressure)));
  }
  using founderVirtualClimate::dryingPotential;
  using founderVirtualClimate::evaluate;
  auto airAt = [&](float c, float rh) {
    auto temperature = t, humidity = h;
    temperature.value = c;
    humidity.value = rh;
    return evaluate(temperature, humidity);
  };
  auto local = airAt(18, 40);
  auto outside = airAt(20, 35.3080177f);
  // A second Magnus evaluation used to report a small negative difference.
  // Use the same named pressure even if expf rounds differently on this host.
  near(local.values.vaporKpa, outside.values.vaporKpa);
  outside.values.vaporKpa = local.values.vaporKpa;
  assert(dryingPotential(local, outside).value == 0);
  local = airAt(20, 50);
  outside = airAt(30, 75);
  founderVirtualClimate::PressurePair pressures{t, h};
  pressures.local.value = 900;
  pressures.reference.value = 1013.25f;
  near(dryingPotential(local, outside).value, -12.890855f);
  near(dryingPotential(local, outside, &pressures).value, -11.967196f);
  pressures.reference.ageMs = 3000;
  assert(dryingPotential(local, outside, &pressures).quality == Quality::Valid);
  pressures.reference.ageMs = 3001;
  assert(dryingPotential(local, outside, &pressures).quality == Quality::Invalid);
  pressures.reference.quality = Quality::Stale;
  assert(dryingPotential(local, outside, &pressures).quality == Quality::Stale);
  pressures.reference = {};
  assert(dryingPotential(local, outside, &pressures).quality == Quality::Missing);
  assert(dryingPotential(local, outside).quality == Quality::Valid);
  near(dryingPotential(airAt(20, 55), airAt(10, 80)).value, 1.8995355f);
  // Two individually valid air windows must fit the same complete interval.
  outside.ageMs = 3000;
  outside.newestAgeMs = 1500;
  outside.sampledAtMs = 1000;
  const auto alignedAir = dryingPotential(local, outside);
  assert(alignedAir.quality == Quality::Valid && alignedAir.ageMs == 3000 && alignedAir.sampledAtMs == 1000);
  ++outside.ageMs;
  --outside.sampledAtMs;
  for (auto sample : {dryingPotential(local, outside), dryingPotential(outside, local)}) {
    assert(sample.quality == Quality::Invalid && isnan(sample.value));
  }
  outside.quality = Quality::Stale;
  assert(dryingPotential(local, outside).quality == Quality::Stale);
  assert(dryingPotential({}, outside).quality == Quality::Missing);
  // An undefined dew point at zero humidity must not suppress usable vapor pressure.
  const auto dry = airAt(20, 0);
  assert(founderVirtualClimate::dewPointMargin(t, dry).quality == Quality::Invalid);
  assert(dryingPotential(dry, local).quality == Quality::Valid);
  assert(founderVirtualClimate::leafVpd(dry, t).quality == Quality::Valid);
  outside = airAt(25, 55);
  outside.values.vaporKpa = NAN;
  assert(dryingPotential(local, outside).quality == Quality::Invalid);
  assert(founderVirtualClimate::leafVpd(outside, t).quality == Quality::Invalid);
  std::cout << "Virtual climate reference values, dry/saturated air, bounds and input timing passed\n";
}
