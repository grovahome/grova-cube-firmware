#pragma once

#include <algorithm>
#include <cmath>

namespace founderAutomation {
// Offline policy for measured-history replay. It has no actuator binding.
struct PidParameters {
  double kp, ki, kd, filterSeconds;
  double minimum, maximum, rate;
  bool lower;

  bool valid() const {
    return kp >= 0 && kp <= 10000 && ki >= 0 && ki <= 10000 && kd >= 0 && kd <= 10000 &&
           (kp > 0 || ki > 0) && filterSeconds >= 0 && filterSeconds <= 600 &&
           minimum >= 0 && minimum < maximum && maximum <= 100 && rate > 0 && rate <= 100;
  }
};

struct PidResult {
  bool available, tracked, limited;
  double percent;
};

class PidPreview {
 public:
  explicit PidPreview(const PidParameters& parameters) : p(parameters) {}
  void reset() { initialized = automatic = false; }

  PidResult step(double measurement, double target, double seconds, double tracking, bool enable = true) {
    if (!p.valid() || !(fabs(measurement) <= 1e6 && fabs(target) <= 1e6) ||
        !(seconds >= 0.001 && seconds <= 45) || !(tracking >= p.minimum && tracking <= p.maximum)) {
      reset();
      return {};
    }
    const double sign = p.lower ? -1 : 1;
    const double error = sign * (target - measurement);
    if (!initialized || !enable || !automatic) {
      // Follow the manual value. On the first automatic step retain the
      // last manual output and rebase for the new error without a jump.
      if (!initialized || !enable) output = tracking;
      initialized = true;
      automatic = enable;
      previous = measurement;
      derivative = 0;
      integral = output - p.kp * error;
      return {true, true, false, output};
    }
    const double slope = sign * (previous - measurement) / seconds;
    previous = measurement;
    derivative += seconds / (p.filterSeconds + seconds) * (slope - derivative);
    const double low = std::max(p.minimum, output - p.rate * seconds);
    const double high = std::min(p.maximum, output + p.rate * seconds);
    const double base = p.kp * error + integral + p.kd * derivative;
    const double increment = p.ki * error * seconds;
    // Integrate only as far as the reachable output allows. Always allow
    // integration back towards the range after a change in error sign.
    const double allowed = increment > 0 ? std::min(increment, std::max(0.0, high - base))
                                         : std::max(increment, std::min(0.0, low - base));
    integral += allowed;
    const double demand = base + allowed;
    output = std::min(high, std::max(low, demand));
    return {true, false, allowed != increment || output != demand, output};
  }

 private:
  const PidParameters p;
  bool initialized = false, automatic = false;
  double previous = 0, derivative = 0, integral = 0, output = 0;
};
}  // namespace founderAutomation
