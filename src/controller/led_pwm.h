#pragma once

#include <Arduino.h>
#include <driver/ledc.h>
#include <esp_timer.h>
#include "boards/led_pwm_qualification.h"
#include "modules/command_usage.h"

namespace founderOutputs {
// A positive request ramps in the control loop. No hardware fade or callback
// can outlive a stop, a re-assignment or a failed write.
struct LedDrive {
  int pin;
  ledc_channel_t channel;
  bool attached = false, fault = false;
  unsigned target = 0, level = 0, initial = 0;
  uint32_t started = 0;
  CommandUsageCounter usage;

  LedDrive(int pin, ledc_channel_t channel) : pin(pin), channel(channel) {}

  bool stop() {
    target = 0;
    if (attached) {
      // Preload the GPIO latch before disconnecting the matrix, even if
      // the peripheral refuses the stop. Never leave PWM on a switch pin.
      digitalWrite(pin, LOW);
      if (ledc_stop(LEDC_LOW_SPEED_MODE, channel, 0) != ESP_OK) fault = true;
      ledcDetachPin(pin);
      pinMode(pin, OUTPUT);
      attached = false;
    }
    if (level) usage.stop(esp_timer_get_time());
    level = 0;
    return !fault;
  }

  bool fail() {
    fault = true;
    return stop();
  }

  bool request(unsigned percent, bool& timerReady) {
    if (!percent) return stop();
    if (fault || !founder::LedPwmHz) return false;
    if (!timerReady) {
      ledc_timer_config_t timer{};
      timer.speed_mode = LEDC_LOW_SPEED_MODE;
      timer.timer_num = LEDC_TIMER_2;
      timer.duty_resolution = LEDC_TIMER_10_BIT;
      timer.freq_hz = founder::LedPwmHz;
      timer.clk_cfg = LEDC_USE_XTAL_CLK;  // Same source as Arduino on S3.
      if (ledc_timer_config(&timer) != ESP_OK) return fail();
      timerReady = true;
    }
    if (!attached) {
      ledc_channel_config_t config{};
      config.speed_mode = LEDC_LOW_SPEED_MODE;
      config.channel = channel;
      config.timer_sel = LEDC_TIMER_2;
      config.gpio_num = pin;
      config.duty = 0;
      attached = true;  // Also clean up a partially configured channel.
      if (ledc_channel_config(&config) != ESP_OK) return fail();
    }
    if (target != percent) {
      initial = level;
      started = millis();
      target = percent;
    }
    return advance();
  }

  bool advance() {
    if (!attached || level == target) return !fault;
    const uint32_t elapsed = uint32_t(millis() - started);
    const unsigned steps = 1 + elapsed / 10;
    const unsigned next = target > initial
        ? (steps >= target - initial ? target : initial + steps)
        : (steps >= initial - target ? target : initial - steps);
    if (next == level) return true;
    const unsigned duty = (next * 1024U + 50) / 100;
    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, channel, duty) != ESP_OK ||
        ledc_update_duty(LEDC_LOW_SPEED_MODE, channel) != ESP_OK) return fail();
    if (!level) usage.start(esp_timer_get_time());
    level = next;
    return true;
  }
};
}  // namespace founderOutputs
