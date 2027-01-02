#pragma once

#include "controller/i2c_bus.h"
#include "controller/sensor_profiles.h"

namespace founderProfiles {
// Advance exactly one bus scope per turn. Run only on alternate turns, so
// discovery cannot monopolise the bus or suspend the normal sensor service.
class Probe {
 public:
  bool poll() {
    auto& data = registry();
    auto& job = data.job;
    const uint32_t now = millis();
    job.expire(now);
    if (job.state != State::Busy) {
      active_ = false;
      return false;
    }
    if (!active_ || id_ != job.id || started_ != job.started) {
      active_ = true;
      id_ = job.id;
      started_ = job.started;
      lane_ = -1;
      address_ = job.scan ? 8 : job.target.profile.address;
      if (!job.scan) sensor_.configure(job.target.profile);
    }
    if (yield_) {
      yield_ = false;
      return false;
    }
    yield_ = true;
    if (!data.ready || !founderBus::hasMux()) job.state = State::Error;
    else if (job.scan) scan(data);
    else if (sensor_.waiting(now)) return false;
    else test(job);
    if (job.state != State::Busy) active_ = false;
    return true;
  }

 private:
  bool active_ = false, yield_ = false;
  uint32_t id_ = 0, started_ = 0;
  int lane_ = -1;
  uint8_t address_ = 8;
  Sensor sensor_;

  static bool available(uint8_t address) {
    if (!founderDevices::catalog::sensorAddress(address)) return false;
    for (const auto& candidate : founderDevices::catalog::Candidates)
      if (candidate.address == address) return false;
    return true;
  }

  void scan(Registry& data) {
    auto& job = data.job;
    while (address_ <= 119 && !available(address_)) ++address_;
    if (address_ > 119) {
      job.state = State::Done;
      return;
    }
    // A response on the unselected bus masks the same address on all ports.
    founderBus::Scope bus(lane_);
    using founderBus::ProbeResult;
    const auto reply = bus ? founderBus::probeAddress(address_) : ProbeResult::Failed;
    if (reply == ProbeResult::Failed) {
      job.state = State::Error;
      return;
    }
    if (reply == ProbeResult::Present) {
      if (lane_ < 0) {
        ++address_;
        return;
      }
      const auto conflict = probeModuleConflict(address_);
      if (conflict == ProbeResult::Failed) {
        job.state = State::Error;
        return;
      }
      if (conflict == ProbeResult::Absent && !data.table.used(lane_, address_)) {
        if (job.count == Job::Limit) {
          job.truncated = true;
          job.state = State::Done;
          return;
        }
        job.found[job.count++] = {uint8_t(lane_), address_};
      }
    }
    if (++lane_ == founderDevices::catalog::ChannelCount) {
      lane_ = -1;
      ++address_;
    }
  }

  void test(Job& job) {
    founderBus::Scope bus(lane_);
    if (!bus) {
      job.state = State::Error;
      return;
    }
    if (lane_ < 0) {
      if (founderBus::probeAddress(address_) != founderBus::ProbeResult::Absent) job.state = State::Error;
      else lane_ = job.target.channel;
      return;
    }
    float value = NAN;
    uint32_t sampled = 0;
    using Progress = founderDevices::SingleSensor::Progress;
    const auto result = sensor_.step(millis(), value, sampled);
    if (result == Progress::Ready || result == Progress::Waiting) return;
    if (result != Progress::Sample || !isfinite(value)) {
      job.state = State::Error;
      return;
    }
    job.state = State::Done;
    job.value = value;
  }
};
}  // namespace founderProfiles
