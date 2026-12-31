#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#include <initializer_list>
#include <memory>

#include "modules/signal_quality.h"
#include "modules/signal_registry.h"
namespace founderAutomation {
constexpr unsigned MaxRules = 6;
// Rules and history use the first six registry IDs directly. Both already
// use the following slots, so tag later physical quantities in the high bit.
constexpr unsigned OriginalPhysicalCount = 6;
constexpr unsigned PhysicalTag = 0x80;
static_assert(SIGNAL_COUNT <= PhysicalTag, "Physical IDs must fit below the tag");
constexpr unsigned physicalQuantityId(SignalId signal) {
  return unsigned(signal) < OriginalPhysicalCount ? unsigned(signal) : PhysicalTag + unsigned(signal);
}
constexpr bool isPhysicalQuantity(unsigned id) {
  return id < OriginalPhysicalCount ||
         (id >= PhysicalTag + OriginalPhysicalCount && id < PhysicalTag + SIGNAL_COUNT);
}
constexpr SignalId physicalSignalId(unsigned id) {
  return isPhysicalQuantity(id) ? static_cast<SignalId>(id & ~PhysicalTag) : SIGNAL_COUNT;
}
constexpr uint8_t AirVpdSignal = OriginalPhysicalCount;
constexpr uint8_t DewPointSignal = AirVpdSignal + 1;
constexpr uint8_t AbsoluteHumiditySignal = DewPointSignal + 1;
constexpr uint8_t SaturationVaporPressureSignal = AbsoluteHumiditySignal + 1;
constexpr uint8_t VaporPressureSignal = SaturationVaporPressureSignal + 1;
constexpr uint8_t EstimatedWetBulbSignal = VaporPressureSignal + 1;
constexpr uint8_t DewPointMarginSignal = EstimatedWetBulbSignal + 1;
constexpr uint8_t LeafVpdSignal = DewPointMarginSignal + 1;
constexpr uint8_t EstimatedLeafVpdSignal = LeafVpdSignal + 1;
constexpr bool isLeafVpdQuantity(unsigned id) {
  return id == LeafVpdSignal || id == EstimatedLeafVpdSignal;
}
constexpr uint8_t Co2DifferenceSignal = EstimatedLeafVpdSignal + 1;
constexpr uint8_t TemperatureDifferenceSignal = Co2DifferenceSignal + 1;
constexpr uint8_t HumidityDifferenceSignal = TemperatureDifferenceSignal + 1;
constexpr uint8_t DryingPotentialSignal = HumidityDifferenceSignal + 1;
constexpr uint8_t EstimatedDryingPotentialSignal = DryingPotentialSignal + 1;
static_assert(EstimatedDryingPotentialSignal < PhysicalTag, "Virtual and physical IDs must remain separate");
constexpr bool isDryingQuantity(unsigned id) {
  return id == DryingPotentialSignal || id == EstimatedDryingPotentialSignal;
}
constexpr bool isVirtualQuantity(unsigned id) {
  return id >= AirVpdSignal && id <= EstimatedDryingPotentialSignal;
}
constexpr uint32_t InputMaxAgeMs = 10000;
constexpr unsigned MaxCurvePoints = 6;
struct CurvePoint {
  float input = 0;
  uint8_t percent = 0;
};
constexpr unsigned MaxPolicySources = 8;
constexpr uint32_t MaxPolicySkewMs = 2000;
struct SourcePolicy {
  char sources[MaxPolicySources][40] = {};
  unsigned count = 0, quorum = 0;
  double maxSpread = 0;

  bool operator==(const SourcePolicy& other) const {
    if (count != other.count || quorum != other.quorum || maxSpread != other.maxSpread) return false;
    for (unsigned i = 0; i < count; ++i) {
      if (strcmp(sources[i], other.sources[i])) return false;
    }
    return true;
  }
};
struct Rule {
  std::shared_ptr<const SourcePolicy> sourcePolicy;
  char source[40] = {};
  uint8_t signal = 0;
  bool raise = false, hasMinimum = false, hasMaximum = false;
  float target = 0, minimum = 0, maximum = 0, band = 2, hysteresis = 0.5f;
  int16_t belowPercent = -1, abovePercent = -1;
  uint16_t delaySeconds = 5;
  uint8_t curveCount = 0;
  float curveHysteresis = 0, curveSlew = 0;
  CurvePoint curve[MaxCurvePoints];
};
enum class ConditionOp : uint8_t {
  Gt, Ge, Lt, Le, Eq, Ne, Within, Outside, Valid, Invalid, AboveTarget, BelowTarget, TimeWindow, DateRange, TrendAbove, TrendBelow, MeanAbove, MeanBelow, And, Or, Not
};
enum class ConditionResult : uint8_t { False, True, Unknown };
struct ConditionNode {
  ConditionOp op{};
  uint8_t rule = 0, rightRule = MaxRules, end = 0, weekdays = 127;
  bool rightTarget = false;
  uint8_t medianSamples = 0;
  float value = 0, upper = 0;
};
struct Condition {
  static constexpr unsigned MaxNodes = 15;
  ConditionNode nodes[MaxNodes];
  uint8_t count = 0;
};
inline bool conditionRequiresCalendar(const Condition& condition) {
  if (condition.count > Condition::MaxNodes) return true;
  for (unsigned i = 0; i < condition.count; ++i) {
    const auto op = condition.nodes[i].op;
    if (op == ConditionOp::TimeWindow || op == ConditionOp::DateRange) return true;
  }
  return false;
}
enum class DemandPolicy : uint8_t { Highest, Lowest, Priority, Exclusive, Branches };
struct Config {
  uint8_t count = 0, fallbackPercent = 0;
  uint16_t pulseMs = 1000;
  uint32_t cooldownSeconds = 3600;
  Rule rules[MaxRules];
  Condition condition;
  DemandPolicy demandPolicy = DemandPolicy::Highest;
  uint8_t thenPercent = 0, elsePercent = 0;
};
struct Reading {
  Reading(float sample = 0, bool usable = false, uint32_t age = UINT32_MAX, bool knownTime = true)
      : value(sample), valid(usable), sampleTimeKnown(knownTime), ageMs(age) {}
  float value = 0;
  bool valid = false;
  bool sampleTimeKnown = true;
  uint32_t ageMs = UINT32_MAX;
};
inline grovaSignal::Quality quality(const Reading& input) {
  return grovaSignal::classify(input.value, input.valid, input.ageMs, InputMaxAgeMs);
}
struct SourceSelection {
  Reading input;
  int8_t selected = -1;
  unsigned valid = 0;
  uint32_t youngest = UINT32_MAX, oldest = 0;
  float low = 0, high = 0;
  const char* reason = "primary";
  const char* primaryQuality = "MISSING";
  double spread() const { return double(high) - low; }
};
template<class Reader>
SourceSelection selectSources(const SourcePolicy& policy, Reader read) {
  SourceSelection result;
  for (unsigned i = 0; i < policy.count; ++i) {
    const Reading input = read(policy.sources[i]);
    const auto state = quality(input);
    if (!i) result.primaryQuality = input.sampleTimeKnown ? grovaSignal::label(state) : "unknown_sample_time";
    if (!input.sampleTimeKnown || state != grovaSignal::Quality::Valid) continue;
    if (!result.valid++) {
      result.selected = i;
      result.input = input;
      result.low = result.high = input.value;
    }
    if (input.value < result.low) result.low = input.value;
    if (input.value > result.high) result.high = input.value;
    if (input.ageMs < result.youngest) result.youngest = input.ageMs;
    if (input.ageMs > result.oldest) result.oldest = input.ageMs;
  }
  if (result.valid < policy.quorum) result.reason = "below_quorum";
  else if (result.oldest - result.youngest > MaxPolicySkewMs) result.reason = "sample_skew";
  else if (result.spread() > policy.maxSpread) result.reason = "disagreement";
  else {
    result.reason = result.selected ? "fallback" : "primary";
    return result;
  }
  result.input = {};
  result.selected = -1;
  return result;
}
template<class Reader>
SourceSelection resolveRule(const Rule& rule, Reader read) {
  if (rule.sourcePolicy) return selectSources(*rule.sourcePolicy, [&](const char* source) {
    return read(rule.signal, source);
  });
  SourceSelection result;
  result.input = read(rule.signal, rule.source);
  return result;
}
struct RuleState {
  int8_t zone = 0, pending = 0;
  uint32_t since = 0;
  bool curveReady = false;
  uint32_t curveUpdatedAt = 0;
  float curveInput = 0, curveOutput = 0;
};
struct State {
  RuleState rules[MaxRules];
};
struct RuleDiagnostic {
  int8_t selected = -1;
  const char* selectionReason = nullptr;
  const char* primaryQuality = nullptr;
  Reading input;
  unsigned normalPercent = 0, requestedPercent = 0;
  int16_t action = -1;
  int8_t zone = 0, pending = 0;
  uint32_t pendingMs = 0;
};
struct Decision {
  RuleDiagnostic rules[MaxRules];
  uint32_t evaluatedAt = 0;
  uint8_t missingMask = 0;
  bool evaluated = false;
  bool conditionEvaluated = false;
  ConditionResult conditionResult = ConditionResult::Unknown;
  unsigned percent = 0;
  int winner = -1;
  uint16_t warnings = 0;
  const char* reason = "NOT_CONFIGURED";
};
inline bool validClimateLimits(const Rule& rule, float low, float high) {
  const auto inRange = [=](float value) { return value >= low && value <= high; };
  return inRange(rule.target) && (!rule.hasMinimum || inRange(rule.minimum)) &&
         (!rule.hasMaximum || inRange(rule.maximum)) && rule.band <= high - low;
}

inline bool validCurve(const Rule& rule) {
  if (rule.curveCount < 2 || rule.curveCount > MaxCurvePoints ||
      !isfinite(rule.curveHysteresis) || rule.curveHysteresis < 0 ||
      !isfinite(rule.curveSlew) || rule.curveSlew < 0 || rule.curveSlew > 100) return false;
  if (rule.curveHysteresis > double(rule.curve[rule.curveCount - 1].input) - rule.curve[0].input) return false;
  const bool rising = rule.curve[0].percent <= rule.curve[rule.curveCount - 1].percent;
  for (unsigned n = 0; n < rule.curveCount; ++n) {
    const auto point = rule.curve[n];
    if (!isfinite(point.input) || fabsf(point.input) > 1e9f || point.percent > 100) return false;
    if (n) {
      const auto previous = rule.curve[n - 1];
      if (point.input <= previous.input || (rising ? point.percent < previous.percent : point.percent > previous.percent)) return false;
    }
  }
  return true;
}

inline unsigned curveDemand(const Rule& rule, float value) {
  if (value <= rule.curve[0].input) return rule.curve[0].percent;
  for (unsigned n = 1; n < rule.curveCount; ++n) {
    const auto right = rule.curve[n];
    if (value > right.input) continue;
    const auto left = rule.curve[n - 1];
    const double fraction = (double(value) - left.input) / (double(right.input) - left.input);
    return unsigned(lround(left.percent + fraction * (int(right.percent) - int(left.percent))));
  }
  return rule.curve[rule.curveCount - 1].percent;
}

// Block drafts bind each threshold to its own input. Reject unrelated gates,
// limits and timing parameters rather than silently ignoring them.
inline bool validBranches(const Config& c, bool analog, bool pulse) {
  if (pulse || !c.count || c.count > MaxRules || c.condition.count > Condition::MaxNodes ||
      c.thenPercent == c.elsePercent || !c.condition.count) return false;
  for (const auto percent : {c.thenPercent, c.elsePercent}) {
    if (percent > 100 || (!analog && percent && percent != 100)) return false;
  }
  unsigned pos = 0;
  if (c.count > 1) {
    const auto& group = c.condition.nodes[pos++];
    if ((group.op != ConditionOp::And && group.op != ConditionOp::Or) ||
        group.end != c.condition.count) return false;
  }
  for (unsigned i = 0; i < c.count; ++i) {
    const auto& rule = c.rules[i];
    if (rule.curveCount || rule.hasMinimum || rule.hasMaximum || rule.sourcePolicy ||
        rule.hysteresis || rule.delaySeconds || rule.band != 1 || pos >= c.condition.count) return false;
    const auto& node = c.condition.nodes[pos++];
    if (node.rule != i || node.end != pos || node.op > ConditionOp::Le ||
        !node.rightTarget || node.rightRule != i || node.value != 0 ||
        rule.raise != (node.op == ConditionOp::Lt || node.op == ConditionOp::Le)) return false;
  }
  return pos == c.condition.count;
}

inline bool valid(const Config& c, bool analog, bool pulse, unsigned maxRuntime) {
  if (c.demandPolicy == DemandPolicy::Branches && !validBranches(c, analog, pulse)) return false;
  if (c.count > MaxRules || c.fallbackPercent > 100 ||
      (!analog && c.fallbackPercent != 0 && c.fallbackPercent != 100) ||
      (pulse && (c.fallbackPercent != 0 || !c.pulseMs || c.pulseMs > maxRuntime ||
                 c.cooldownSeconds < 60 || c.cooldownSeconds > 86400))) {
    return false;
  }
  for (unsigned n = 0; n < c.count; ++n) {
    const auto& r = c.rules[n];
    if ((!r.curveCount && (r.curveHysteresis || r.curveSlew)) ||
        (r.curveCount && (!analog || pulse || !validCurve(r))) || !*r.source ||
        (!isPhysicalQuantity(r.signal) && !isVirtualQuantity(r.signal)) ||
        !isfinite(r.target) || !isfinite(r.band) || r.band <= 0 ||
        !isfinite(r.hysteresis) || r.hysteresis < 0 || r.hysteresis > r.band ||
        r.delaySeconds > 300 || (r.hasMinimum && (!isfinite(r.minimum) || r.minimum >= r.target)) ||
        (r.hasMaximum && (!isfinite(r.maximum) || r.maximum <= r.target)) ||
        (r.hasMinimum && r.hasMaximum && r.hysteresis >= r.maximum - r.minimum)) {
      return false;
    }
    if (((r.signal == DewPointSignal || r.signal == EstimatedWetBulbSignal) &&
         !validClimateLimits(r, -40, 60)) ||
        (r.signal == DewPointMarginSignal && !validClimateLimits(r, -100, 100)) ||
        ((r.signal == TemperatureDifferenceSignal || r.signal == HumidityDifferenceSignal) &&
         !validClimateLimits(r, -100, 100)) ||
        (isDryingQuantity(r.signal) && !validClimateLimits(r, -2000, 2000)) ||
        (r.signal == Co2DifferenceSignal && !validClimateLimits(r, -40000, 40000)) ||
        (isLeafVpdQuantity(r.signal) && !validClimateLimits(r, -21, 21)) ||
        (r.signal == AbsoluteHumiditySignal && !validClimateLimits(r, 0, 131)) ||
        ((r.signal == SaturationVaporPressureSignal || r.signal == VaporPressureSignal) &&
         !validClimateLimits(r, 0, 21))) {
      return false;
    }
    for (int action : {int(r.belowPercent), int(r.abovePercent)}) {
      if (action < -1 || action > 100 ||
          (!analog && action != -1 && action != 0 && action != 100)) {
        return false;
      }
    }
  }
  return true;
}
// Reader resolves the exact persisted device source, never a global best-source alias.
template <class Reader>
Decision evaluate(const Config& c, State& state, uint32_t now, bool analog, Reader read) {
  Decision result;
  result.evaluated = true;
  result.evaluatedAt = now;
  if (!c.count) {
    return result;
  }
  Reading values[MaxRules];
  for (unsigned n = 0; n < c.count; ++n) {
    const auto selection = resolveRule(c.rules[n], read);
    values[n] = selection.input;
    result.rules[n].selected = selection.selected;
    result.rules[n].selectionReason = selection.reason;
    result.rules[n].primaryQuality = selection.primaryQuality;
    result.rules[n].input = values[n];
    if (quality(values[n]) != grovaSignal::Quality::Valid) {
      result.missingMask |= uint8_t(1U << n);
      if (result.winner < 0) {
        result.winner = n;
      }
    }
  }
  if (result.missingMask) {
    state = State{};
    result.percent = c.fallbackPercent;
    result.reason = "SENSOR_MISSING";
    return result;
  }
  // Only applyConfiguredCondition may choose a branch. Until then stay off.
  if (c.demandPolicy == DemandPolicy::Branches) return result;
  result.reason = "TARGET_REACHED";
  int overrideWinner = -1;
  unsigned activeNormalRules = 0;
  for (unsigned n = 0; n < c.count; ++n) {
    const auto& r = c.rules[n];
    auto& s = state.rules[n];
    const float v = values[n].value;
    const float deviation = r.raise ? r.target - v : v - r.target;
    int zone = 0;
    if (r.hasMinimum && (v < r.minimum || (s.zone == -2 && v < r.minimum + r.hysteresis))) {
      zone = -2;
    } else if (r.hasMaximum && (v > r.maximum || (s.zone == 2 && v > r.maximum - r.hysteresis))) {
      zone = 2;
    } else if (deviation > (s.zone == 1 ? 0 : r.hysteresis)) {
      zone = 1;
    }
    if (zone != s.pending) {
      s.pending = zone;
      s.since = now;
    }
    if (uint32_t(now - s.since) >= uint32_t(r.delaySeconds) * 1000) {
      s.zone = s.pending;
    }
    const bool warning = s.zone == -2 || s.zone == 2;
    if (warning) {
      result.warnings |= uint16_t(1U << (n * 2 + (s.zone == 2 ? 1 : 0)));
    }
    const int special = s.zone == -2 ? r.belowPercent : s.zone == 2 ? r.abovePercent : -1;
    unsigned demand = 0;
    if (r.curveCount) {
      if (!s.curveReady || fabs(double(v) - s.curveInput) >= r.curveHysteresis) s.curveInput = v;
      const float desired = curveDemand(r, s.curveInput);
      if (s.curveReady && r.curveSlew > 0) {
        const float step = r.curveSlew * (uint32_t(now - s.curveUpdatedAt) / 1000.0f);
        s.curveOutput += fminf(step, fmaxf(-step, desired - s.curveOutput));
      } else {
        s.curveOutput = desired;
      }
      s.curveReady = true;
      s.curveUpdatedAt = now;
      demand = unsigned(lroundf(s.curveOutput));
    } else if (s.zone && deviation > 0) {
      const double percent = 100.0 * deviation / r.band;
      demand = analog ? unsigned(fmin(100, fmax(1, ceil(percent)))) : 100;
    }
    auto& diagnostic = result.rules[n];
    diagnostic.normalPercent = demand;
    diagnostic.requestedPercent = warning && special >= 0 ? unsigned(special) : demand;
    diagnostic.action = warning ? special : -1;
    diagnostic.zone = s.zone;
    diagnostic.pending = s.pending;
    const uint32_t wait = uint32_t(r.delaySeconds) * 1000, elapsed = uint32_t(now - s.since);
    diagnostic.pendingMs = s.zone != s.pending && elapsed < wait ? wait - elapsed : 0;
    if (warning && special >= 0 && overrideWinner < 0) {
      overrideWinner = n;
      result.percent = special;
      result.winner = n;
      result.reason = s.zone == -2 ? "BELOW_MINIMUM" : "ABOVE_MAXIMUM";
    }
    if (overrideWinner >= 0) {
      continue;
    }
    bool select = false;
    switch (c.demandPolicy) {
      case DemandPolicy::Branches: break;
      case DemandPolicy::Highest: select = demand > result.percent; break;
      case DemandPolicy::Lowest: select = result.winner < 0 || demand < result.percent; break;
      case DemandPolicy::Exclusive:
        if (demand) ++activeNormalRules;
        select = demand && activeNormalRules == 1;
        break;
      case DemandPolicy::Priority: select = result.winner < 0 && demand > 0; break;
    }
    if (select) {
      result.percent = demand;
      result.winner = n;
      result.reason = demand ? "TARGET_CONTROL" : "TARGET_REACHED";
    }
  }
  if (overrideWinner < 0 && activeNormalRules > 1) {
    result.percent = 0;
    result.winner = -1;
    result.reason = "NORMAL_CONFLICT";
  }
  return result;
}
}  // namespace founderAutomation
