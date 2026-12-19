#pragma once

#include <ArduinoJson.h>
#include <cmath>
#include <cstring>
#include "history_policy.h"

namespace founderHistory {

// Compile once per preview into postorder. Each retained sample then visits each node once.
class Recipe {
 public:
  using Lookup = const Series* (*)(const char* source, const char* signal, const char*& unit);

  bool compile(JsonObjectConst document, Lookup lookup) {
    if (document.size() != 3 || !document["schema"].is<unsigned>() ||
        (document["schema"] < 1 || document["schema"] > 3))
      return false;
    schema_ = document["schema"].as<unsigned>();
    auto definitions = document["definitions"].as<JsonObjectConst>();
    if (!definitions.size() || definitions.size() > MaxDefinitions) return false;
    for (auto member : definitions) {
      const auto key = member.key();
      if (!identifier(key)) return false;
      auto& definition = definitions_[definitionsCount_++];
      definition.name = key.c_str();
      definition.expression = member.value().as<JsonObjectConst>();
    }
    lookup_ = lookup;
    for (unsigned i = 0; i < definitionsCount_; ++i) if (resolve(definitions_[i], 1) < 0) return false;
    auto selected = find(text(document["result"]));
    if (!selected) return false;
    result_ = selected->slot;
    return true;
  }

  const char* unit() const { return nodes_[result_].unit; }

  const char* sample(const Recorder& history, unsigned index, double& result) const {
    double values[MaxNodes];
    const unsigned position = history.position(index);
    for (unsigned i = 0; i < count_; ++i) {
      const auto& node = nodes_[i];
      if (node.op == Op::Series) values[i] = node.series->values[position];
      else if (node.op == Op::Trailing)
        values[i] = history.trailingStatistic(*node.series, node.width, index + 1, node.statistic);
      else if (node.op == Op::Constant) values[i] = node.constant;
      else if (node.op == Op::Reference) values[i] = values[node.left];
      else {
        double a = values[node.left], b = values[node.right];
        if (!std::isfinite(a) || !std::isfinite(b)) { values[i] = NAN; continue; }
        switch (node.op) {
          case Op::Min: values[i] = fmin(a, b); break;
          case Op::Max: values[i] = fmax(a, b); break;
          case Op::Mean: values[i] = (a + b) / 2; break;
          case Op::Difference: values[i] = a - b; break;
          case Op::Ratio:
            if (!b) return "DIVISION_BY_ZERO";
            values[i] = a / b;
            break;
          case Op::Scale: values[i] = a * b; break;
          default: return "INVALID_RECIPE";
        }
        if (!(fabs(values[i]) <= MaxValue)) return "NUMERIC_RANGE";
      }
    }
    result = values[result_];
    return nullptr;
  }

 private:
  static constexpr unsigned MaxNodes = 32, MaxDefinitions = 8, MaxDepth = 8;
  static constexpr double MaxValue = 3.4028235e38;
  static_assert(MaxNodes <= INT8_MAX && MaxDepth < UINT8_MAX, "Recipe indices and subtree heights must fit");
  enum class Op : uint8_t { Constant, Series, Trailing, Reference, Min, Max, Mean, Difference, Ratio, Scale, Invalid };
  struct Node {
    double constant = 0;
    const char* unit = nullptr;
    const Series* series = nullptr;
    int8_t left = -1, right = -1;
    uint8_t height = 1;
    uint8_t width = 0;
    Op op = Op::Invalid;
    TrailingStatistic statistic = TrailingStatistic::Median;
  };
  struct Definition {
    const char* name = nullptr;
    JsonObjectConst expression;
    int slot = -1;
    bool visiting = false;
  };
  Node nodes_[MaxNodes];
  Definition definitions_[MaxDefinitions];
  unsigned count_ = 0, definitionsCount_ = 0;
  int result_ = -1;
  Lookup lookup_ = nullptr;
  unsigned schema_ = 0;

  static const char* text(JsonVariantConst value) {
    auto s = value.as<JsonString>();
    return s.size() && !memchr(s.c_str(), 0, s.size()) ? s.c_str() : nullptr;
  }
  static bool identifier(JsonString key) {
    if (!key.size() || key.size() > 32) return false;
    for (unsigned i = 0; i < key.size(); ++i) {
      const char c = key.c_str()[i];
      if (!(c >= 'a' && c <= 'z') && !(i && (c == '_' || (c >= '0' && c <= '9')))) return false;
    }
    return true;
  }
  static bool supported(const char* unit) {
    if (unit) for (const char* item : {"C","K","%","pp","lx","ppm","hPa","kPa","g/m³","g/kg","1"})
      if (!strcmp(unit, item)) return true;
    return false;
  }
  static Op operation(const char* name) {
    if (!name) return Op::Invalid;
    if (!strcmp(name, "min")) return Op::Min;
    if (!strcmp(name, "max")) return Op::Max;
    if (!strcmp(name, "mean")) return Op::Mean;
    if (!strcmp(name, "difference")) return Op::Difference;
    if (!strcmp(name, "ratio")) return Op::Ratio;
    if (!strcmp(name, "scale")) return Op::Scale;
    return Op::Invalid;
  }
  Definition* find(const char* name) {
    if (name) for (unsigned i = 0; i < definitionsCount_; ++i)
      if (!strcmp(name, definitions_[i].name)) return &definitions_[i];
    return nullptr;
  }
  int resolve(Definition& definition, unsigned depth) {
    if (depth > MaxDepth || definition.visiting) return -1;
    if (definition.slot >= 0) return definition.slot;
    definition.visiting = true;
    definition.slot = visit(definition.expression, depth);
    definition.visiting = false;
    return definition.slot;
  }
  int visit(JsonObjectConst expression, unsigned depth) {
    if (depth > MaxDepth || count_ >= MaxNodes) return -1;
    Node node;
    if (expression.size() == 1 && expression["ref"].is<const char*>()) {
      auto target = find(text(expression["ref"]));
      if (!target || (node.left = resolve(*target, depth + 1)) < 0) return -1;
      node.op = Op::Reference;
      node.height += nodes_[node.left].height;
      node.unit = nodes_[node.left].unit;
    } else if (expression["source"].is<const char*>()) {
      const char* source = text(expression["source"]), *signal = text(expression["signal"]);
      if (!source || !signal) return -1;
      node.series = lookup_(source, signal, node.unit);
      if (!node.series || !supported(node.unit)) return -1;
      node.op = Op::Series;
      if (expression.size() != 2) {
        if (schema_ < 2 || expression.size() != 3) return -1;
        struct WindowField {
          const char* name;
          unsigned firstSchema;
          TrailingStatistic statistic;
        };
        static constexpr WindowField fields[] = {
          {"median_samples", 2, TrailingStatistic::Median}, {"min_samples", 3, TrailingStatistic::Minimum},
          {"max_samples", 3, TrailingStatistic::Maximum}, {"mean_samples", 3, TrailingStatistic::Mean},
          {"stddev_samples", 3, TrailingStatistic::StandardDeviation}
        };
        for (const auto& field : fields) {
          const auto width = expression[field.name];
          if (schema_ >= field.firstSchema && width.is<unsigned>() && (width == 3 || width == 5)) {
            node.width = width.as<unsigned>();
            node.statistic = field.statistic;
            break;
          }
        }
        if (!node.width) return -1;
        if (node.statistic == TrailingStatistic::StandardDeviation && !strcmp(node.unit, "C")) node.unit = "K";
        node.op = Op::Trailing;
      }
    } else if (expression.size() == 2 && expression["value"].is<double>()) {
      node.constant = expression["value"].as<double>();
      node.unit = text(expression["unit"]);
      if (!(fabs(node.constant) <= MaxValue) || !supported(node.unit)) return -1;
      node.op = Op::Constant;
    } else {
      auto args = expression["args"].as<JsonArrayConst>();
      node.op = operation(text(expression["op"]));
      if (expression.size() != 2 || args.size() != 2 || node.op == Op::Invalid) return -1;
      node.left = visit(args[0].as<JsonObjectConst>(), depth + 1);
      if (node.left < 0) return -1;
      node.right = visit(args[1].as<JsonObjectConst>(), depth + 1);
      if (node.right < 0) return -1;
      const auto& left = nodes_[node.left];
      const auto& right = nodes_[node.right];
      node.height += left.height > right.height ? left.height : right.height;
      node.unit = left.unit;
      bool celsius = !strcmp(left.unit, "C");
      if (node.op == Op::Scale) {
        if (celsius || strcmp(right.unit, "1")) return -1;
      } else if (strcmp(left.unit, right.unit)) return -1;
      else if (node.op == Op::Ratio) {
        if (celsius) return -1;
        node.unit = "1";
      } else if (node.op == Op::Difference && celsius) node.unit = "K";
    }
    if (count_ >= MaxNodes || depth + node.height - 1 > MaxDepth) return -1;
    nodes_[count_] = node;
    return int(count_++);
  }
};
}  // namespace founderHistory
