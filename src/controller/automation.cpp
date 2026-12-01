#include "controller/automation.h"

#include "controller/devices.h"
#include "controller/virtual_climate.h"
#include "controller/virtual_sensors.h"
#include "modules/signal_registry.h"
namespace founderAutomation {
static_assert(SIGNAL_COUNT == PhysicalSignalCount, "Physical sensor IDs must match");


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
             : signalRegistry_name(static_cast<SignalId>(signal));
}

const char* quantityUnit(unsigned signal) {
  return isVirtualQuantity(signal)
             ? founderVirtualSensors::quantityInfo(virtualQuantity(signal)).unit
             : signalRegistry_unit(static_cast<SignalId>(signal));
}
bool knowsNamedSignal(unsigned signal, const char* source) {
  return isVirtualQuantity(signal) && founderVirtualSensors::knowsSignal(source, virtualQuantity(signal));
}
static bool number(JsonVariantConst v) {
  return v.is<float>() && isfinite(v.as<float>());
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
    SignalId physical;
    if (signalRegistry_idFromName(quantity, physical)) {
      if (named) return fail();
      r.signal = physical;
    } else {
      unsigned signal = AirVpdSignal;
      while (isVirtualQuantity(signal) && strcmp(quantity, quantityName(signal))) {
        ++signal;
      }
      if (!allowClimateSignals || !isVirtualQuantity(signal) || (!named && signal != AirVpdSignal)) {
        return fail();
      }
      r.signal = signal;
    }
    if (!len || len >= sizeof(r.source) || strlen(source) != len) {
      return fail();
    }
    for (size_t i = 0; i < len; ++i) {
      if (uint8_t(source[i]) < 32) {
        return fail();
      }
    }
    strcpy(r.source, source);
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
    r.belowPercent = item["below_percent"].isNull() ? -1 : item["below_percent"].as<int>();
    r.abovePercent = item["above_percent"].isNull() ? -1 : item["above_percent"].as<int>();
    if ((!r.hasMinimum && r.belowPercent >= 0) || (!r.hasMaximum && r.abovePercent >= 0)) {
      return fail();
    }
  }
  return valid(next, analog, pulse, maxRuntime) || fail();
}
void append(JsonObject row, const Config& c) {
  auto a = row["automation"].to<JsonObject>();
  a["fallback_percent"] = c.fallbackPercent;
  auto rules = a["rules"].to<JsonArray>();
  for (unsigned n = 0; n < c.count; ++n) {
    const auto& r = c.rules[n];
    auto v = rules.add<JsonObject>();
    v["source"] = r.source;
    v["signal"] = quantityName(r.signal);
    v["direction"] = r.raise ? "raise" : "lower";
    v["target"] = r.target;
    v["band"] = r.band;
    v["hysteresis"] = r.hysteresis;
    v["delay_s"] = r.delaySeconds;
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
  r["demand_percent"] = d.percent;
  r["winning_rule"] = d.winner;
  r["warning_mask"] = d.warnings;
  r["execution_block"] = block ? block : (!d.evaluated ? "WAIT_EVALUATION" : "NONE");
  const uint32_t elapsed = uint32_t(millis() - d.evaluatedAt);
  if (d.evaluated) {
    r["evaluated_age_ms"] = elapsed;
  } else {
    r["evaluated_age_ms"] = nullptr;
  }
  auto rules = r["rules"].to<JsonArray>();
  for (unsigned n = 0; n < config.count; ++n) {
    const auto& rule = config.rules[n];
    const auto& sample = d.rules[n];
    const bool live = block || !d.evaluated;
    auto input = live ? read(rule.signal, rule.source) : sample.input;
    if (!live && input.ageMs != UINT32_MAX) {
      input.ageMs =
          uint64_t(input.ageMs) + elapsed >= UINT32_MAX ? UINT32_MAX - 1 : input.ageMs + elapsed;
    }
    const auto quality = founderAutomation::quality(input);
    const bool valid = quality == grovaSignal::Quality::Valid;
    const char* inputState = grovaSignal::label(quality);
    auto item = rules.add<JsonObject>();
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
    if (applicable) {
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
                       : sample.pendingMs > elapsed ? "DELAY"
                       : d.winner == int(n)         ? "SELECTED"
                       : sample.action >= 0 || !strcmp(d.reason, "BELOW_MINIMUM") ||
                               !strcmp(d.reason, "ABOVE_MAXIMUM")
                           ? "LOWER_PRIORITY"
                       : sample.normalPercent && sample.normalPercent == d.percent ? "SAME_DEMAND"
                       : sample.normalPercent ? "LOWER_DEMAND"
                                              : "TARGET_REACHED";
  }
}
namespace {
enum class Truth { Invalid, Unknown, False, True };
enum class Comparison { Gt, Ge, Lt, Le, Eq, Ne };
Truth truth(bool value) { return value ? Truth::True : Truth::False; }
double comparisonTolerance(double left, double right) {
  return 1e-6 * fmax(1.0, fmax(fabs(left), fabs(right)));
}

Truth rangeCondition(JsonObjectConst expression, const Config& config, const Decision& decision,
                     bool within) {
  if (expression.size() != 4 || !expression["rule"].is<unsigned>() ||
      !number(expression["lower"]) || !number(expression["upper"])) return Truth::Invalid;
  const unsigned rule = expression["rule"];
  const double lower = expression["lower"].as<float>(), upper = expression["upper"].as<float>();
  if (rule >= config.count || lower > upper) return Truth::Invalid;
  const auto input = decision.rules[rule].input;
  if (quality(input) != grovaSignal::Quality::Valid) return Truth::Unknown;
  const double value = input.value;
  const bool inside = value >= lower - comparisonTolerance(value, lower) &&
                      value <= upper + comparisonTolerance(value, upper);
  return truth(inside == within);
}

Truth compareCondition(JsonObjectConst expression, const Config& config, const Decision& decision,
                       Comparison op) {
  if (!expression["rule"].is<unsigned>()) return Truth::Invalid;
  const unsigned left = expression["rule"];
  if (left >= config.count) return Truth::Invalid;
  const auto input = decision.rules[left].input;
  double rightValue;
  if (expression["right_rule"].is<unsigned>()) {
    const bool hasOffset = expression.size() == 4 && number(expression["offset"]);
    if (expression.size() != 3 && !hasOffset) return Truth::Invalid;
    const double offset = hasOffset ? expression["offset"].as<float>() : 0;
    if (fabs(offset) > 1e9) return Truth::Invalid;
    const unsigned right = expression["right_rule"];
    if (right >= config.count || config.rules[right].signal != config.rules[left].signal) {
      return Truth::Invalid;
    }
    const auto other = decision.rules[right].input;
    if (quality(other) != grovaSignal::Quality::Valid) return Truth::Unknown;
    const uint32_t skew = input.ageMs > other.ageMs ? input.ageMs - other.ageMs : other.ageMs - input.ageMs;
    if (skew > founderVirtualClimate::MaxInputSkewMs) return Truth::Unknown;
    rightValue = double(other.value) + offset;
  } else {
    if (expression.size() != 3 || !number(expression["value"])) return Truth::Invalid;
    rightValue = expression["value"].as<float>();
  }
  if (quality(input) != grovaSignal::Quality::Valid) return Truth::Unknown;
  const double delta = double(input.value) - rightValue;
  const double epsilon = comparisonTolerance(input.value, rightValue);
  switch (op) {
    case Comparison::Gt: return truth(delta > epsilon);
    case Comparison::Ge: return truth(delta >= -epsilon);
    case Comparison::Lt: return truth(delta < -epsilon);
    case Comparison::Le: return truth(delta <= epsilon);
    case Comparison::Eq: return truth(fabs(delta) <= epsilon);
    case Comparison::Ne: return truth(fabs(delta) > epsilon);
  }
  return Truth::Invalid;
}

Truth evaluateCondition(JsonObjectConst expression, const Config& config, const Decision& decision,
                        unsigned depth, unsigned& remaining) {
  if (!remaining || depth > 4 || !expression["op"].is<const char*>()) return Truth::Invalid;
  --remaining;
  const char* op = expression["op"];
  static constexpr const char* comparisons[] = {"gt", "ge", "lt", "le", "eq", "ne"};
  for (unsigned n = 0; n < sizeof(comparisons) / sizeof(comparisons[0]); ++n) {
    if (!strcmp(op, comparisons[n])) return compareCondition(expression, config, decision, Comparison(n));
  }
  const bool within = !strcmp(op, "within");
  if (within || !strcmp(op, "outside")) return rangeCondition(expression, config, decision, within);
  const bool validInput = !strcmp(op, "is_valid");
  if (validInput || !strcmp(op, "is_invalid")) {
    if (expression.size() != 2 || !expression["rule"].is<unsigned>()) return Truth::Invalid;
    const unsigned rule = expression["rule"];
    if (rule >= config.count) return Truth::Invalid;
    return truth((quality(decision.rules[rule].input) == grovaSignal::Quality::Valid) == validInput);
  }
  const bool above = !strcmp(op, "above_target");
  if (above || !strcmp(op, "below_target")) {
    if (expression.size() != 2 || !expression["rule"].is<unsigned>()) return Truth::Invalid;
    const unsigned rule = expression["rule"];
    if (rule >= config.count) return Truth::Invalid;
    const auto input = decision.rules[rule].input;
    if (quality(input) != grovaSignal::Quality::Valid) return Truth::Unknown;
    const float target = config.rules[rule].target;
    return (above ? input.value > target : input.value < target) ? Truth::True : Truth::False;
  }
  const bool all = !strcmp(op, "and"), any = !strcmp(op, "or"), negate = !strcmp(op, "not");
  const auto children = expression["args"].as<JsonArrayConst>();
  if (expression.size() != 2 || (!all && !any && !negate) ||
      (negate ? children.size() != 1 : children.size() < 2)) return Truth::Invalid;
  bool unknown = false, decisive = false;
  for (const auto child : children) {
    const auto value = evaluateCondition(child.as<JsonObjectConst>(), config, decision, depth + 1, remaining);
    if (value == Truth::Invalid) return Truth::Invalid;
    if (negate) {
      if (value == Truth::Unknown) return value;
      return value == Truth::True ? Truth::False : Truth::True;
    }
    decisive |= all ? value == Truth::False : value == Truth::True;
    unknown |= value == Truth::Unknown;
  }
  if (decisive) return all ? Truth::False : Truth::True;
  if (unknown) return Truth::Unknown;
  return all ? Truth::True : Truth::False;
}
}  // namespace

const char* previewCondition(JsonObjectConst expression, const Config& config, const Decision& decision) {
  unsigned remaining = 15;
  switch (evaluateCondition(expression, config, decision, 1, remaining)) {
    case Truth::True: return "TRUE";
    case Truth::False: return "FALSE";
    case Truth::Unknown: return "UNKNOWN";
    default: return nullptr;
  }
}

Reading read(unsigned id, const char* source) {
  if (isVirtualQuantity(id) && founderVirtualSensors::isNamedSource(source)) {
    return founderVirtualSensors::readSignal(source, virtualQuantity(id));
  }
  if (id == AirVpdSignal) {
    const auto climate = founderDevices::readClimate(source);
    return {climate.values.vpdKpa, climate.quality == grovaSignal::Quality::Valid, climate.ageMs};
  }
  return id < PhysicalSignalCount ? founderDevices::readSignal(static_cast<SignalId>(id), source) : Reading{};
}
}  // namespace founderAutomation
