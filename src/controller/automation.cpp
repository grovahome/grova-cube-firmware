#include "controller/automation.h"
#include "controller/history.h"

#include "controller/clock.h"
#include "controller/devices.h"
#include "controller/rtc_codec.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "modules/signal_registry.h"
namespace founderAutomation {
using founderVirtualSensors::Quantity;
static Quantity virtualQuantity(unsigned signal) {
  switch (signal) {
    case AirVpdSignal: return Quantity::AirVpd;
    case DewPointSignal: return Quantity::DewPoint;
    case AbsoluteHumiditySignal: return Quantity::AbsoluteHumidity;
    case SaturationVaporPressureSignal: return Quantity::SaturationVaporPressure;
    case VaporPressureSignal: return Quantity::VaporPressure;
    case EstimatedWetBulbSignal: return Quantity::WetBulb;
    case DewPointMarginSignal: return Quantity::DewPointMargin;
    case LeafVpdSignal: return Quantity::LeafVpd;
    case EstimatedLeafVpdSignal: return Quantity::EstimatedLeafVpd;
    case Co2DifferenceSignal: return Quantity::Co2Difference;
    case TemperatureDifferenceSignal: return Quantity::TemperatureDifference;
    case HumidityDifferenceSignal: return Quantity::HumidityDifference;
    case DryingPotentialSignal: return Quantity::DryingPotential;
    case EstimatedDryingPotentialSignal: return Quantity::EstimatedDryingPotential;
    default: return Quantity::Count;
  }
}

const char* quantityName(unsigned signal) {
  return isVirtualQuantity(signal)
             ? founderVirtualSensors::quantityInfo(virtualQuantity(signal)).id
             : signalRegistry_name(physicalSignalId(signal));
}

const char* quantityUnit(unsigned signal) {
  return isVirtualQuantity(signal)
             ? founderVirtualSensors::quantityInfo(virtualQuantity(signal)).unit
             : signalRegistry_unit(physicalSignalId(signal));
}
bool quantityId(const char* name, unsigned& id) {
  if (!name) return false;
  SignalId physical;
  if (signalRegistry_idFromName(name, physical)) {
    id = physicalQuantityId(physical);
    return true;
  }
  for (id = AirVpdSignal; isVirtualQuantity(id); ++id) {
    if (!strcmp(name, quantityName(id))) return true;
  }
  return false;
}
bool knowsNamedSignal(unsigned signal, const char* source) {
  return isVirtualQuantity(signal) && founderVirtualSensors::knowsSignal(source, virtualQuantity(signal));
}
static bool number(JsonVariantConst v) {
  return v.is<float>() && isfinite(v.as<float>());
}
static const char* demandPolicyName(DemandPolicy policy) {
  switch (policy) {
    case DemandPolicy::Branches: return "branches";
    case DemandPolicy::Lowest: return "lowest";
    case DemandPolicy::Exclusive: return "exclusive";
    case DemandPolicy::Priority: return "priority";
    default: return "highest";
  }
}
bool parse(JsonVariantConst value, Config& next, bool analog, bool pulse, unsigned maxRuntime,
           String& error, bool allowClimateSignals) {
  if (value.isNull()) {
    return true;
  }
  auto fail = [&]() {
    error =
        "Invalid sensor automation: check sources, targets, limits, hysteresis, actions and pulse "
        "protection";
    return false;
  };
  if (!value.is<JsonObjectConst>() || !value["rules"].is<JsonArrayConst>() ||
      value["rules"].size() > MaxRules) {
    return fail();
  }
  if (!value["demand_policy"].isNull()) {
    if (!value["demand_policy"].is<const char*>()) return fail();
    const char* policy = value["demand_policy"];
    if (!strcmp(policy, "lowest")) next.demandPolicy = DemandPolicy::Lowest;
    else if (!strcmp(policy, "exclusive")) next.demandPolicy = DemandPolicy::Exclusive;
    else if (!strcmp(policy, "priority")) next.demandPolicy = DemandPolicy::Priority;
    else if (!strcmp(policy, "branches")) next.demandPolicy = DemandPolicy::Branches;
    else if (strcmp(policy, "highest")) return fail();
  }
  if (next.demandPolicy == DemandPolicy::Branches) {
    for (const char* key : {"then_percent", "else_percent", "fallback_percent"}) {
      if (!value[key].is<unsigned>() || value[key].as<unsigned>() > 100) return fail();
    }
    next.thenPercent = value["then_percent"];
    next.elsePercent = value["else_percent"];
  } else if (!value["then_percent"].isUnbound() || !value["else_percent"].isUnbound()) {
    return fail();
  }
  if (!value["fallback_percent"].isNull()) {
    if (!value["fallback_percent"].is<unsigned>() ||
        value["fallback_percent"].as<unsigned>() > 100) {
      return fail();
    }
    next.fallbackPercent = value["fallback_percent"];
  }
  if (pulse) {
    if (!value["pulse_ms"].isNull()) {
      if (!value["pulse_ms"].is<unsigned>() || value["pulse_ms"].as<unsigned>() > maxRuntime) {
        return fail();
      }
      next.pulseMs = value["pulse_ms"];
    }
    if (!value["cooldown_s"].isNull()) {
      if (!value["cooldown_s"].is<uint32_t>()) {
        return fail();
      }
      next.cooldownSeconds = value["cooldown_s"];
    }
  } else if (!value["pulse_ms"].isNull() || !value["cooldown_s"].isNull()) {
    return fail();
  }
  for (JsonObjectConst item : value["rules"].as<JsonArrayConst>()) {
    auto& r = next.rules[next.count++];
    const char* quantity = item["signal"];
    if (!item["source"].is<const char*>() || !quantity) {
      return fail();
    }
    const auto sourceText = item["source"].as<JsonString>();
    const char* source = sourceText.c_str();
    const size_t len = sourceText.size();
    const bool named = founderVirtualSensors::isNamedSource(source);
    unsigned signal;
    if (!quantityId(quantity, signal)) return fail();
    if (isVirtualQuantity(signal)) {
      if (!allowClimateSignals || (!named && signal != AirVpdSignal)) return fail();
    } else if (named) return fail();
    r.signal = signal;
    if (!len || len >= sizeof(r.source) || strlen(source) != len) {
      return fail();
    }
    for (size_t i = 0; i < len; ++i) {
      if (uint8_t(source[i]) < 32) {
        return fail();
      }
    }
    strcpy(r.source, source);
    if (!item["source_policy"].isUnbound()) {
      std::shared_ptr<SourcePolicy> policy;
      try {
        policy = std::make_shared<SourcePolicy>();
      } catch (const std::bad_alloc&) {
        error = "Not enough memory for sensor source policy";
        return false;
      }
      SignalId quantity;
      if (!founderApp::readSourcePolicy(item["source_policy"].as<JsonObjectConst>(), quantity, *policy) ||
          physicalQuantityId(quantity) != signal || strcmp(source, policy->sources[0])) return fail();
      // Rules retain immutable selections; identical validated policies can share their source table.
      r.sourcePolicy = policy;
      for (unsigned i = 0; i + 1 < next.count; ++i) {
        const auto& previous = next.rules[i].sourcePolicy;
        if (previous && *previous == *policy) {
          r.sourcePolicy = previous;
          break;
        }
      }
    }
    if (!number(item["target"]) || !item["direction"].is<const char*>()) {
      return fail();
    }
    const char* direction = item["direction"];
    if (strcmp(direction, "raise") && strcmp(direction, "lower")) {
      return fail();
    }
    r.raise = !strcmp(direction, "raise");
    r.target = item["target"];
    if (!item["band"].isNull()) {
      if (!number(item["band"])) {
        return fail();
      }
      r.band = item["band"];
    }
    if (!item["hysteresis"].isNull()) {
      if (!number(item["hysteresis"])) {
        return fail();
      }
      r.hysteresis = item["hysteresis"];
    }
    if (!item["delay_s"].isNull()) {
      if (!item["delay_s"].is<unsigned>() || item["delay_s"].as<unsigned>() > 300) {
        return fail();
      }
      r.delaySeconds = item["delay_s"];
    }
    r.hasMinimum = !item["minimum"].isNull();
    r.hasMaximum = !item["maximum"].isNull();
    if (r.hasMinimum) {
      if (!number(item["minimum"])) {
        return fail();
      }
      r.minimum = item["minimum"];
    }
    if (r.hasMaximum) {
      if (!number(item["maximum"])) {
        return fail();
      }
      r.maximum = item["maximum"];
    }
    for (const char* key : {"below_percent", "above_percent"}) {
      if (!item[key].isNull() && (!item[key].is<unsigned>() || item[key].as<unsigned>() > 100)) {
        return fail();
      }
    }
    if (!item["curve"].isNull()) {
      const auto points = item["curve"].as<JsonArrayConst>();
      if (!analog || pulse || points.size() < 2 || points.size() > MaxCurvePoints) return fail();
      for (const auto point : points) {
        if (!point.is<JsonObjectConst>() || point.size() != 2 || !number(point["input"]) ||
            !point["percent"].is<unsigned>() || point["percent"].as<unsigned>() > 100) return fail();
        auto& knot = r.curve[r.curveCount++];
        knot.input = point["input"];
        knot.percent = point["percent"];
      }
    }
    if (!item["curve_hysteresis"].isNull()) {
      if (!r.curveCount || !number(item["curve_hysteresis"])) return fail();
      r.curveHysteresis = item["curve_hysteresis"];
    }
    if (!item["curve_slew_pct_s"].isNull()) {
      if (!r.curveCount || !number(item["curve_slew_pct_s"])) return fail();
      r.curveSlew = item["curve_slew_pct_s"];
    }
    r.belowPercent = item["below_percent"].isNull() ? -1 : item["below_percent"].as<int>();
    r.abovePercent = item["above_percent"].isNull() ? -1 : item["above_percent"].as<int>();
    if ((!r.hasMinimum && r.belowPercent >= 0) || (!r.hasMaximum && r.abovePercent >= 0)) {
      return fail();
    }
  }
  if (!value["condition"].isNull() &&
      !parseCondition(value["condition"].as<JsonObjectConst>(), next, next.condition)) {
    error = "Invalid saved automation condition";
    return false;
  }
  return valid(next, analog, pulse, maxRuntime) || fail();
}
void append(JsonObject row, const Config& c) {
  auto a = row["automation"].to<JsonObject>();
  a["fallback_percent"] = c.fallbackPercent;
  if (c.demandPolicy != DemandPolicy::Highest) a["demand_policy"] = demandPolicyName(c.demandPolicy);
  if (c.demandPolicy == DemandPolicy::Branches) {
    a["then_percent"] = c.thenPercent;
    a["else_percent"] = c.elsePercent;
  }
  if (c.condition.count) appendCondition(a["condition"].to<JsonObject>(), c.condition);
  auto rules = a["rules"].to<JsonArray>();
  for (unsigned n = 0; n < c.count; ++n) {
    const auto& r = c.rules[n];
    auto v = rules.add<JsonObject>();
    v["source"] = r.source;
    v["signal"] = quantityName(r.signal);
    if (r.sourcePolicy) {
      auto policy = v["source_policy"].to<JsonObject>();
      policy["signal"] = quantityName(r.signal);
      policy["quorum"] = r.sourcePolicy->quorum;
      policy["max_spread"] = r.sourcePolicy->maxSpread;
      auto sources = policy["sources"].to<JsonArray>();
      for (unsigned i = 0; i < r.sourcePolicy->count; ++i) sources.add(r.sourcePolicy->sources[i]);
    }
    v["direction"] = r.raise ? "raise" : "lower";
    v["target"] = r.target;
    v["band"] = r.band;
    v["hysteresis"] = r.hysteresis;
    v["delay_s"] = r.delaySeconds;
    if (r.curveCount) {
      if (r.curveHysteresis > 0) v["curve_hysteresis"] = r.curveHysteresis;
      if (r.curveSlew > 0) v["curve_slew_pct_s"] = r.curveSlew;
      auto points = v["curve"].to<JsonArray>();
      for (unsigned n = 0; n < r.curveCount; ++n) {
        auto point = points.add<JsonObject>();
        point["input"] = r.curve[n].input;
        point["percent"] = r.curve[n].percent;
      }
    }
    if (r.hasMinimum) {
      v["minimum"] = r.minimum;
    }
    if (r.hasMaximum) {
      v["maximum"] = r.maximum;
    }
    if (r.belowPercent >= 0) {
      v["below_percent"] = r.belowPercent;
    }
    if (r.abovePercent >= 0) {
      v["above_percent"] = r.abovePercent;
    }
  }
}
void appendDecision(JsonObject row, const Decision& d, const Config& config, const char* block) {
  auto r = row["automation_status"].to<JsonObject>();
  r["reason"] = d.reason;
  r["condition_requires_calendar"] = conditionRequiresCalendar(config.condition);
  if (d.conditionEvaluated && !block) r["condition_result"] = conditionLabel(d.conditionResult);
  r["demand_percent"] = d.percent;
  r["demand_policy"] = demandPolicyName(config.demandPolicy);
  r["winning_rule"] = d.winner;
  r["warning_mask"] = d.warnings;
  r["execution_block"] = block ? block : (!d.evaluated ? "WAIT_EVALUATION" : "NONE");
  const ReadingAt read{uint32_t(millis())};
  const uint32_t elapsed = read.now - d.evaluatedAt;
  if (d.evaluated) {
    r["evaluated_at_ms"] = d.evaluatedAt;
    r["evaluated_age_ms"] = elapsed;
  } else {
    r["evaluated_at_ms"] = nullptr;
    r["evaluated_age_ms"] = nullptr;
  }
  auto rules = r["rules"].to<JsonArray>();
  for (unsigned n = 0; n < config.count; ++n) {
    const auto& rule = config.rules[n];
    const auto& sample = d.rules[n];
    const bool live = block || !d.evaluated;
    const auto observedSelection = live ? resolveRule(rule, read) : SourceSelection{};
    auto input = live ? observedSelection.input : sample.input;
    if (!live && input.ageMs != UINT32_MAX) {
      input.ageMs =
          uint64_t(input.ageMs) + elapsed >= UINT32_MAX ? UINT32_MAX - 1 : input.ageMs + elapsed;
    }
    const auto quality = founderAutomation::quality(input);
    const bool valid = quality == grovaSignal::Quality::Valid;
    const char* inputState = grovaSignal::label(quality);
    auto item = rules.add<JsonObject>();
    if (rule.sourcePolicy) {
      const int selected = live ? observedSelection.selected : sample.selected;
      item["selected_source"] = selected >= 0 ? rule.sourcePolicy->sources[selected] : nullptr;
      item["selection_reason"] = live ? observedSelection.reason : sample.selectionReason;
      item["primary_quality"] = live ? observedSelection.primaryQuality : sample.primaryQuality;
    }
    item["priority"] = n + 1;
    item["source"] = rule.source;
    item["signal"] = quantityName(rule.signal);
    item["unit"] = quantityUnit(rule.signal);
    item["input_state"] = inputState;
    item["valid"] = valid;
    if (input.ageMs == UINT32_MAX) {
      item["age_ms"] = nullptr;
    } else {
      item["age_ms"] = input.ageMs;
    }
    if (valid) {
      item["value"] = input.value;
    } else {
      item["value"] = nullptr;
    }
    const char* observed = valid && rule.hasMinimum && input.value < rule.minimum ? "BELOW_MINIMUM"
                           : valid && rule.hasMaximum && input.value > rule.maximum
                               ? "ABOVE_MAXIMUM"
                               : "NONE";
    item["observed_limit"] = observed;
    item["active_limit"] = !live && sample.zone == -2  ? "BELOW_MINIMUM"
                           : !live && sample.zone == 2 ? "ABOVE_MAXIMUM"
                                                       : "NONE";
    const bool applicable = !live && !d.missingMask && valid;
    if (applicable && config.demandPolicy != DemandPolicy::Branches) {
      item["normal_demand_percent"] = sample.normalPercent;
      item["requested_percent"] = sample.requestedPercent;
    } else {
      item["normal_demand_percent"] = nullptr;
      item["requested_percent"] = nullptr;
    }
    item["selected"] = applicable && d.winner == int(n);
    if (applicable && sample.action >= 0) {
      item["limit_action_percent"] = sample.action;
    } else {
      item["limit_action_percent"] = nullptr;
    }
    item["pending_ms"] =
        applicable ? (sample.pendingMs > elapsed ? sample.pendingMs - elapsed : 0) : 0;
    item["decision"] = block                        ? block
                       : !d.evaluated               ? "WAIT_EVALUATION"
                       : !valid                     ? inputState
                       : d.missingMask              ? "FALLBACK"
                       : config.demandPolicy == DemandPolicy::Branches ? d.reason
                       : sample.pendingMs > elapsed ? "DELAY"
                       : d.winner == int(n)         ? "SELECTED"
                       : sample.action >= 0 || !strcmp(d.reason, "BELOW_MINIMUM") ||
                               !strcmp(d.reason, "ABOVE_MAXIMUM")
                           ? "LOWER_PRIORITY"
                       : sample.normalPercent && (d.conditionEvaluated && d.conditionResult != ConditionResult::True)
                           ? d.reason
                       : sample.normalPercent && !strcmp(d.reason, "NORMAL_CONFLICT") ? d.reason
                       : sample.normalPercent && sample.normalPercent == d.percent ? "SAME_DEMAND"
                       : sample.normalPercent && config.demandPolicy == DemandPolicy::Lowest ? "HIGHER_DEMAND"
                       : sample.normalPercent && config.demandPolicy == DemandPolicy::Priority ? "NORMAL_PRIORITY"
                       : sample.normalPercent ? "LOWER_DEMAND"
                                              : "TARGET_REACHED";
  }
}
namespace {
using Op = ConditionOp;
using Result = ConditionResult;

constexpr const char* conditionOps[] = {
    "gt", "ge", "lt", "le", "eq", "ne", "within", "outside", "is_valid", "is_invalid",
    "above_target", "below_target", "time_window", "date_range", "trend_above", "trend_below", "mean_above", "mean_below", "and", "or", "not"};
static_assert(sizeof(conditionOps) / sizeof(conditionOps[0]) == unsigned(Op::Not) + 1,
              "Condition operator names must cover every operator");

bool meanPredicate(Op op) { return op == Op::MeanAbove || op == Op::MeanBelow; }
bool measuredWindowPredicate(Op op) {
  return op == Op::TrendAbove || op == Op::TrendBelow || meanPredicate(op);
}
unsigned packDate(unsigned date) {
  const unsigned year = date / 10000, month = date / 100 % 100, day = date % 100;
  if (year < 2000 || year > 9999 || !day || day > unsigned(rv3032::monthDays(year, month))) return 0;
  // Store exact Gregorian components in the condition's float operand.
  return year * 512 + month * 32 + day;
}

unsigned unpackDate(unsigned packed) {
  return packed / 512 * 10000 + packed / 32 % 16 * 100 + packed % 32;
}

bool parseConditionNode(JsonObjectConst expression, const Config& config, Condition& condition,
                        unsigned depth) {
  if (depth > 4 || condition.count >= Condition::MaxNodes || !expression["op"].is<const char*>()) {
    return false;
  }
  const char* name = expression["op"];
  unsigned index = 0;
  while (index < sizeof(conditionOps) / sizeof(conditionOps[0]) && strcmp(name, conditionOps[index])) ++index;
  if (index == sizeof(conditionOps) / sizeof(conditionOps[0])) return false;
  auto& node = condition.nodes[condition.count++];
  node.op = Op(index);
  if (node.op >= Op::And) {
    const auto args = expression["args"].as<JsonArrayConst>();
    if (expression.size() != 2 || (node.op == Op::Not ? args.size() != 1 : args.size() < 2)) return false;
    for (const auto child : args) {
      if (!parseConditionNode(child.as<JsonObjectConst>(), config, condition, depth + 1)) return false;
    }
  } else if (node.op == Op::TimeWindow) {
    if (expression.size() == 4 && expression["weekdays"].is<unsigned>()) {
      const unsigned days = expression["weekdays"];
      if (!days || days > 127) return false;
      node.weekdays = days;
    } else if (expression.size() != 3) {
      return false;
    }
    if (!expression["start_minute"].is<unsigned>() ||
        !expression["end_minute"].is<unsigned>()) return false;
    const unsigned start = expression["start_minute"], end = expression["end_minute"];
    if (start >= 1440 || end > 1440 || start == end) return false;
    node.value = start;
    node.upper = end;
  } else if (node.op == Op::DateRange) {
    if (expression.size() != 3 || !expression["start_date"].is<unsigned>() ||
        !expression["end_date"].is<unsigned>()) return false;
    const unsigned start = packDate(expression["start_date"]), end = packDate(expression["end_date"]);
    if (!start || !end || start > end) return false;
    node.value = start;
    node.upper = end;
  } else {
    if (!expression["rule"].is<unsigned>() || expression["rule"].as<unsigned>() >= config.count) return false;
    node.rule = expression["rule"];
    if (node.op <= Op::Ne) {
      node.rightTarget = expression["right_target_rule"].is<unsigned>();
      if (node.rightTarget || expression["right_rule"].is<unsigned>()) {
        if (node.rightTarget && !expression["right_rule"].isUnbound()) return false;
        const unsigned right = expression[node.rightTarget ? "right_target_rule" : "right_rule"];
        if (right >= config.count || config.rules[right].signal != config.rules[node.rule].signal) return false;
        node.rightRule = right;
        unsigned fields = 3;
        if (!expression["lookback_minutes"].isUnbound()) {
          if (node.rightTarget || !expression["lookback_minutes"].is<unsigned>()) return false;
          const unsigned minutes = expression["lookback_minutes"];
          if (!minutes || minutes > 59) return false;
          node.upper = minutes;
          ++fields;
        }
        if (number(expression["offset"])) {
          ++fields;
          node.value = expression["offset"];
          if (fabsf(node.value) > 1e9f) return false;
        }
        if (expression.size() != fields) return false;
      } else {
        const auto median = expression["median_samples"];
        if (!median.isUnbound()) {
          if (!median.is<unsigned>() || (median != 3 && median != 5)) return false;
          node.medianSamples = median.as<unsigned>();
        }
        if (expression.size() != (node.medianSamples ? 4U : 3U) || !number(expression["value"])) return false;
        node.value = expression["value"];
      }
    } else if (measuredWindowPredicate(node.op)) {
      if (expression.size() != 4 || !expression["minutes"].is<unsigned>() || !number(expression[meanPredicate(node.op) ? "value" : "per_minute"])) return false;
      const unsigned minutes = expression["minutes"];
      if (minutes != 1 && minutes != 5 && minutes != 15) return false;
      node.upper = minutes;
      node.value = expression[meanPredicate(node.op) ? "value" : "per_minute"];
      if (!isfinite(node.value)) return false;
    } else if (node.op == Op::Within || node.op == Op::Outside) {
      if (expression.size() != 4 || !number(expression["lower"]) || !number(expression["upper"])) return false;
      node.value = expression["lower"];
      node.upper = expression["upper"];
      if (node.value > node.upper) return false;
    } else if (expression.size() != 2) {
      return false;
    }
  }
  node.end = condition.count;
  return true;
}

void appendConditionNode(JsonObject expression, const Condition& condition, unsigned index) {
  const auto& node = condition.nodes[index];
  expression["op"] = conditionOps[unsigned(node.op)];
  if (node.op >= Op::And) {
    auto children = expression["args"].to<JsonArray>();
    for (unsigned i = index + 1; i < node.end; i = condition.nodes[i].end) {
      appendConditionNode(children.add<JsonObject>(), condition, i);
    }
    return;
  }
  if (node.op == Op::TimeWindow) {
    expression["start_minute"] = unsigned(node.value);
    expression["end_minute"] = unsigned(node.upper);
    if (node.weekdays != 127) expression["weekdays"] = node.weekdays;
    return;
  }
  if (node.op == Op::DateRange) {
    expression["start_date"] = unpackDate(unsigned(node.value));
    expression["end_date"] = unpackDate(unsigned(node.upper));
    return;
  }
  expression["rule"] = node.rule;
  if (node.op <= Op::Ne) {
    if (node.rightRule < MaxRules) {
      expression[node.rightTarget ? "right_target_rule" : "right_rule"] = node.rightRule;
      if (node.upper) expression["lookback_minutes"] = unsigned(node.upper);
      if (node.value != 0) expression["offset"] = node.value;
    } else {
      expression["value"] = node.value;
      if (node.medianSamples) expression["median_samples"] = node.medianSamples;
    }
  } else if (node.op == Op::Within || node.op == Op::Outside) {
    expression["lower"] = node.value;
    expression["upper"] = node.upper;
  } else if (measuredWindowPredicate(node.op)) {
    expression["minutes"] = unsigned(node.upper);
    expression[meanPredicate(node.op) ? "value" : "per_minute"] = node.value;
  }
}

Result truth(bool value) { return value ? Result::True : Result::False; }

double comparisonTolerance(double left, double right) {
  return 1e-6 * fmax(1.0, fmax(fabs(left), fabs(right)));
}

Result evaluateNode(const Condition& condition, unsigned index, const Config& config,
                    const Decision& decision, ConditionTime local, ConditionTrace* trace);

Result evaluateNodeValue(const Condition& condition, unsigned index, const Config& config,
                         const Decision& decision, ConditionTime local, ConditionTrace* trace) {
  const auto& node = condition.nodes[index];
  if (node.op == Op::Not) {
    const Result child = evaluateNode(condition, index + 1, config, decision, local, trace);
    return child == Result::Unknown ? child : truth(child == Result::False);
  }
  if (node.op == Op::And || node.op == Op::Or) {
    const bool all = node.op == Op::And;
    bool unknown = false, decisive = false;
    for (unsigned i = index + 1; i < node.end; i = condition.nodes[i].end) {
      const Result child = evaluateNode(condition, i, config, decision, local, trace);
      if (child == truth(!all)) {
        if (!trace) return child;
        decisive = true;
      }
      unknown |= child == Result::Unknown;
    }
    if (decisive) return truth(!all);
    return unknown ? Result::Unknown : truth(all);
  }

  if (node.op == Op::TimeWindow) {
    if (local.minute < 0 || local.minute >= 1440) return Result::Unknown;
    const bool afterStart = local.minute >= node.value, beforeEnd = local.minute < node.upper;
    const bool overnight = node.value > node.upper;
    if (!(overnight ? afterStart || beforeEnd : afterStart && beforeEnd)) return Result::False;
    if (node.weekdays == 127) return Result::True;
    if (local.weekday < 0 || local.weekday > 6) return Result::Unknown;
    const unsigned startDay = overnight && beforeEnd ? (local.weekday + 6) % 7 : local.weekday;
    return truth(node.weekdays & (1U << startDay));
  }
  if (node.op == Op::DateRange) {
    const unsigned date = packDate(local.date);
    return date ? truth(date >= node.value && date <= node.upper) : Result::Unknown;
  }
  const auto input = decision.rules[node.rule].input;
  const bool valid = quality(input) == grovaSignal::Quality::Valid;
  if (node.op == Op::Valid || node.op == Op::Invalid) return truth(valid == (node.op == Op::Valid));
  const auto selectedSource = [&](unsigned index) -> const char* {
    const auto& rule = config.rules[index];
    if (!rule.sourcePolicy) return rule.source;
    const int selected = decision.rules[index].selected;
    return selected >= 0 ? rule.sourcePolicy->sources[selected] : nullptr;
  };
  if (measuredWindowPredicate(node.op)) {
    const auto& rule = config.rules[node.rule];
    const auto source = selectedSource(node.rule);
    const bool mean = meanPredicate(node.op);
    const char* field = mean ? "window_means" : "trends";
    founderHistory::MeasuredWindow window;
    if (valid && input.sampleTimeKnown)
      window = founderHistory::measuredWindow(source, quantityName(rule.signal), decision.evaluatedAt, unsigned(node.upper),
          mean ? founderHistory::WindowMetric::Mean : founderHistory::WindowMetric::Slope);
    else window.reason = "left_unavailable";
    if (trace && !trace->evidenceOwner.isNull()) {
      auto items = trace->evidenceOwner[field].as<JsonArray>();
      if (items.isNull()) items = trace->evidenceOwner[field].to<JsonArray>();
      auto item = items.add<JsonObject>();
      item["node"] = index;
      item["source"] = source;
      item["signal"] = quantityName(rule.signal);
      item["minutes"] = unsigned(node.upper);
      item["reason"] = window.reason;
      item["samples"] = window.samples;
      if (window.samples) {
        item["first_sample_ms"] = window.firstSample;
        item["last_sample_ms"] = window.lastSample;
      }
      if (isfinite(window.value)) item[mean ? "value" : "per_minute"] = window.value;
    }
    if (!isfinite(window.value)) return Result::Unknown;
    const double delta = window.value - node.value;
    const double tolerance = comparisonTolerance(window.value, node.value);
    return truth((node.op == Op::TrendAbove || node.op == Op::MeanAbove) ? delta > tolerance : delta < -tolerance);
  }
  double right = node.value;
  const bool historical = node.op <= Op::Ne && node.rightRule < MaxRules && node.upper > 0;
  if (historical) {
    const auto& rule = config.rules[node.rightRule];
    const auto source = selectedSource(node.rightRule);
    const bool anchored = valid && input.sampleTimeKnown && source;
    const uint32_t target = decision.evaluatedAt - input.ageMs - uint32_t(node.upper) * 60000U;
    founderHistory::HistoricalReading reading;
    if (anchored) reading = founderHistory::pastReading(source, quantityName(rule.signal), target);
    else reading.reason = "left_unavailable";
    if (trace && !trace->evidenceOwner.isNull()) {
      auto items = trace->evidenceOwner["historical_operands"].as<JsonArray>();
      if (items.isNull()) items = trace->evidenceOwner["historical_operands"].to<JsonArray>();
      auto item = items.add<JsonObject>();
      item["node"] = index;
      item["source"] = source;
      item["signal"] = quantityName(rule.signal);
      item["lookback_minutes"] = unsigned(node.upper);
      item["reason"] = reading.reason;
      if (anchored) item["target_uptime_ms"] = target;
      if (reading.hasCapture) item["capture_uptime_ms"] = reading.captureUptime;
      if (reading.sampleAge != UINT32_MAX) item["sampled_at_ms"] = reading.captureUptime - reading.sampleAge;
      if (reading.available) item["value"] = reading.value;
    }
    if (!reading.available) return Result::Unknown;
    right += reading.value;
  }
  double value = input.value;
  if (node.medianSamples) {
    const auto& rule = config.rules[node.rule];
    const auto source = selectedSource(node.rule);
    founderHistory::HistoricalReading median;
    if (valid && input.sampleTimeKnown)
      median = founderHistory::measuredMedian(source, quantityName(rule.signal), decision.evaluatedAt, node.medianSamples);
    else median.reason = "left_unavailable";
    if (trace && !trace->evidenceOwner.isNull()) {
      auto items = trace->evidenceOwner["medians"].as<JsonArray>();
      if (items.isNull()) items = trace->evidenceOwner["medians"].to<JsonArray>();
      auto item = items.add<JsonObject>();
      item["node"] = index;
      item["source"] = source;
      item["signal"] = quantityName(rule.signal);
      item["samples_required"] = node.medianSamples;
      item["reason"] = median.reason;
      if (valid) item["raw_value"] = input.value;
      if (median.available) item["value"] = median.value;
    }
    if (!median.available) return Result::Unknown;
    value = median.value;
  }
  if (!valid) return Result::Unknown;

  if (node.op == Op::AboveTarget) return truth(value > config.rules[node.rule].target);
  if (node.op == Op::BelowTarget) return truth(value < config.rules[node.rule].target);
  if (node.op == Op::Within || node.op == Op::Outside) {
    const bool inside = value >= node.value - comparisonTolerance(value, node.value) &&
                        value <= node.upper + comparisonTolerance(value, node.upper);
    return truth(inside == (node.op == Op::Within));
  }

  if (node.rightTarget) {
    const auto& rule = config.rules[node.rightRule];
    right += rule.target;
    if (trace && !trace->evidenceOwner.isNull()) {
      auto items = trace->evidenceOwner["target_operands"].as<JsonArray>();
      if (items.isNull()) items = trace->evidenceOwner["target_operands"].to<JsonArray>();
      auto item = items.add<JsonObject>();
      item["node"] = index;
      item["right_target_rule"] = node.rightRule;
      item["signal"] = quantityName(rule.signal);
      item["target"] = rule.target;
      item["offset"] = node.value;
      item["comparison_value"] = right;
    }
  } else if (!historical && node.rightRule < MaxRules) {
    const auto other = decision.rules[node.rightRule].input;
    if (!input.sampleTimeKnown || !other.sampleTimeKnown || quality(other) != grovaSignal::Quality::Valid) return Result::Unknown;
    const uint32_t skew = input.ageMs > other.ageMs ? input.ageMs - other.ageMs : other.ageMs - input.ageMs;
    if (skew > founderVirtualClimate::MaxInputSkewMs) return Result::Unknown;
    right += other.value;
  }
  const double delta = value - right, epsilon = comparisonTolerance(value, right);
  switch (node.op) {
    case Op::Gt: return truth(delta > epsilon);
    case Op::Ge: return truth(delta >= -epsilon);
    case Op::Lt: return truth(delta < -epsilon);
    case Op::Le: return truth(delta <= epsilon);
    case Op::Eq: return truth(fabs(delta) <= epsilon);
    case Op::Ne: return truth(fabs(delta) > epsilon);
    default: return Result::Unknown;
  }
}

Result evaluateNode(const Condition& condition, unsigned index, const Config& config,
                    const Decision& decision, ConditionTime local, ConditionTrace* trace) {
  const auto result = evaluateNodeValue(condition, index, config, decision, local, trace);
  if (trace) trace->results[index] = result;
  return result;
}
}  // namespace

bool parseCondition(JsonObjectConst expression, const Config& config, Condition& condition) {
  condition = {};
  if (parseConditionNode(expression, config, condition, 1)) return true;
  condition = {};
  return false;
}

void appendCondition(JsonObject expression, const Condition& condition) {
  if (condition.count) appendConditionNode(expression, condition, 0);
}

ConditionResult evaluateCondition(const Condition& condition, const Config& config,
                                  const Decision& decision, ConditionTime local, ConditionTrace* trace) {
  return condition.count ? evaluateNode(condition, 0, config, decision, local, trace) : ConditionResult::Unknown;
}

ConditionTime conditionTimeAt(uint32_t epoch) {
  const auto calendar = founderClock::calendarAt(epoch);
  if (!calendar.epoch) return {};
  return {int(calendar.minute), calendar.weekday, calendar.date};
}

const char* conditionLabel(ConditionResult result) {
  switch (result) {
    case ConditionResult::True: return "TRUE";
    case ConditionResult::False: return "FALSE";
    default: return "UNKNOWN";
  }
}

void appendCalendarPreview(JsonObject parent, const Condition& condition, const Config& config,
                           const Decision& decision, uint32_t epoch, ConditionResult current) {
  if (!epoch || epoch > UINT32_MAX - 86400 || condition.count > Condition::MaxNodes ||
      !conditionRequiresCalendar(condition)) return;
  const uint32_t base = epoch - epoch % 60;
  const auto local = conditionTimeAt(epoch);
  if (local.minute < 0) return;
  const auto jump = founderClock::nextOffsetTransition(epoch, founderClock::calendarAt);
  unsigned next = 1441;
  ConditionResult nextResult = current;
  auto consider = [&](unsigned delta) {
    if (!delta || delta >= next) return;
    const auto value = evaluateCondition(condition, config, decision, conditionTimeAt(base + delta * 60));
    if (value != current) {
      next = delta;
      nextResult = value;
    }
  };
  auto boundary = [&](int minute) {
    // Each constant-offset segment contains at most one occurrence of this local minute.
    unsigned delta = (minute - local.minute + 1440) % 1440;
    if (!delta) delta = 1440;
    if (delta < jump.delta) consider(delta);
    if (jump.delta <= 1440) {
      delta = (minute - local.minute - jump.shift + 2880) % 1440;
      if (delta < jump.delta) delta += 1440;
      if (delta <= 1440) consider(delta);
    }
  };
  if (jump.delta <= 1440) consider(jump.delta);
  boundary(0);
  for (unsigned i = 0; i < condition.count; ++i) {
    const auto& node = condition.nodes[i];
    if (node.op == ConditionOp::TimeWindow) {
      boundary(int(node.value));
      boundary(int(node.upper));
    }
  }
  auto preview = parent["calendar_preview"].to<JsonObject>();
  preview["inputs"] = "fixed";
  preview["until_epoch_s"] = epoch + 86400;
  if (next <= 1440) {
    preview["next_epoch_s"] = base + next * 60;
    preview["result"] = conditionLabel(nextResult);
  } else {
    preview["next_epoch_s"] = nullptr;
  }
}

void applyConfiguredCondition(const Config& config, Decision& decision, ConditionTime local, ConditionTrace* trace) {
  if (!config.condition.count) return;
  decision.conditionEvaluated = true;
  decision.conditionResult = evaluateCondition(config.condition, config, decision, local, trace);
  if (config.demandPolicy == DemandPolicy::Branches) {
    // All sources must be fresh even if an OR already has a true operand.
    if (decision.missingMask) return;
    const bool yes = decision.conditionResult == ConditionResult::True;
    const bool no = decision.conditionResult == ConditionResult::False;
    decision.percent = yes ? config.thenPercent : no ? config.elsePercent : 0;
    decision.reason = yes ? "BRANCH_THEN" : no ? "BRANCH_ELSE" : "CONDITION_UNKNOWN";
    return;
  }
  if (decision.conditionResult == ConditionResult::True || decision.missingMask ||
      (decision.winner >= 0 && decision.rules[decision.winner].action >= 0)) return;
  decision.percent = 0;
  decision.winner = -1;
  decision.reason = decision.conditionResult == ConditionResult::False ? "CONDITION_FALSE" : "CONDITION_UNKNOWN";
}

const char* previewCondition(JsonObjectConst expression, const Config& config, const Decision& decision) {
  Condition condition;
  return parseCondition(expression, config, condition)
      ? conditionLabel(evaluateCondition(condition, config, decision)) : nullptr;
}

founderDevices::SignalSample readSample(unsigned id, const char* source, uint32_t now) {
  if (founderVirtualSensors::isNamedSource(source)) {
    return isVirtualQuantity(id) ? founderVirtualSensors::readSample(source, virtualQuantity(id), now)
                                 : founderDevices::SignalSample{};
  }
  if (id == AirVpdSignal) {
    const auto climate = founderDevices::readClimate(source, now);
    founderDevices::SignalSample sample;
    sample.value = climate.values.vpdKpa;
    sample.sampledAtMs = climate.sampledAtMs;
    sample.ageMs = climate.ageMs;
    sample.quality = climate.quality;
    return sample;
  }
  return isPhysicalQuantity(id) ? founderDevices::readInstance({source, physicalSignalId(id)}, now)
                                : founderDevices::SignalSample{};
}
Reading ReadingAt::operator()(unsigned id, const char* source) const {
  const auto sample = readSample(id, source, now);
  return {sample.value, sample.quality == grovaSignal::Quality::Valid, sample.ageMs, sample.sampleTimeKnown};
}
}  // namespace founderAutomation
