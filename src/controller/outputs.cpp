#include "controller/outputs.h"

#include "boards/grova_core_s3.h"
#include "controller/led_pwm.h"
#include "controller/output_policy.h"
#include "controller/timed_digital.h"
#include "modules/json_append.h"
#include <esp_timer.h>
#include <algorithm>
namespace founderOutputs {
static Policy policy;
static const int pins[] = {founder::OUTPUTS[0].pin, founder::OUTPUTS[1].pin,
                           founder::OUTPUTS[2].pin, founder::OUTPUTS[3].pin,
                           founder::OUTPUTS[4].pin};
static const char* names[] = {founder::OUTPUTS[0].id, founder::OUTPUTS[1].id,
                              founder::OUTPUTS[2].id, founder::OUTPUTS[3].id,
                              founder::OUTPUTS[4].id};
static float values[5] = {};
static bool pwmReady[2] = {};
static int8_t owners[5] = {-1, -1, -1, -1, -1};
static bool timed[5] = {};
static LedDrive leds[] = {{founder::OUT12_1, LEDC_CHANNEL_4}, {founder::OUT12_2, LEDC_CHANNEL_5}};
static unsigned ledMask = 0;
static bool ledTimerReady = false;
bool ledCapable(unsigned i) {
  return (i == 0 || i == 2) && founder::OUTPUTS[i].voltage == 12 &&
         founder::LedPwmHz && (founder::LedPwmQualifiedMask & (1U << i));
}
static bool isLed(unsigned i) {
  return i < 3 && (ledMask & (1U << i));
}
bool ledFault(unsigned i) {
  return isLed(i) && leds[i / 2].fault;
}
unsigned ledTarget(unsigned i) {
  return isLed(i) ? leds[i / 2].target : 0;
}
void serviceLeds(bool allowed) {
  if (!ledMask) return;
  for (unsigned i : {0U, 2U}) {
    if (!isLed(i)) continue;
    auto& led = leds[i / 2];
    if (!allowed || !policy.allows(led.target) || !led.advance()) {
      for (auto& drive : leds) drive.stop();
      break;
    }
  }
}
static int testChannel = -1;
struct AnalogUsage {
  bool active = false;
  CommandUsageCounter counter;
};
static AnalogUsage analogUsage[2];

bool testing() {
  return testChannel >= 0;
}

bool assigned(unsigned channel) {
  return channel < 5 && owners[channel] >= 0;
}
static void write(int i, float value) {
  if (isLed(i)) {
    // Generic writes can only cancel LED drive. Positive requests require the owner.
    leds[i / 2].stop();
    return;
  }
  values[i] = value;
  if (i < 3) {
    founderDigital::set(i, value > 0);
  } else if (pwmReady[i - 3]) {
    const auto duty = lroundf(value * 4095.0f / 100.0f);
    ledcWrite(i - 1, duty);  // Channels 2,3; fans own 0,1.
    auto& usage = analogUsage[i - 3];
    if (usage.active != (duty > 0)) {
      const auto now = esp_timer_get_time();
      if (duty > 0) usage.counter.start(now);
      else usage.counter.stop(now);
      usage.active = duty > 0;
    }
  }
}
static void off() {
  for (int i = 0; i < 5; ++i) {
    if (i != testChannel) {
      write(i, 0);
    }
  }
}

bool startTest(unsigned channel, unsigned percent, unsigned durationMs) {
  if (testing() || !policy.ready || !policy.rest || policy.setup || policy.ota || channel >= 5 ||
      assigned(channel) || percent == 0 || percent > 100 || !durationMs ||
      durationMs > founderDigital::MaxRuntimeMs) {
    return false;
  }
  if (channel < 3) {
    if (percent != 100 || !founderDigital::pulse(channel, durationMs)) {
      return false;
    }
  } else {
    write(channel, percent);
  }
  testChannel = channel;
  return true;
}

bool setTestLevel(unsigned percent) {
  if (testChannel < 3 || percent == 0 || percent > 100 || !policy.rest || policy.setup || policy.ota) {
    return false;
  }
  write(testChannel, percent);
  return true;
}

void stopTest() {
  if (testing()) {
    write(testChannel, 0);
    testChannel = -1;
  }
}
void preinit() {
  policy = Policy{};
  for (auto& led : leds) {
    led.stop();
    led = LedDrive(led.pin, led.channel);
  }
  ledMask = 0;
  ledTimerReady = false;
  testChannel = -1;
  for (int i = 0; i < 5; ++i) {
    values[i] = 0;
  }
  for (auto& usage : analogUsage) usage = {};
  pwmReady[0] = pwmReady[1] = false;
  for (int pin : pins) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
  digitalWrite(founder::RS485_DE_RE, LOW);
  pinMode(founder::RS485_DE_RE, OUTPUT);
  neopixelWrite(founder::RGB_DATA, 0, 0, 0);
}
void begin() {
  for (int i = 0; i < 2; ++i) {
    pwmReady[i] = ledcSetup(i + 2, 5000, 12) > 0;
    if (pwmReady[i]) {
      ledcWrite(i + 2, 0);
      ledcAttachPin(pins[i + 3], i + 2);
    }
  }
  policy.ready = founderDigital::begin() && pwmReady[0] && pwmReady[1];
  off();
}
void interlock(bool rest, bool setup) {
  policy.rest = rest;
  policy.setup = setup;
  if (!rest || setup || policy.ota) {
    stopTest();
  }
  if (rest || setup || policy.ota) {
    off();
  }
}
void stopAll() {
  stopTest();
  off();
}
void inhibit() {
  policy.ota = true;
  stopAll();
}
bool ready() {
  return policy.ready;
}
bool inhibited() {
  return policy.ota;
}
bool set(const char* name, float value) {
  for (int i = 0; i < 5; ++i) {
    if (strcmp(name, names[i]) == 0) {
      if (owners[i] >= 0) {
        return false;
      }
      if (!policy.allows(value) || (i < 3 && value != 0 && value != 100)) {
        return false;
      }
      if (i == testChannel) {
        stopTest();  // Only an off command can reach here while paused.
        return true;
      }
      write(i, value);
      return true;
    }
  }
  return false;
}
void assignOwners(const int8_t (&next)[5], const bool (&pulse)[5], unsigned nextLeds) {
  stopAll();
  ledMask = 0;
  for (int i = 0; i < 5; ++i) {
    owners[i] = next[i];
    timed[i] = pulse[i];
    if (next[i] >= 0 && !pulse[i] && ledCapable(i) && (nextLeds & (1U << i)))
      ledMask |= 1U << i;
  }
}
bool setDevice(unsigned owner, unsigned channel, float percent) {
  if (channel >= 5 || owner >= 5 || owners[channel] != int(owner)) {
    return false;
  }
  if (isLed(channel)) {
    auto& led = leds[channel / 2];
    if (!percent) return led.stop();
    if (!policy.allows(percent) || percent != floorf(percent)) {
      led.stop();
      return false;
    }
    if (led.request(unsigned(percent), ledTimerReady)) return true;
    serviceLeds(false);
    return false;
  }
  if (!policy.allows(percent)) return false;
  if (channel < 3 && percent != 0 && percent != 100) {
    return false;
  }
  if (timed[channel] && percent > 0) {
    return false;
  }
  write(channel, percent);
  return true;
}
bool pulseDevice(unsigned owner, unsigned channel, unsigned durationMs) {
  if (channel >= 3 || owner >= 5 || owners[channel] != int(owner) || !timed[channel] ||
      !policy.allows(100)) {
    return false;
  }
  if (!founderDigital::pulse(channel, durationMs)) {
    return false;
  }
  values[channel] = 100;
  return true;
}
float applied(unsigned channel) {
  if (isLed(channel)) return leds[channel / 2].level;
  if (channel >= 5) {
    return 0;
  }
  return channel < 3 ? (founderDigital::on(channel) ? 100 : 0) : values[channel];
}
unsigned remainingMs(unsigned channel) {
  return channel < 3 ? founderDigital::remainingMs(channel) : 0;
}
bool appendJson(String& output) {
  JsonAppender j(output);
  j += "\"outputs\":[";
  for (int i = 0; i < 5; ++i) {
    if (!j.ok()) return false;
    const bool isSwitch = i < 3;
    const bool assigned = owners[i] >= 0;
    if (i) j += ',';
    j += "{\"id\":\"";
    j += names[i];
    j += "\",\"kind\":\"";
    j += isLed(i) ? "led_pwm_12v" : isSwitch ? "switch" : "0_10v";
    j += "\",\"percent\":";
    CommandUsage usage;
    if (isSwitch) {
      const auto state = founderDigital::snapshot(i);
      j.fixed<2>(isLed(i) ? applied(i) : state.on ? 100.0f : 0.0f);
      usage = state.usage;
      if (ledCapable(i)) {
        const auto& led = leds[i / 2];
        usage.onMs += led.usage.onUs(led.level > 0, esp_timer_get_time()) / 1000;
        usage.starts += std::min(UINT32_MAX - usage.starts, led.usage.starts);
      }
    } else {
      j.fixed<2>(values[i]);
      const auto& port = analogUsage[i - 3];
      const uint64_t now = port.active ? esp_timer_get_time() : 0;
      usage = {port.counter.onUs(port.active, now) / 1000, port.counter.starts};
    }
    j += ",\"commanded_usage_since_boot\":{\"on_ms\":";
    j += usage.onMs;
    j += ",\"starts\":";
    j += usage.starts;
    j += '}';
    j += " ,\"voltage_setpoint\":";
    if (isSwitch) j += "null";
    else j.fixed<2>(values[i] / 10.0f);
    j += " ,\"assigned\":";
    j += assigned ? "true" : "false";
    j += " ,\"device_slot\":";
    if (assigned) j += owners[i];
    else j += "null";
    j += " ,\"ready\":";
    j += policy.ready && !ledFault(i) ? "true" : "false";
    j += '}';
  }
  j += ']';
  return j.ok();
}
}  // namespace founderOutputs
