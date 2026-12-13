#include "controller/timed_digital.h"

#include <Arduino.h>
#include <driver/timer.h>
#include <esp_timer.h>
#include <soc/gpio_reg.h>

#include "boards/grova_core_s3.h"
namespace founderDigital {
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static DRAM_ATTR uint32_t masks[3] = {1UL << founder::OUT12_1, 1UL << founder::OUT5_1,
                                      1UL << founder::OUT12_2};
struct State {
  bool on = false;
  int64_t deadline = 0;
  CommandUsageCounter usage;
};
static State channels[3];
static DRAM_ATTR CutoffSnapshot timing;
static bool initialized = false, available = false;
static void IRAM_ATTR recordExpiry(CutoffTiming& counters, uint32_t lag, unsigned count) {
  counters.lastLagUs = lag;
  if (lag > counters.maxLagUs) counters.maxLagUs = lag;
  const uint32_t remaining = UINT32_MAX - counters.deadlineCount;
  counters.deadlineCount += count < remaining ? count : remaining;
}
static bool IRAM_ATTR cutoff(void*) {
  portENTER_CRITICAL_ISR(&lock);
  const int64_t now = esp_timer_get_time();
  unsigned expiredMask = 0;
  for (unsigned i = 0; i < 3; ++i) {
    if (channels[i].on && channels[i].deadline && now >= channels[i].deadline) {
      REG_WRITE(GPIO_OUT_W1TC_REG, masks[i]);
      expiredMask |= 1U << i;
      channels[i].usage.stop(now);
      channels[i].on = false;
    }
  }
  if (expiredMask) {
    unsigned expired = 0;
    uint32_t worstLag = 0;
    for (unsigned i = 0; i < 3; ++i) {
      if (!(expiredMask & (1U << i))) continue;
      const int64_t lag = now - channels[i].deadline;
      const uint32_t bounded = lag > UINT32_MAX ? UINT32_MAX : uint32_t(lag);
      recordExpiry(timing.outputs[i], bounded, 1);
      if (bounded > worstLag) worstLag = bounded;
      channels[i].deadline = 0;
      ++expired;
    }
    recordExpiry(timing, worstLag, expired);
  }
  portEXIT_CRITICAL_ISR(&lock);
  return false;
}
bool begin() {
  if (initialized) {
    return available;
  }
  initialized = true;
  timer_config_t config = {};
  config.alarm_en = TIMER_ALARM_EN;
  config.counter_en = TIMER_PAUSE;
  config.intr_type = TIMER_INTR_LEVEL;
  config.counter_dir = TIMER_COUNT_UP;
  config.auto_reload = TIMER_AUTORELOAD_EN;
  config.divider = 80;
  if (timer_init(TIMER_GROUP_1, TIMER_0, &config) != ESP_OK) {
    return false;
  }
  bool added = false;
  bool ok = timer_set_counter_value(TIMER_GROUP_1, TIMER_0, 0) == ESP_OK &&
            timer_set_alarm_value(TIMER_GROUP_1, TIMER_0, 1000) == ESP_OK;
  if (ok) {
    added = timer_isr_callback_add(TIMER_GROUP_1, TIMER_0, cutoff, nullptr, ESP_INTR_FLAG_IRAM) ==
            ESP_OK;
    ok = added;
  }
  if (ok) {
    ok = timer_enable_intr(TIMER_GROUP_1, TIMER_0) == ESP_OK;
  }
  if (ok) {
    ok = timer_start(TIMER_GROUP_1, TIMER_0) == ESP_OK;
  }
  if (!ok) {
    if (added) {
      timer_isr_callback_remove(TIMER_GROUP_1, TIMER_0);
    }
    timer_deinit(TIMER_GROUP_1, TIMER_0);
  }
  available = ok;
  return ok;
}
bool ready() {
  return available;
}
void set(unsigned i, bool on) {
  if (i >= 3) {
    return;
  }
  portENTER_CRITICAL(&lock);
  // An ON request cannot replace an independently armed cutoff with steady drive.
  if (!on || !channels[i].deadline) {
    auto& channel = channels[i];
    const bool enabled = on && available;
    REG_WRITE(enabled ? GPIO_OUT_W1TS_REG : GPIO_OUT_W1TC_REG, masks[i]);
    if (channel.on != enabled) {
      const auto now = esp_timer_get_time();
      if (enabled) channel.usage.start(now);
      else channel.usage.stop(now);
    }
    channel.deadline = 0;
    channel.on = enabled;
  }
  portEXIT_CRITICAL(&lock);
}
bool pulse(unsigned i, unsigned durationMs) {
  if (i >= 3 || durationMs == 0 || durationMs > MaxRuntimeMs) {
    return false;
  }
  portENTER_CRITICAL(&lock);
  if (!available || channels[i].on) {
    portEXIT_CRITICAL(&lock);
    return false;
  }
  const auto now = esp_timer_get_time();
  channels[i].usage.start(now);
  channels[i].deadline = now + int64_t(durationMs) * 1000;
  channels[i].on = true;
  REG_WRITE(GPIO_OUT_W1TS_REG, masks[i]);
  portEXIT_CRITICAL(&lock);
  return true;
}
OutputSnapshot snapshot(unsigned i) {
  if (i >= 3) return {};
  portENTER_CRITICAL(&lock);
  const auto& channel = channels[i];
  const bool active = channel.on;
  const uint64_t onUs = channel.usage.onUs(active, active ? esp_timer_get_time() : 0);
  const uint32_t starts = channel.usage.starts;
  portEXIT_CRITICAL(&lock);
  return {active, {onUs / 1000, starts}};
}
bool on(unsigned i) {
  if (i >= 3) {
    return false;
  }
  portENTER_CRITICAL(&lock);
  bool value = channels[i].on;
  portEXIT_CRITICAL(&lock);
  return value;
}
unsigned remainingMs(unsigned i) {
  if (i >= 3) {
    return 0;
  }
  portENTER_CRITICAL(&lock);
  int64_t remaining = channels[i].deadline ? channels[i].deadline - esp_timer_get_time() : 0;
  portEXIT_CRITICAL(&lock);
  return remaining > 0 ? unsigned((remaining + 999) / 1000) : 0;
}
CutoffSnapshot cutoffTiming() {
  portENTER_CRITICAL(&lock);
  const auto snapshot = timing;
  portEXIT_CRITICAL(&lock);
  return snapshot;
}
}  // namespace founderDigital
