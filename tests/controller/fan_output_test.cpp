#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_timer.h>

#include <array>
#include <cassert>
#include <iostream>

#include "config.h"
#include "boards/grova_core_s3.h"
#include "controller/equipment.h"
#include "controller/output_test.h"
#include "controller/outputs.h"
#include "modules/climate.h"
#include "modules/fan.h"
#include "modules/fan_arbiter.h"
#include "modules/fan_device.h"
#include "modules/fan_hw_driver.h"
#include "modules/fan_control.h"
#include "modules/fan_policy.h"
#include "modules/rest_mode.h"
#include "modules/sensors.h"
#include "modules/time_sync.h"
#include "modules/wifi_ota.h"

static unsigned long nowMs = 1000;
static bool setupActive = false;
static int allowedPwmChannel = -1;
static std::array<int, 4> pwm{};
static std::array<int, 4> pwmPins{};
static std::array<int, 49> gpioLatch{};
static std::array<bool, 49> gpioOutput{};
static std::array<void (*)(), 49> tachoInterrupts{};

unsigned long millis() { return nowMs; }
void digitalWrite(int pin, int value) {
  assert(value == LOW);
  gpioLatch.at(pin) = value;
}
void pinMode(int pin, int mode) {
  if (mode == OUTPUT) {
    assert(gpioLatch.at(pin) == LOW);
    gpioOutput.at(pin) = true;
  }
}
void neopixelWrite(int, int, int, int) {}
double ledcSetup(int, double frequency, int) { return frequency; }
void ledcAttachPin(int pin, int channel) {
  assert(pwm.at(channel) == 0);
  pwmPins.at(channel) = pin;
}
void ledcWrite(int channel, int value) {
  assert(value == 0 || channel == allowedPwmChannel);
  pwm.at(channel) = value;
}
void attachInterrupt(int pin, void (*callback)(), int mode) {
  assert(mode == FALLING);
  tachoInterrupts.at(pin) = callback;
}

bool founderEquipment::settingsReady() { return true; }
bool wifiOTA_requiresSetup() { return false; }
bool wifiOTA_isTesting() { return false; }
bool wifiOTA_setupActive() { return setupActive; }
bool wifiOTA_directMode() { return false; }
bool sensors_hasFault() { return false; }
float getTargetTemp() { return 24; }
float getTargetHum() { return 55; }
bool isTimeSynced() { return false; }
int getHour() { return 0; }
int getMinute() { return 0; }


static void checkPausedFanTest(unsigned port, int channel, int tachoPin) {
  using namespace founderOutputTest;
  constexpr unsigned long DeadlineMs = 10000;
  constexpr int TestPercent = 40;
  const auto pulse = tachoInterrupts.at(tachoPin);
  assert(pulse);
  assert((pwm == std::array<int, 4>{}));

  allowedPwmChannel = channel;
  const auto started = nowMs;
  assert(start(port, TestPercent));
  assert(!strcmp(fan_getReasonName(channel + 1), "OUTPUT TEST"));
  assert(!strcmp(fan_getReasonName(2 - channel), "REST OFF"));
  assert(remainingMs() == DeadlineMs);
  assert(!start(port == 5 ? 6 : 5, TestPercent));

  // Simulate healthy tachometer feedback so the test reaches its own deadline.
  for (auto elapsed = FAN_RAMP_INTERVAL_MS; elapsed < DeadlineMs;
       elapsed += FAN_RAMP_INTERVAL_MS) {
    nowMs = started + elapsed;
    for (int edge = 0; edge < 12; ++edge) {
      pulse();
    }
    // Both channels receive competing normal requests while the test owns one.
    assert(fan_setDemand(1, 80));
    assert(fan_setDemand(2, 80));
    loop();
    fan_loop();
    assert(running() && fan_testing());
    assert((channel == 0 ? getFanTargetPercent() : getFan2TargetPercent()) == TestPercent);
    assert(pwm.at(channel) > 0);
  }

  nowMs = started + DeadlineMs - 1;
  loop();
  fan_loop();
  assert(running() && remainingMs() == 1 && pwm.at(channel) > 0);

  ++nowMs;
  allowedPwmChannel = -1;
  loop();
  assert(!running() && !fan_testing());
  assert(!strcmp(fan_getReasonName(channel + 1), "REST OFF"));
  assert(!strcmp(fan_getDecisionPriorityName(channel + 1), "REST"));
  assert(!strcmp(fan_getReasonName(), "REST OFF"));
  assert((pwm == std::array<int, 4>{}));

  // With Pause still active, later fan updates must keep all PWM channels at zero.
  nowMs += FAN_RAMP_INTERVAL_MS;
  fan_loop();
  assert((pwm == std::array<int, 4>{}));
}

static void checkPausedFanStall(unsigned port, int channel, int fan) {
  using namespace founderOutputTest;
  constexpr int TestPercent = FAN_TACHO_MIN_CHECK_PERCENT + 10;
  assert(!fan_getTachoFault(fan));
  allowedPwmChannel = channel;
  assert(start(port, TestPercent));

  nowMs += FAN_RAMP_INTERVAL_MS;
  fan_loop();  // The stall delay starts on the first fan update with spin demand.
  assert(pwm.at(channel) > 0);
  assert(!strcmp(fan_getModeName(fan), "REST"));
  assert(!strcmp(fan_getReasonName(fan), "OUTPUT TEST"));
  assert(!strcmp(fan_getDecisionPriorityName(fan), "MANUAL"));
  const auto faultAt = nowMs + FAN_TACHO_FAULT_DELAY_MS;

  // Leave the tachometer silent and exercise the ordinary loop order.
  while (nowMs + FAN_RAMP_INTERVAL_MS < faultAt) {
    nowMs += FAN_RAMP_INTERVAL_MS;
    loop();
    fan_loop();
    assert(running() && fan_testing() && !fan_getTachoFault(fan));
    assert(pwm.at(channel) > 0);
  }

  nowMs = faultAt - 1;
  loop();
  fan_loop();
  assert(running() && !fan_getTachoFault(fan) && pwm.at(channel) > 0);

  ++nowMs;
  loop();
  assert(running() && remainingMs() > 0);
  fan_loop();
  assert(fan_getTachoFault(fan) && !fan_testing());
  assert((pwm == std::array<int, 4>{}));
  assert(!strcmp(fan_getModeName(fan), "FAULT"));
  assert(!strcmp(fan_getReasonName(fan), "STALL OFF"));
  assert(!strcmp(fan_getDecisionPriorityName(fan), "DEVICE_FAULT"));

  // The driver cuts PWM first. The service then clears the active port.
  allowedPwmChannel = -1;
  assert(running());
  loop();
  assert(!running() && available());
  assert(fan_getTachoFault(fan) && !start(port, TestPercent));
  nowMs += FAN_RAMP_INTERVAL_MS;
  fan_loop();
  fan_forceOff();  // A repeated Stop must not acknowledge or mask the fault.
  assert(fan_getTachoFault(fan));
  assert(!strcmp(fan_getDecisionPriorityName(fan), "DEVICE_FAULT"));
  assert(!strcmp(fan_getReasonName(fan), "STALL OFF"));
  if (fan == 1) assert(!strcmp(fan_getReasonName(), "STALL OFF"));
  assert((pwm == std::array<int, 4>{}));
}

static void checkContinuousFanStall() {
  // Keep the device above the supervision threshold for a full millis() cycle.
  nowMs = 1000;
  fan_begin();
  assert(restMode_setEnabled(false, false));
  allowedPwmChannel = 0;
  const auto pulse = tachoInterrupts.at(FAN_TACHO);
  assert(fan_setDemand(1, 40) && fan_setDemand(2, 0));
  fan_loop();
  constexpr unsigned chunks = 4096;
  constexpr uint32_t chunkMs = (uint64_t{1} << 32) / chunks;
  for (unsigned i = 0; i < chunks; ++i) {
    // 117 RPM in each compressed interval. Reserve one silent sample at the end.
    nowMs += chunkMs - (i + 1 == chunks ? FAN_TACHO_SAMPLE_MS : 0);
    for (unsigned edge = 0; edge < 4096; ++edge) pulse();
    fan_loop();
    assert(!fan_getTachoFault(1) && getFanRPM() >= FAN_TACHO_MIN_RPM && pwm[0] > 0);
  }
  nowMs += FAN_TACHO_SAMPLE_MS;
  fan_loop();
  assert(getFanRPM() == 0);
  assert(fan_getTachoFault(1) && pwm[0] == 0);
  assert(!strcmp(fan_getReasonName(1), "STALL OFF"));
  assert(!strcmp(fan_getDecisionPriorityName(1), "DEVICE_FAULT"));

  // A deliberate restart still gets the full initial spin-up delay.
  assert(fan_setManual(1, 40, false));
  fan_loop();
  nowMs += FAN_TACHO_FAULT_DELAY_MS - 1;
  fan_loop();
  assert(!fan_getTachoFault(1) && pwm[0] > 0);
  ++nowMs;
  fan_loop();
  assert(fan_getTachoFault(1) && pwm[0] == 0);
  assert(restMode_setEnabled(true, false));
  allowedPwmChannel = -1;
}

static void checkPausedAnalogTest(unsigned port, int channel) {
  using namespace founderOutputTest;
  assert((pwm == std::array<int, 4>{}));
  allowedPwmChannel = channel;
  assert(start(port, 50) && running());
  assert(!start(port == 3 ? 4 : 3, 70) && pwm.at(channel) == 2048);
  assert(setLevel(100) && pwm.at(channel) == 4095);
  nowMs += DurationMs - 1;
  loop();
  assert(remainingMs() == 1 && pwm.at(channel) == 4095);
  ++nowMs;
  loop();
  assert(!running() && (pwm == std::array<int, 4>{}));

  assert(start(port, 50));
  setupActive = true;
  loop();
  assert(!running() && !available() && (pwm == std::array<int, 4>{}));
  assert(!start(port, 50));
  setupActive = false;
  allowedPwmChannel = -1;
}

static void checkRampAndClockBoundaries() {
  FanDeviceConfig config = {};
  config.maximumPercent = 100;
  config.rampUpPwmStep = 10;
  config.rampDownPwmStep = 7;
  config.rampIntervalMs = 1;
  config.stall = {101, 1, 20};
  FanDevice fan(1, config);
  allowedPwmChannel = 0;
  nowMs = UINT32_MAX - 2;
  fan.begin();
  fan.requestPercent(5);  // 12 PWM counts
  for (const int expected : {10, 12, 12}) {
    nowMs = uint32_t(nowMs + 1);
    fan.update();
    assert(pwm[0] == expected);
  }
  fan.requestPercent(3);  // 7 PWM counts
  for (const int expected : {7, 7}) {
    ++nowMs;
    fan.update();
    assert(pwm[0] == expected);
  }
  fan.forceOff();
  assert(pwm[0] == 0);

  config.startupBoostPercent = 100;
  config.startupBoostMs = 4;
  config.rampUpPwmStep = config.rampDownPwmStep = 255;
  nowMs = UINT32_MAX - 3;
  fan.begin();
  fan.requestPercent(5);
  ++nowMs;
  fan.update();
  assert(fan.getStatus().starting && pwm[0] == 255);
  nowMs = 0;
  fan.update();
  assert(!fan.getStatus().starting && pwm[0] == 12);

  config.stall = {5, 1, 20};
  fan.update();  // Spin supervision starts at timestamp zero.
  nowMs = 19;
  fan.update();
  assert(!fan.getStatus().faultLatched && pwm[0] == 12);
  nowMs = 20;
  fan.update();
  assert(fan.getStatus().faultLatched && pwm[0] == 0);
  allowedPwmChannel = -1;
}

static void checkFanCommandUsage() {
  fanHw_preinit();
  allowedPwmChannel = 0;
  nowMs = 0;
  simulatedTimerOffsetUs = 0;
  fanHw_writePwm(1, 8);
  simulatedTimerOffsetUs = 350;
  fanHw_emergencyStop(1);
  assert(fanHw_commandUsage(1).onMs == 0 && fanHw_commandUsage(1).starts == 1);
  fanHw_writePwm(1, 5);
  fanHw_writePwm(1, 150);
  simulatedTimerOffsetUs += 750;
  assert(fanHw_commandUsage(1).onMs == 1 && fanHw_commandUsage(1).starts == 2);
  const int64_t longRunMs = int64_t(UINT32_MAX) + 123;
  simulatedTimerOffsetUs += longRunMs * 1000;
  fanHw_emergencyStop(1);
  fanHw_emergencyStop(1);
  simulatedTimerOffsetUs += 2000000;
  assert(fanHw_commandUsage(1).onMs == uint64_t(longRunMs) + 1 && fanHw_commandUsage(1).starts == 2);
  assert(fanHw_commandUsage(2).onMs == 0 && fanHw_commandUsage(2).starts == 0);
  allowedPwmChannel = 1;
  fanHw_writePwm(2, 255);
  assert(fanHw_commandUsage(2).starts == 1 && fanHw_commandUsage(1).starts == 2);
  fanHw_preinit();
  assert(fanHw_commandUsage(1).onMs == 0 && fanHw_commandUsage(2).starts == 0);
  simulatedTimerOffsetUs = 0;
  allowedPwmChannel = -1;
}

static void checkFanDemandLimits() {
  FanDeviceConfig caps{};
  caps.minimumPercent = 20;
  caps.maximumPercent = 70;
  FanAutomationConfig config{};
  config.minimumRunMs = 5000;
  FanArbiter arbiter(caps, config);
  FanArbiterInput input;
  // Founder routes the selected equipment level through the manual channel.
  input.mode = FAN_MODE_MANUAL;
  for (int percent = 0; percent <= 100; ++percent) {
    input.manualPercent = percent;
    const auto result = arbiter.evaluate(input);
    const int expected = !percent ? 0 : percent < 20 ? 20 : percent > 70 ? 70 : percent;
    assert(result.priority == FAN_PRIORITY_MANUAL && result.requestedPercent == expected);
  }
  input.mode = FAN_MODE_AUTOMATIC;
  input.automaticDemand.percent = 90;
  assert(arbiter.evaluate(input).requestedPercent == 70);
  input.automaticDemand.percent = 0;
  assert(arbiter.evaluate(input).requestedPercent == 20);
  input.automaticDemand.signalSafetyRequired = true;
  assert(arbiter.evaluate(input).priority == FAN_PRIORITY_SENSOR_SAFETY);
  for (const auto mode : {FAN_MODE_AUTOMATIC, FAN_MODE_MANUAL}) {
    input.mode = mode;
    input.restMode = true;
    input.deviceFault = false;
    const auto stopped = arbiter.evaluate(input);
    assert(stopped.immediateStop && stopped.priority == FAN_PRIORITY_REST && !stopped.requestedPercent);
    input.deviceFault = true;
    const auto fault = arbiter.evaluate(input);
    assert(fault.immediateStop && fault.priority == FAN_PRIORITY_DEVICE_FAULT && !fault.requestedPercent);
  }
  std::cout << "Fan arbitration: 101 input levels, bounds, minimum run and stop precedence passed\n";
}

int main() {
  checkFanDemandLimits();
  gpioLatch.fill(HIGH);
  pwm.fill(127);
  founderOutputs::preinit();
  fan_preinit();
  for (const auto& output : founder::OUTPUTS) assert(gpioOutput.at(output.pin));
  assert(gpioOutput.at(FAN_PWM) && gpioOutput.at(FAN2_PWM));
  restMode_begin();
  assert(restMode_setEnabled(true, false));
  fan_begin();
  founderOutputs::begin();
  founderOutputs::interlock(true, false);
  assert(pwmPins[0] == FAN_PWM && pwmPins[1] == FAN2_PWM);
  assert(fan_setManual(1, 23, true));
  const auto savedPolicy = testNvs::data.at("grova-fan/fan1");
  const auto writes = testNvs::writeAttempts;
  testNvs::missKeyOnce = "grova-fan/fan1";
  fanPolicy_begin();
  assert(testNvs::writeAttempts == writes && testNvs::data.at("grova-fan/fan1") == savedPolicy);
  assert(!fanPolicy_channelReady(1) && fanPolicy_channelReady(2));
  fanPolicy_begin();
  assert(fanPolicy_settingsReady() && fanControl_getAutomationConfig(1).manualPercent == 23);
  testNvs::failKey = "grova-fan/fan1";
  assert(!fan_setManual(1, 72, true));
  assert(fan_isManual(1) && fan_getManualPercent(1) == 23);
  assert(fanControl_getAutomationConfig(1).manualPercent == 23);
  assert(!fan_setAuto(1, true) && fan_isManual(1));
  String reply;
  assert(!fanPolicy_applyJson(R"({"fan":1,"section":"AUTOMATION","manual_percent":88})", reply));
  assert(!fanPolicy_reset(1) && fanControl_getAutomationConfig(1).manualPercent == 23);
  assert(testNvs::data.at("grova-fan/fan1") == savedPolicy);
  assert(!fan_setManual(1, 0, true) && fan_getManualPercent(1) == 0);
  testNvs::failKey.clear();
  assert(fan_setManual(1, 0, true));
  assert(fanPolicy_applyJson(R"({"fan":1,"section":"AUTOMATION","manual_percent":88})", reply));
  fanPolicy_begin();
  assert(fanControl_getAutomationConfig(1).manualPercent == 88 && fanPolicy_reset(1));
  assert(fan_setAuto(1, true) && !fan_isManual(1));
  assert(fan_setManual(1, 0, true));
  const auto fan1 = testNvs::data.at("grova-fan/fan1");
  const auto fan2 = testNvs::data.at("grova-fan/fan2");
  // A different, checksum-valid policy also fails exact readback.
  testNvs::afterWrite = [&](const std::string& key) {
    assert(key == "grova-fan/fan1");
    testNvs::data[key] = fan1;
  };
  assert(!fan_setManual(1, 72, true));
  assert(!fanPolicy_channelReady(1) && fanPolicy_channelReady(2));
  assert(fan_getManualPercent(1) == 0 && fanControl_getAutomationConfig(1).manualPercent == 0);
  testNvs::afterWrite = {};
  fanPolicy_begin();
  assert(fanPolicy_settingsReady() && fanControl_getAutomationConfig(1).manualPercent == 0);
  for (size_t offset = 0; offset < fan1.size(); ++offset) {
    auto damaged = fan1;
    damaged[offset] ^= 1;
    testNvs::data["grova-fan/fan1"] = damaged;
    fanPolicy_begin();
    assert(!fanPolicy_channelReady(1) && fanPolicy_channelReady(2));
    assert(testNvs::data.at("grova-fan/fan1") == damaged);
  }
  auto legacy = fan1;
  legacy.resize(legacy.size() - sizeof(uint32_t));
  testNvs::data["grova-fan/fan1"] = legacy;
  fanPolicy_begin();
  assert(!fanPolicy_channelReady(1));  // Truncated checked record.
  legacy[0] = 1;
  testNvs::data["grova-fan/fan1"] = legacy;
  fanPolicy_begin();
  assert(fanPolicy_settingsReady() && testNvs::data.at("grova-fan/fan1") == legacy);
  testNvs::failKey = "grova-fan/fan1";
  assert(!fan_setManual(1, 26, true) && testNvs::data.at("grova-fan/fan1") == legacy);
  testNvs::failKey.clear();
  assert(fan_setManual(1, 26, true));
  assert(testNvs::data.at("grova-fan/fan1").size() == fan1.size());
  fanPolicy_begin();
  assert(fanPolicy_settingsReady() && fanControl_getAutomationConfig(1).manualPercent == 26);
  legacy[8] = 0xFF;  // Invalid legacy operating mode.
  testNvs::data["grova-fan/fan1"] = legacy;
  fanPolicy_begin();
  assert(!fanPolicy_channelReady(1) && testNvs::data.at("grova-fan/fan1") == legacy);
  std::cout << "Fan policy: " << fan1.size() << " single-byte faults rejected; legacy migration passed\n";
  for (bool failRead : {false, true}) {
    auto damaged = fan1;
    if (failRead) testNvs::failReadKey = "grova-fan/fan1";
    else damaged.front() ^= 0x80;
    testNvs::data["grova-fan/fan1"] = damaged;
    fanPolicy_begin();
    assert(!fanPolicy_settingsReady() && !fanPolicy_channelReady(1) && fanPolicy_channelReady(2));
    assert(!fan_startTest(1, 40) && !fan_setAuto(1, true));
    assert(!fanPolicy_applyJson(R"({"fan":1,"section":"AUTOMATION","manual_percent":88})", reply));
    assert(testNvs::data.at("grova-fan/fan1") == damaged);
    testNvs::failReadKey.clear();
    testNvs::failKey = "grova-fan/fan1";
    assert(!fanPolicy_reset(1) && !fanPolicy_channelReady(1));
    testNvs::failKey.clear();
    // A full write count alone must not clear the repair gate.
    if (failRead) testNvs::failReadKey = "grova-fan/fan1";
    else testNvs::afterWrite = [&](const std::string& key) {
      assert(key == "grova-fan/fan1");
      testNvs::data[key] = damaged;
    };
    assert(!fanPolicy_reset(1) && !fanPolicy_channelReady(1));
    assert(!fanPolicy_settingsReady() && fanPolicy_channelReady(2));
    testNvs::afterWrite = {};
    testNvs::failReadKey.clear();
    assert(fanPolicy_reset(1) && fanPolicy_settingsReady());
    assert(testNvs::data.at("grova-fan/fan2") == fan2);
  }
  testNvs::data.erase("grova-fan/fan1");
  testNvs::failKey = "grova-fan/fan1";
  fanPolicy_begin();
  assert(!fanPolicy_settingsReady() && !testNvs::data.count("grova-fan/fan1"));
  testNvs::failKey.clear();
  fanPolicy_begin();
  assert(fanPolicy_settingsReady() && testNvs::data.at("grova-fan/fan2") == fan2);
  checkPausedAnalogTest(3, 2);
  checkPausedAnalogTest(4, 3);
  std::cout << "Founder 0-10 V test service: level, deadline and setup interlock passed\n";

  String configuration("{");
  assert(fanControl_appendJson(configuration));
  for (size_t limit = 1; limit < configuration.length(); ++limit) {
    String partial("{");
    testString::appendLimit = limit;
    assert(!fanControl_appendJson(partial));
  }
  testString::appendLimit = testString::NoLimit;
  configuration += '}';
  JsonDocument report;
  assert(!deserializeJson(report, configuration.c_str()));
  for (const auto* name : {"fan1", "fan2"}) {
    const auto fan = report["fan_control"][name];
    assert(fan["interval"]["period_ms"].is<unsigned long>());
    assert(fan["schedules"].size() == 3 && fan["rules"].size() >= 2);
    assert(fan["rules"][0]["fixed_target"].is<float>());
  }
  std::cout << "Fan status writer: both fans, nested sections and every short append limit passed\n";

  checkRampAndClockBoundaries();
  checkPausedFanTest(5, 0, FAN_TACHO);
  checkPausedFanTest(6, 1, FAN2_TACHO);
  checkPausedFanStall(5, 0, 1);
  checkPausedFanStall(6, 1, 2);
  checkContinuousFanStall();
  checkFanCommandUsage();

  std::cout << "Founder PWM port tests: isolation, deadline cutoff and latched stall cutoff passed\n";
}
