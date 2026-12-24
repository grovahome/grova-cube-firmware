#include <Arduino.h>
#include "modules/fan_device.h"
#include "modules/fan_hw_driver.h"

static int percentToPwm(int percent) {
  return map(constrain(percent, 0, 100), 0, 100, 0, 255);
}

static int pwmToPercent(int pwm) {
  return (constrain(pwm, 0, 255) * 100) / 255;
}

FanDevice::FanDevice(int fan, const FanDeviceConfig& config)
  : fan_(fan), config_(config) {}

void FanDevice::begin() {
  requestedPercent_ = 0;
  appliedPwm_ = 0;
  faultLatched_ = false;
  checkingSpin_ = false;
  boostActive_ = false;
  lastRampUpdate_ = millis();
  fanHw_emergencyStop(fan_);
}

void FanDevice::requestPercent(int percent) {
  if (faultLatched_) {
    requestedPercent_ = 0;
    return;
  }

  percent = constrain(percent, 0, config_.maximumPercent);
  if (percent > 0 && requestedPercent_ == 0) {
    boostStarted_ = millis();
    boostActive_ = config_.startupBoostMs > 0;
  }
  if (percent == 0) boostActive_ = false;
  requestedPercent_ = percent;
}

void FanDevice::forceOff() {
  requestedPercent_ = 0;
  appliedPwm_ = 0;
  checkingSpin_ = false;
  boostActive_ = false;
  fanHw_emergencyStop(fan_);
}

void FanDevice::acknowledgeFault() {
  faultLatched_ = false;
  checkingSpin_ = false;
  boostActive_ = false;
}

void FanDevice::update() {
  fanHw_update();
  const uint32_t now = millis();

  if (faultLatched_) {
    forceOff();
    return;
  }

  int effectivePercent = requestedPercent_;
  if (boostActive_ && now - boostStarted_ < config_.startupBoostMs) {
    effectivePercent = max(effectivePercent, config_.startupBoostPercent);
  } else {
    boostActive_ = false;
  }

  const int targetPwm = percentToPwm(effectivePercent);
  if (now - lastRampUpdate_ >= config_.rampIntervalMs) {
    lastRampUpdate_ = now;
    if (appliedPwm_ < targetPwm) {
      appliedPwm_ = min(targetPwm, appliedPwm_ + config_.rampUpPwmStep);
    } else if (appliedPwm_ > targetPwm) {
      appliedPwm_ = max(targetPwm, appliedPwm_ - config_.rampDownPwmStep);
    }
    fanHw_writePwm(fan_, appliedPwm_);
  }

  const bool shouldSpin = fanHw_isTachoEnabled(fan_) &&
    requestedPercent_ >= config_.stall.minimumCheckPercent;
  if (!shouldSpin) {
    checkingSpin_ = false;
    return;
  }

  if (!checkingSpin_) {
    checkingSpin_ = true;
    spinDemandSince_ = now;
#if defined(GROVA_FOUNDER_APP)
    spinDelayElapsed_ = false;
#endif
    return;
  }

  const bool delayElapsed = now - spinDemandSince_ >= config_.stall.faultDelayMs;
#if defined(GROVA_FOUNDER_APP)
  // Continuous demand gets only one startup delay, even after a full millis() cycle.
  spinDelayElapsed_ = spinDelayElapsed_ || delayElapsed;
  if (!spinDelayElapsed_) return;
#else
  if (!delayElapsed) return;
#endif
  if (fanHw_getRpm(fan_) < config_.stall.minimumRpm) {
    faultLatched_ = true;
    requestedPercent_ = 0;
    appliedPwm_ = 0;
    fanHw_emergencyStop(fan_);
  }
}

FanDeviceStatus FanDevice::getStatus() const {
  FanDeviceStatus status;
  status.requestedPercent = requestedPercent_;
  status.appliedPercent = pwmToPercent(fanHw_getPwm(fan_));
  status.rpm = fanHw_getRpm(fan_);
  status.starting = boostActive_ && uint32_t(millis() - boostStarted_) < config_.startupBoostMs;
  status.stalled = faultLatched_;
  status.faultLatched = faultLatched_;
  return status;
}
