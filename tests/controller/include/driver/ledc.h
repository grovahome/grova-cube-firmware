#pragma once
#include <cassert>
#include "driver/timer.h"

enum ledc_channel_t { LEDC_CHANNEL_4 = 4, LEDC_CHANNEL_5 };
enum { LEDC_LOW_SPEED_MODE = 0, LEDC_TIMER_2 = 2, LEDC_TIMER_10_BIT = 10, LEDC_USE_XTAL_CLK = 3 };
struct ledc_timer_config_t {
  int speed_mode, timer_num, duty_resolution, clk_cfg;
  unsigned freq_hz;
};
struct ledc_channel_config_t {
  int speed_mode, timer_sel, gpio_num;
  ledc_channel_t channel;
  unsigned duty;
};
namespace testLed {
enum Failure { None, Timer, Attach, Write, Update, Stop };
inline Failure failure = None;
inline unsigned setups = 0, duty[6]{}, pending[6]{};
inline bool attached[6]{};
}  // namespace testLed
inline int ledc_timer_config(const ledc_timer_config_t* cfg) {
  assert(cfg->speed_mode == LEDC_LOW_SPEED_MODE && cfg->timer_num == 2 &&
         cfg->duty_resolution == 10 && cfg->clk_cfg == LEDC_USE_XTAL_CLK && cfg->freq_hz);
  ++testLed::setups;
  return testLed::failure == testLed::Timer ? -1 : ESP_OK;
}
inline int ledc_channel_config(const ledc_channel_config_t* cfg) {
  assert(cfg->timer_sel == 2 && cfg->duty == 0 && cfg->speed_mode == LEDC_LOW_SPEED_MODE);
  assert((cfg->channel == 4 && cfg->gpio_num == 4) || (cfg->channel == 5 && cfg->gpio_num == 6));
  testLed::attached[cfg->channel] = true;
  testLed::duty[cfg->channel] = 0;
  return testLed::failure == testLed::Attach ? -1 : ESP_OK;
}
inline int ledc_set_duty(int, ledc_channel_t channel, unsigned duty) {
  assert(testLed::attached[channel] && duty <= 1024);
  testLed::pending[channel] = duty;
  return testLed::failure == testLed::Write ? -1 : ESP_OK;
}
inline int ledc_update_duty(int, ledc_channel_t channel) {
  if (testLed::failure == testLed::Update) return -1;
  testLed::duty[channel] = testLed::pending[channel];
  return ESP_OK;
}
inline int ledc_stop(int, ledc_channel_t channel, unsigned idle) {
  assert(idle == 0);
  if (testLed::failure == testLed::Stop) return -1;
  testLed::duty[channel] = 0;
  return ESP_OK;
}
inline void ledcDetachPin(int pin) {
  assert(pin == 4 || pin == 6);
  testLed::attached[pin == 4 ? 4 : 5] = false;
}
