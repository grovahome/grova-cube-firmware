#include <Arduino.h>
#include "config.h"
#include "modules/climate.h"
#include "modules/fan.h"
#include "modules/fan_arbiter.h"
#include "modules/fan_control.h"
#include "modules/fan_demand.h"
#include "modules/fan_device.h"
#include "modules/fan_hw_driver.h"
#include "modules/fan_interval.h"
#include "modules/fan_policy.h"
#include "modules/rest_mode.h"
#include "modules/sensors.h"

struct FanChannelControl {
  int manualPercent = 0;
  FanDemand automaticDemand;
  FanOperatingMode mode = FAN_MODE_AUTOMATIC;
  FanDemandState demandState;
  FanDecisionPriority decisionPriority = FAN_PRIORITY_IDLE;
  const char* reason = "START";
};

static FanChannelControl fanControls[FAN_CHANNEL_COUNT];
static FanDevice fanDevices[FAN_CHANNEL_COUNT] = {
  FanDevice(1, fanControl_getDeviceConfig(1)),
  FanDevice(2, fanControl_getDeviceConfig(2))
};
static FanArbiter fanArbiters[FAN_CHANNEL_COUNT] = {
  FanArbiter(fanControl_getDeviceConfig(1), fanControl_getAutomationConfig(1)),
  FanArbiter(fanControl_getDeviceConfig(2), fanControl_getAutomationConfig(2))
};
static unsigned long lastFanLog = 0;
static const char* fanReasonName = "START";
#if defined(GROVA_FOUNDER_APP)
static int testFan = 0;
#endif

static int indexFor(int fan) {
  return fan >= 1 && fan <= FAN_CHANNEL_COUNT ? fan - 1 : 0;
}

static FanChannelControl& controlFor(int fan) {
  return fanControls[indexFor(fan)];
}
static FanDevice& deviceFor(int fan) {
  return fanDevices[indexFor(fan)];
}
static FanArbiter& arbiterFor(int fan) {
  return fanArbiters[indexFor(fan)];
}

static void resetControl(FanChannelControl& control, int fan) {
  const FanAutomationConfig& config = fanControl_getAutomationConfig(fan);
  control.manualPercent = config.manualPercent;
  control.automaticDemand = FanDemand{};
  control.mode = config.defaultMode;
  control.demandState = FanDemandState{};
  control.decisionPriority = FAN_PRIORITY_IDLE;
  control.reason = fanControl_modeName(control.mode);
  arbiterFor(fan).reset();
}

void fan_preinit() {
  fanHw_preinit();
  for (int fan = 1; fan <= FAN_CHANNEL_COUNT; fan++) {
    resetControl(controlFor(fan), fan);
  }
}

void fan_begin() {
  fanPolicy_begin();
  fanHw_begin();
  fanInterval_begin();
  for (int fan = 1; fan <= FAN_CHANNEL_COUNT; fan++) {
    resetControl(controlFor(fan), fan);
    deviceFor(fan).begin();
  }
}

bool fan_applyPolicyConfig(int fan) {
  if (!fanHw_isEnabled(fan)) return false;
  FanChannelControl& control = controlFor(fan);
  FanDevice& device = deviceFor(fan);
  device.acknowledgeFault();
  device.forceOff();
  resetControl(control, fan);
  fanInterval_resetRuntime(fan);
  return true;
}

int getFanPercent() { return deviceFor(1).getStatus().appliedPercent; }
int getFanTargetPercent() { return deviceFor(1).getStatus().requestedPercent; }
int getFanRPM() { return deviceFor(1).getStatus().rpm; }
int getFan2RPM() { return deviceFor(2).getStatus().rpm; }
int getFan2Percent() { return deviceFor(2).getStatus().appliedPercent; }
int getFan2TargetPercent() { return deviceFor(2).getStatus().requestedPercent; }

int fan_getTemperatureDemandPercent(int fan) {
  return fanHw_isEnabled(fan)
    ? controlFor(fan).automaticDemand.temperaturePercent
    : 0;
}

int fan_getHumidityDemandPercent(int fan) {
  return fanHw_isEnabled(fan)
    ? controlFor(fan).automaticDemand.humidityPercent
    : 0;
}

int fan_getIntervalDemandPercent(int fan) {
  return fanHw_isEnabled(fan)
    ? controlFor(fan).automaticDemand.intervalPercent
    : 0;
}

int fan_getScheduleDemandPercent(int fan) {
  return fanHw_isEnabled(fan)
    ? controlFor(fan).automaticDemand.schedulePercent
    : 0;
}

int fan_getRuleDemandCount(int fan) {
  return fanHw_isEnabled(fan) ? controlFor(fan).automaticDemand.ruleCount : 0;
}

int fan_getRuleDemandPercent(int fan, int ruleIndex) {
  if (!fanHw_isEnabled(fan)) return 0;
  const FanDemand& demand = controlFor(fan).automaticDemand;
  if (ruleIndex < 0 || ruleIndex >= demand.ruleCount) return 0;
  return demand.rules[ruleIndex].percent;
}

const char* fan_getRuleDemandId(int fan, int ruleIndex) {
  if (!fanHw_isEnabled(fan)) return "NONE";
  const FanDemand& demand = controlFor(fan).automaticDemand;
  if (ruleIndex < 0 || ruleIndex >= demand.ruleCount) return "NONE";
  return demand.rules[ruleIndex].ruleId;
}

const char* fan_getWinningRuleId(int fan) {
  if (!fanHw_isEnabled(fan)) return "NONE";
  const FanDemand& demand = controlFor(fan).automaticDemand;
  if (strcmp(demand.winningProducer, "CURVE") != 0) return "NONE";
  if (demand.winningRuleIndex < 0 || demand.winningRuleIndex >= demand.ruleCount) {
    return "NONE";
  }
  return demand.rules[demand.winningRuleIndex].ruleId;
}

const char* fan_getWinningProducerName(int fan) {
  return fanHw_isEnabled(fan)
    ? controlFor(fan).automaticDemand.winningProducer
    : "NONE";
}

const char* fan_getDecisionPriorityName(int fan) {
  return fanHw_isEnabled(fan)
    ? fanArbiter_priorityName(controlFor(fan).decisionPriority)
    : "DISABLED";
}

bool fan_isEnabled(int fan) { return fanHw_isEnabled(fan); }

bool fan_isManual(int fan) {
  return fanHw_isEnabled(fan) && controlFor(fan).mode == FAN_MODE_MANUAL;
}

int fan_getManualPercent(int fan) {
  return fanHw_isEnabled(fan) ? controlFor(fan).manualPercent : 0;
}

bool fan_setAuto(int fan, bool persist) {
  if (fan == 0) fan = 1;
  if (!fanHw_isEnabled(fan)) return false;
  FanChannelControl& control = controlFor(fan);
  if (persist && !fanPolicy_setOperatingMode(fan, FAN_MODE_AUTOMATIC, control.manualPercent)) return false;
  FanDevice& device = deviceFor(fan);
  device.acknowledgeFault();
  device.forceOff();
  arbiterFor(fan).reset();
  control.mode = FAN_MODE_AUTOMATIC;
  control.decisionPriority = FAN_PRIORITY_IDLE;
  control.reason = "IDLE";
  return true;
}

bool fan_setDemand(int fan, int percent) {
  if (fan < 1 || fan > FAN_CHANNEL_COUNT || !fanHw_isEnabled(fan) || percent < 0 || percent > 100) {
    return false;
  }
  auto& control = controlFor(fan);
  control.mode = FAN_MODE_MANUAL;
  control.manualPercent = percent;
  return true;
}

bool fan_setManual(int fan, int percent, bool persist) {
  if (fan == 0) fan = 1;
  if (!fanHw_isEnabled(fan) || percent < 0 || percent > 100) return false;
  if (persist && percent && !fanPolicy_setOperatingMode(fan, FAN_MODE_MANUAL, percent)) return false;
  FanChannelControl& control = controlFor(fan);
  FanDevice& device = deviceFor(fan);
  device.acknowledgeFault();
  device.forceOff();
  arbiterFor(fan).reset();
  control.mode = FAN_MODE_MANUAL;
  control.manualPercent = percent;
  control.decisionPriority = FAN_PRIORITY_MANUAL;
  control.reason = "MANUAL";
  // A stop takes effect before its persistence attempt.
  return !persist || percent != 0 || fanPolicy_setOperatingMode(fan, FAN_MODE_MANUAL, 0);
}

bool fan_getTachoFault(int fan) {
  return fanHw_isEnabled(fan) && deviceFor(fan).getStatus().faultLatched;
}

bool fan_hasTachoFault() {
  return fan_getTachoFault(1) || fan_getTachoFault(2);
}

const char* fan_getTachoStatusName() {
  if (fan_getTachoFault(1)) return "F1 FAULT";
  if (fan_getTachoFault(2)) return "F2 FAULT";
  if (!fanHw_isTachoEnabled(1) && !fanHw_isTachoEnabled(2)) return "OFF";
  return "OK";
}

static bool reportRest(int fan) {
#if defined(GROVA_FOUNDER_APP)
  // A paused output test can latch a fault. Keep its stop reason visible.
  return restMode_isEnabled() && !fan_getTachoFault(fan);
#else
  (void)fan;
  return restMode_isEnabled();
#endif
}

const char* fan_getModeName(int fan) {
  if (!fanHw_isEnabled(fan)) return "OFF";
  if (reportRest(fan)) return "REST";
  if (fan_getTachoFault(fan)) return "FAULT";
  const FanChannelControl& control = controlFor(fan);
  if (control.mode == FAN_MODE_OFF) return "OFF";
  if (control.mode == FAN_MODE_MANUAL) return "MANUAL";
  return "AUTO";
}

const char* fan_getReasonName() { return fanReasonName; }

const char* fan_getReasonName(int fan) {
  if (!fanHw_isEnabled(fan)) return "OFF";
#if defined(GROVA_FOUNDER_APP)
  if (fan == testFan && fan_testing()) return "OUTPUT TEST";
#endif
  if (reportRest(fan)) return "REST OFF";
  if (fan_getTachoFault(fan)) return "STALL OFF";
  return controlFor(fan).reason;
}

static void reportPausedState(int fan) {
  auto& control = controlFor(fan);
  const bool enabled = fanHw_isEnabled(fan);
  control.reason = enabled ? "REST OFF" : "OFF";
  control.decisionPriority = enabled ? FAN_PRIORITY_REST : FAN_PRIORITY_IDLE;
#if defined(GROVA_FOUNDER_APP)
  if (fan_getTachoFault(fan)) {
    control.reason = "STALL OFF";
    control.decisionPriority = FAN_PRIORITY_DEVICE_FAULT;
  } else if (fan == testFan) {
    control.reason = "OUTPUT TEST";
    control.decisionPriority = FAN_PRIORITY_MANUAL;
  }
  if (fan == 1) fanReasonName = control.reason;
#endif
}

#if defined(GROVA_FOUNDER_APP)
bool fan_startTest(int fan, int percent) {
  if (testFan || !fanPolicy_channelReady(fan) || !restMode_isEnabled() || !fanHw_isEnabled(fan) || fan_getTachoFault(fan) ||
      percent <= 0 || percent > 100) {
    return false;
  }
  testFan = fan;
  deviceFor(fan).requestPercent(percent);
  reportPausedState(fan);
  return true;
}

bool fan_testing() {
  return testFan && !fan_getTachoFault(testFan);
}

bool fan_setTestLevel(int percent) {
  if (!fan_testing() || !restMode_isEnabled() || percent <= 0 || percent > 100) {
    return false;
  }
  deviceFor(testFan).requestPercent(percent);
  return true;
}

void fan_stopTest() {
  if (testFan) {
    const int fan = testFan;
    deviceFor(fan).forceOff();
    testFan = 0;
    reportPausedState(fan);
  }
}
#endif

void fan_forceOff() {
#if defined(GROVA_FOUNDER_APP)
  fan_stopTest();
#endif
  fanReasonName = "REST OFF";
  for (int fan = 1; fan <= FAN_CHANNEL_COUNT; fan++) {
    reportPausedState(fan);
    arbiterFor(fan).reset();
    deviceFor(fan).forceOff();
  }
}

static FanArbiterResult evaluateFanDecision(
  int fan,
  FanChannelControl& control,
  const FanDemand& demand,
  bool sensorFault
) {
  FanArbiterInput input;
  input.mode = control.mode;
  input.manualPercent = control.manualPercent;
  input.restMode = restMode_isEnabled();
  input.sensorFault = sensorFault;
  input.deviceFault = fan_getTachoFault(fan);
  input.automaticDemand = demand;
  return arbiterFor(fan).evaluate(input);
}

void fan_loop() {
#if defined(GROVA_FOUNDER_APP)
  if (testFan && (!restMode_isEnabled() || fan_getTachoFault(testFan))) {
    fan_stopTest();
  }
#endif
  const bool sensorFault = sensors_hasFault();
  for (int fan = 1; fan <= FAN_CHANNEL_COUNT; fan++) {
    FanChannelControl& control = controlFor(fan);
    FanDevice& device = deviceFor(fan);
#if defined(GROVA_FOUNDER_APP)
    if (fan == testFan) {
      device.update();
      reportPausedState(fan);
      continue;
    }
#endif
    const FanDemand demand = fanDemand_evaluate(
      fan, getTargetTemp(), getTargetHum(), control.demandState);
    const FanArbiterResult decision = evaluateFanDecision(
      fan, control, demand, sensorFault);

    control.automaticDemand = decision.automaticDemand;
    control.reason = decision.reason;
    control.decisionPriority = decision.priority;

    if (!fanPolicy_channelReady(fan) || !fanHw_isEnabled(fan) || decision.immediateStop) {
      device.forceOff();
    } else {
      device.requestPercent(decision.requestedPercent);
    }
    device.update();
    if (fan_getTachoFault(fan)) {
      control.reason = "STALL OFF";
#if defined(GROVA_FOUNDER_APP)
      control.decisionPriority = FAN_PRIORITY_DEVICE_FAULT;
#endif
    }
  }
  fanReasonName = controlFor(1).reason;

  if (millis() - lastFanLog >= FAN_LOG_INTERVAL_MS) {
    lastFanLog = millis();
    Serial.print("Fan | F1 ");
    Serial.print(getFanPercent());
    Serial.print("/");
    Serial.print(getFanTargetPercent());
    Serial.print("% | F2 ");
    Serial.print(getFan2Percent());
    Serial.print("/");
    Serial.print(getFan2TargetPercent());
    Serial.print("% | rpm ");
    Serial.print(getFanRPM());
    Serial.print("/");
    Serial.print(getFan2RPM());
    Serial.print(" | tach ");
    Serial.println(fan_getTachoStatusName());
  }
}
