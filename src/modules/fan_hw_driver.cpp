#include <Arduino.h>
#include <esp_timer.h>
#include "config.h"
#include "modules/fan_hw_driver.h"

static constexpr int FAN_PWM_CHANNEL_1 = 0;
static constexpr int FAN_PWM_CHANNEL_2 = 1;
static constexpr int FAN_PWM_FREQUENCY = 25000;
static constexpr int FAN_PWM_RESOLUTION = 8;

struct FanHardwareChannel {
  int pwm = 0;
  int rpm = 0;
  uint64_t completedOnUs = 0, onSinceUs = 0;
  uint32_t starts = 0;
};

static FanHardwareChannel channels[2];
static volatile unsigned long tachoPulseCount1 = 0;
static volatile unsigned long tachoPulseCount2 = 0;
static unsigned long lastTachoSample = 0;

static void IRAM_ATTR onFan1TachoPulse() { tachoPulseCount1++; }
static void IRAM_ATTR onFan2TachoPulse() { tachoPulseCount2++; }

static int indexFor(int fan) { return fan == 2 ? 1 : 0; }
static int pwmChannelFor(int fan) { return fan == 2 ? FAN_PWM_CHANNEL_2 : FAN_PWM_CHANNEL_1; }

bool fanHw_isEnabled(int fan) {
  if (fan == 1) return true;
  if (fan == 2) return FAN2_ENABLED;
  return false;
}

bool fanHw_isTachoEnabled(int fan) {
  if (fan == 1) return FAN_TACHO_ENABLED;
  if (fan == 2) return FAN2_ENABLED && FAN2_TACHO_ENABLED;
  return false;
}

void fanHw_preinit() {
  digitalWrite(FAN_PWM, LOW);
  pinMode(FAN_PWM, OUTPUT);
#if FAN2_ENABLED
  digitalWrite(FAN2_PWM, LOW);
  pinMode(FAN2_PWM, OUTPUT);
#endif
  channels[0] = FanHardwareChannel{};
  channels[1] = FanHardwareChannel{};
}

void fanHw_begin() {
  fanHw_preinit();
  ledcSetup(FAN_PWM_CHANNEL_1, FAN_PWM_FREQUENCY, FAN_PWM_RESOLUTION);
  fanHw_emergencyStop(1);
  ledcAttachPin(FAN_PWM, FAN_PWM_CHANNEL_1);
#if FAN2_ENABLED
  ledcSetup(FAN_PWM_CHANNEL_2, FAN_PWM_FREQUENCY, FAN_PWM_RESOLUTION);
  fanHw_emergencyStop(2);
  ledcAttachPin(FAN2_PWM, FAN_PWM_CHANNEL_2);
#endif

#if FAN_TACHO_ENABLED
  pinMode(FAN_TACHO, INPUT);
  attachInterrupt(digitalPinToInterrupt(FAN_TACHO), onFan1TachoPulse, FALLING);
#endif
#if FAN2_ENABLED && FAN2_TACHO_ENABLED
  pinMode(FAN2_TACHO, INPUT);
  attachInterrupt(digitalPinToInterrupt(FAN2_TACHO), onFan2TachoPulse, FALLING);
#endif
  lastTachoSample = millis();
}

void fanHw_writePwm(int fan, int pwm) {
  if (!fanHw_isEnabled(fan)) return;
  pwm = constrain(pwm, 0, 255);
  auto& channel = channels[indexFor(fan)];
  ledcWrite(pwmChannelFor(fan), pwm);
  if ((channel.pwm != 0) != (pwm != 0)) {
    const uint64_t now = esp_timer_get_time();
    if (pwm) {
      channel.onSinceUs = now;
      if (channel.starts != UINT32_MAX) ++channel.starts;
    } else {
      channel.completedOnUs += now - channel.onSinceUs;
    }
  }
  channel.pwm = pwm;
}

void fanHw_emergencyStop(int fan) {
  fanHw_writePwm(fan, 0);
}

FanCommandUsage fanHw_commandUsage(int fan) {
  if (!fanHw_isEnabled(fan)) return {};
  const auto& channel = channels[indexFor(fan)];
  const uint64_t activeUs = channel.pwm ? uint64_t(esp_timer_get_time()) - channel.onSinceUs : 0;
  return {(channel.completedOnUs + activeUs) / 1000, channel.starts};
}

int fanHw_getPwm(int fan) {
  return fanHw_isEnabled(fan) ? channels[indexFor(fan)].pwm : 0;
}

int fanHw_getRpm(int fan) {
  return fanHw_isEnabled(fan) ? channels[indexFor(fan)].rpm : 0;
}

void fanHw_update() {
#if !FAN_TACHO_ENABLED && !(FAN2_ENABLED && FAN2_TACHO_ENABLED)
  channels[0].rpm = 0;
  channels[1].rpm = 0;
  return;
#else
  const unsigned long now = millis();
  const unsigned long elapsed = now - lastTachoSample;
  if (elapsed < FAN_TACHO_SAMPLE_MS) return;

  noInterrupts();
  const unsigned long pulses1 = tachoPulseCount1;
  const unsigned long pulses2 = tachoPulseCount2;
  tachoPulseCount1 = 0;
  tachoPulseCount2 = 0;
  interrupts();

  if (FAN_TACHO_PULSES_PER_REV > 0 && elapsed > 0) {
    channels[0].rpm = fanHw_isTachoEnabled(1)
      ? (pulses1 * 60000UL) / elapsed / FAN_TACHO_PULSES_PER_REV
      : 0;
    channels[1].rpm = fanHw_isTachoEnabled(2)
      ? (pulses2 * 60000UL) / elapsed / FAN_TACHO_PULSES_PER_REV
      : 0;
  } else {
    channels[0].rpm = 0;
    channels[1].rpm = 0;
  }
  lastTachoSample = now;
#endif
}

