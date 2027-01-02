#pragma once

#include <stdint.h>

#include "modules/fan_control.h"

struct FanDeviceStatus {
  int requestedPercent = 0;
  int appliedPercent = 0;
  int rpm = 0;
  bool starting = false;
  bool stalled = false;
  bool faultLatched = false;
};

class FanDevice {
 public:
  FanDevice(int fan, const FanDeviceConfig& config);
  void begin();
  void requestPercent(int percent);
  void forceOff();
  void acknowledgeFault();
  void update();
  FanDeviceStatus getStatus() const;

 private:
  int fan_;
  const FanDeviceConfig& config_;
  int requestedPercent_ = 0;
  int appliedPwm_ = 0;
  bool faultLatched_ = false;
  bool checkingSpin_ = false;
#if defined(GROVA_FOUNDER_APP)
  bool spinDelayElapsed_ = false;
#endif
  bool boostActive_ = false;
  uint32_t spinDemandSince_ = 0;
  uint32_t boostStarted_ = 0;
  uint32_t lastRampUpdate_ = 0;
};
