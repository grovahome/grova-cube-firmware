#include <cassert>
#include <cstring>
#include <iostream>

#include "controller/automation_policy.h"
#include "controller/pid_preview.h"
using namespace founderAutomation;
static void checkDemandArbitration() {
  Config config;
  config.count = MaxRules;
  config.fallbackPercent = 15;
  unsigned combinations = 1;
  for (unsigned i = 0; i < config.count; ++i) {
    auto& rule = config.rules[i];
    rule.source[0] = '0' + i;
    rule.source[1] = '\0';
    rule.target = 20;
    rule.band = 4;
    rule.delaySeconds = 0;
    rule.hasMaximum = true;
    rule.maximum = 26;
    rule.abovePercent = i == 1 ? 0 : 100;
    combinations *= 3;
  }
  assert(valid(config, true, false, 0));
  unsigned checks = 0;
  for (unsigned scenario = 0; scenario < combinations; ++scenario) {
    unsigned demands[MaxRules];
    unsigned digits = scenario, highest = 0, lowest = 100, active = 0;
    int first = -1;
    for (unsigned i = 0; i < config.count; ++i) {
      const unsigned value = demands[i] = (digits % 3) * 50;
      digits /= 3;
      if (value) {
        if (!active) first = int(i);
        ++active;
      }
      if (value > highest) highest = value;
      if (value < lowest) lowest = value;
    }
    for (auto policy : {DemandPolicy::Highest, DemandPolicy::Lowest, DemandPolicy::Priority, DemandPolicy::Exclusive}) {
      config.demandPolicy = policy;
      State state;
      bool limit = false, missing = false;
      const auto read = [&](unsigned, const char* name) {
        const int i = name[0] - '0';
        const float value = limit && (i == 1 || i == 4) ? 30.f : 20.f + demands[i] / 25.f;
        return Reading{value, !(missing && i == 5), 0};
      };
      int winner = first;
      if (policy == DemandPolicy::Exclusive && active != 1) winner = -1;
      if (policy == DemandPolicy::Lowest || (policy == DemandPolicy::Highest && highest)) {
        const unsigned expected = policy == DemandPolicy::Highest ? highest : lowest;
        winner = 0;
        while (demands[winner] != expected) ++winner;
      }
      const auto normal = evaluate(config, state, 1, true, read);
      assert(normal.winner == winner && normal.percent == (winner < 0 ? 0 : demands[winner]));
      assert((!strcmp(normal.reason, "NORMAL_CONFLICT")) == (policy == DemandPolicy::Exclusive && active > 1));
      limit = true;
      const auto veto = evaluate(config, state, 2, true, read);
      assert(!strcmp(veto.reason, "ABOVE_MAXIMUM") && veto.winner == 1 && veto.percent == 0);
      missing = true;
      const auto fallback = evaluate(config, state, 3, true, read);
      assert(!strcmp(fallback.reason, "SENSOR_MISSING") && fallback.winner == 5 && fallback.percent == 15);
      limit = missing = false;
      const auto recovered = evaluate(config, state, 4, true, read);
      assert(recovered.winner == winner && recovered.percent == normal.percent);
      ++checks;
    }
  }
  std::cout << "Demand arbitration: " << checks << " combinations with limit actions, fallback and recovery passed\n";
}

static void checkPidPolicy() {
  PidParameters p{2, 1, 0, 0, 10, 90, 5, false};
  PidPreview pid(p);
  assert(!pid.step(NAN, 25, 1, 30).available);
  auto first = pid.step(25, 25, 1, 30);
  assert(first.tracked && first.percent == 30);
  assert(pid.step(24, 25, 1, 30).percent == 33);
  const auto limited = pid.step(10, 25, 1, 30);
  assert(limited.limited && limited.percent == 38);
  for (int i = 0; i < 100; ++i) assert(pid.step(10, 25, 1, 30).percent <= 90);
  assert(pid.step(10, 25, 1, 30).percent == 90);
  assert(pid.step(26, 25, 1, 30).percent == 85);  // Unwind immediately.
  for (int i = 0; i < 100; ++i) assert(pid.step(50, 25, 1, 30).percent >= 10);
  assert(pid.step(50, 25, 1, 30).percent == 10);
  assert(pid.step(24, 25, 1, 30).percent == 15);
  assert(pid.step(24, 25, 1, 52, false).percent == 52);
  assert(pid.step(17, 29, 1, 30).percent == 52);
  for (double seconds : {0.0, -1.0, 45.001}) {
    assert(!pid.step(24, 25, seconds, 40).available);
    assert(pid.step(24, 25, 1, 40).percent == 40);
  }
  assert(!pid.step(INFINITY, 25, 1, 50).available);
  assert(!pid.step(24, NAN, 1, 50).available);
  assert(!pid.step(24, 25, 1, 95).available);
  p = {1, 0, 4, 3, 0, 100, 100, true};
  PidPreview cooling(p);
  assert(cooling.step(25, 25, 1, 30).percent == 30);
  assert(cooling.step(26, 25, 1, 30).percent == 32);
  assert(cooling.step(26, 20, 1, 30).percent == 36.75);  // No derivative kick from the target.
  for (unsigned i = 0; i < 1000; ++i) {
    auto result = cooling.step(i % 2 ? 1e6 : -1e6, 0, 0.001, 30);
    assert(result.available && result.percent >= 0 && result.percent <= 100);
  }
  p.rate = 0;
  assert(!PidPreview(p).step(1, 1, 1, 30).available);
  std::cout << "PID preview: bounds, tracking, steps, saturation recovery, filtered derivative and invalid data passed\n";
}

int main() {
  static_assert(AirVpdSignal == 6 && EstimatedDryingPotentialSignal == 19, "Stable virtual IDs");
  static_assert(SIGNAL_LIGHT_UV_INDEX == 5 && SIGNAL_DISTANCE_MM == 6, "Append new registry IDs");
  for (int n = 0; n < SIGNAL_COUNT; ++n) {
    const auto id = physicalQuantityId(static_cast<SignalId>(n));
    assert(isPhysicalQuantity(id) && !isVirtualQuantity(id) && physicalSignalId(id) == n);
    if (n <= SIGNAL_LIGHT_UV_INDEX) assert(id == unsigned(n));
  }
  assert(physicalSignalId(AirVpdSignal) == SIGNAL_COUNT);
  assert(!isPhysicalQuantity(physicalQuantityId(SIGNAL_COUNT)));
  checkPidPolicy();
  checkDemandArbitration();
  using grovaSignal::Quality;
  assert(quality(Reading{}) == Quality::Missing);
  assert(quality(Reading{0, true, 0}) == Quality::Valid);
  assert(quality(Reading{0, true, InputMaxAgeMs - 1}) == Quality::Valid);
  assert(quality(Reading{0, true, InputMaxAgeMs}) == Quality::Stale);
  assert(quality(Reading{0, false, InputMaxAgeMs}) == Quality::Stale);
  assert(quality(Reading{0, false, 0}) == Quality::Invalid);
  assert(quality(Reading{NAN, true, 0}) == Quality::Invalid);
  assert(quality(Reading{INFINITY, true, 0}) == Quality::Invalid);
  assert(!strcmp(grovaSignal::label(Quality::Stale), "STALE"));
  Config c;
  c.count = 2;
  strcpy(c.rules[0].source, "temp@ch0");
  strcpy(c.rules[1].source, "hum@ch1");
  c.rules[0].target = 24;
  c.rules[0].band = 4;
  c.rules[0].hasMaximum = true;
  c.rules[0].maximum = 30;
  c.rules[0].abovePercent = 0;
  c.rules[1].signal = 1;
  c.rules[1].target = 65;
  c.rules[1].band = 10;
  c.rules[1].hasMaximum = true;
  c.rules[1].maximum = 75;
  c.rules[1].abovePercent = 100;
  c.rules[0].delaySeconds = c.rules[1].delaySeconds = 2;
  float temp = 26, hum = 70;
  bool missing = false;
  uint32_t age = 0;
  auto read = [&](unsigned signal, const char*) {
    return Reading{signal ? hum : temp, !missing, age};
  };
  State s;
  assert(valid(c, true, false, 0));
  Config curved = c;
  auto& curve = curved.rules[0];
  curve.curveCount = 3;
  curve.curve[0] = {20, 15};
  curve.curve[1] = {25, 45};
  curve.curve[2] = {30, 80};
  assert(valid(curved, true, false, 0));
  assert(!valid(curved, false, false, 0));
  assert(curveDemand(curve, 15) == 15 && curveDemand(curve, 25) == 45);
  assert(curveDemand(curve, 27.5f) == 63 && curveDemand(curve, 35) == 80);
  State curvedState;
  assert(evaluate(curved, curvedState, 0, true, read).percent == 52);
  curve.curveHysteresis = 2;
  curve.curveSlew = 5;
  curved.count = 1;
  curvedState = {};
  temp = 25;
  assert(evaluate(curved, curvedState, UINT32_MAX - 499, true, read).percent == 45);
  temp = 26;
  assert(evaluate(curved, curvedState, 500, true, read).percent == 45);
  temp = 29;
  assert(evaluate(curved, curvedState, 1500, true, read).percent == 50);
  // The warning action still overrides a curve that is ramping.
  temp = 35;
  evaluate(curved, curvedState, 1600, true, read);
  assert(evaluate(curved, curvedState, 3600, true, read).percent == 0);
  missing = true;
  evaluate(curved, curvedState, 3700, true, read);
  missing = false;
  temp = 25;
  assert(evaluate(curved, curvedState, 3800, true, read).percent == 45);
  temp = 26;
  curve.curve[0].percent = 90;
  curve.curve[2].percent = 10;
  assert(valid(curved, true, false, 0));
  assert(curveDemand(curve, 27.5f) == 28);
  curve.curve[2].input = curve.curve[1].input;
  assert(!valid(curved, true, false, 0));
  auto d = evaluate(c, s, 0, true, read);
  assert(d.percent == 0);
  d = evaluate(c, s, 1999, true, read);
  assert(d.percent == 0);
  d = evaluate(c, s, 2000, true, read);
  assert(d.percent == 50 && d.winner == 0);
  assert(d.evaluated && d.evaluatedAt == 2000 && d.rules[0].input.value == 26 &&
         d.rules[1].normalPercent == 50);
  hum = 74;
  d = evaluate(c, s, 2001, true, read);
  assert(d.percent == 90 && d.winner == 1);
  Config combined = c;
  {
    Config exclusive = c;
    exclusive.demandPolicy = DemandPolicy::Exclusive;
    exclusive.rules[0].delaySeconds = exclusive.rules[1].delaySeconds = 0;
    exclusive.fallbackPercent = 40;
    State current;
    auto check = [&](unsigned percent, int winner, const char* reason) {
      const auto result = evaluate(exclusive, current, 2001, true, read);
      assert(result.percent == percent && result.winner == winner && !strcmp(result.reason, reason));
      return result;
    };
    auto unequal = check(0, -1, "NORMAL_CONFLICT");
    assert(unequal.rules[0].normalPercent == 50 && unequal.rules[1].normalPercent == 90);
    hum = 70;
    check(0, -1, "NORMAL_CONFLICT");  // Equal demands still come from two rules.
    temp = 24;
    check(50, 1, "TARGET_CONTROL");
    hum = 65;
    check(0, -1, "TARGET_REACHED");
    temp = 26;
    check(50, 0, "TARGET_CONTROL");
    hum = 80;
    check(100, 1, "ABOVE_MAXIMUM");
    temp = 35;
    check(0, 0, "ABOVE_MAXIMUM");  // Rule order for simultaneous limit actions.
    missing = true;
    check(40, 0, "SENSOR_MISSING");
    missing = false;
    hum = 74;
    temp = 26;
    check(0, -1, "NORMAL_CONFLICT");
  }
  combined.demandPolicy = DemandPolicy::Lowest;
  State combinedState = s;
  assert(evaluate(combined, combinedState, 2001, true, read).percent == 50);
  combined.demandPolicy = DemandPolicy::Priority;
  assert(evaluate(combined, combinedState, 2001, true, read).winner == 0);
  temp = 24;
  assert(evaluate(combined, combinedState, 2001, true, read).winner == 1);
  combined.demandPolicy = DemandPolicy::Lowest;
  assert(evaluate(combined, combinedState, 2001, true, read).percent == 0);
  temp = 26;
  temp = 35;
  hum = 80;
  evaluate(c, s, 3000, true, read);
  d = evaluate(c, s, 5000, true, read);
  assert(d.percent == 0 && d.winner == 0 && d.warnings == 10 && !strcmp(d.reason, "ABOVE_MAXIMUM"));
  assert(d.rules[0].requestedPercent == 0 && d.rules[1].requestedPercent == 100 &&
         d.rules[1].action == 100);
  c.rules[0].abovePercent = -1;
  d = evaluate(c, s, 5001, true, read);
  assert(d.percent == 100 && d.winner == 1);
  c.fallbackPercent = 40;
  missing = true;
  d = evaluate(c, s, 5002, true, read);
  assert(d.percent == 40 && !strcmp(d.reason, "SENSOR_MISSING"));
  assert(d.missingMask == 3 && !d.rules[0].input.valid && !d.rules[1].input.valid);
  missing = false;
  age = 9999;
  assert(!evaluate(c, s, 5003, true, read).missingMask);
  age = 10000;
  assert(evaluate(c, s, 5003, true, read).percent == 40);
  age = 0;
  c.count = 1;
  c.rules[0].hasMinimum = true;
  c.rules[0].minimum = 18;
  c.rules[0].belowPercent = 0;
  c.rules[0].delaySeconds = 0;
  temp = 17;
  d = evaluate(c, s, 6000, true, read);
  assert(d.percent == 0 && d.warnings == 1);
  temp = 18.2f;
  d = evaluate(c, s, 6001, true, read);
  assert(d.warnings == 1);
  temp = 19;
  assert(evaluate(c, s, 6002, true, read).warnings == 0);
  c.rules[0].raise = true;
  temp = 20;
  assert(evaluate(c, s, 6003, true, read).percent == 100);
  c.fallbackPercent = 0;
  assert(valid(c, false, true, 1000));
  c.fallbackPercent = 100;
  assert(!valid(c, false, true, 1000));
  c.fallbackPercent = 0;
  c.rules[0].minimum = 25;
  assert(!valid(c, true, false, 0));
  c.rules[0].minimum = 18;
  c.rules[0].delaySeconds = 2;
  s = {};
  temp = 20;
  evaluate(c, s, UINT32_MAX - 1000, true, read);
  assert(evaluate(c, s, 1000, true, read).percent == 100);
  std::cout << "Sensor control: target, combined demand, priority, warnings, hysteresis, debounce, "
               "missing/stale fallback and wrap passed\n";
}
