#include "controller/system_monitor.h"
#include "controller/monitor_log.h"

#include <Arduino.h>
#include <driver/temp_sensor.h>
#include <driver/timer.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace founderMonitor {
namespace {
constexpr int64_t WindowUs = 3000000;
constexpr uint32_t PeriodUs = 3917;  // Avoid synchronizing with the 1 ms scheduler tick.
constexpr uint32_t TemperaturePeriodMs = 5000;
constexpr auto Group = TIMER_GROUP_0;
constexpr auto Timer = TIMER_1;  // Independent of the safety cutoff on group 1, timer 0.
constexpr unsigned Cores = 2;
DRAM_ATTR TaskHandle_t idle[Cores];
DRAM_ATTR uint32_t ticks[Cores][2];

// One writer. A sample indicates which task was scheduled, not time spent in ISRs.
bool IRAM_ATTR sample(void*) {
  for (unsigned core = 0; core < Cores; ++core) {
    const auto task = xTaskGetCurrentTaskHandleForCPU(core);
    if (!task) continue;
    auto* count = &ticks[core][task != idle[core]];
    __atomic_store_n(count, __atomic_load_n(count, __ATOMIC_RELAXED) + 1, __ATOMIC_RELAXED);
  }
  return false;
}

void startSampler() {
  for (unsigned core = 0; core < Cores; ++core) {
    idle[core] = xTaskGetIdleTaskHandleForCPU(core);
    if (!idle[core]) return;
  }
  timer_config_t config = {};
  config.alarm_en = TIMER_ALARM_EN;
  config.counter_en = TIMER_PAUSE;
  config.intr_type = TIMER_INTR_LEVEL;
  config.counter_dir = TIMER_COUNT_UP;
  config.auto_reload = TIMER_AUTORELOAD_EN;
  config.divider = 80;
  if (timer_init(Group, Timer, &config) != ESP_OK) return;
  const bool added = timer_set_counter_value(Group, Timer, 0) == ESP_OK &&
                     timer_set_alarm_value(Group, Timer, PeriodUs) == ESP_OK &&
                     timer_isr_callback_add(Group, Timer, sample, nullptr, ESP_INTR_FLAG_IRAM) == ESP_OK;
  if (added && timer_enable_intr(Group, Timer) == ESP_OK && timer_start(Group, Timer) == ESP_OK)
    return;
  if (added) timer_isr_callback_remove(Group, Timer);
  timer_deinit(Group, Timer);
}

struct Temperature {
  int16_t tenths = INT16_MIN;
  int64_t measuredUs = 0;
};
Temperature chip;
portMUX_TYPE chipLock = portMUX_INITIALIZER_UNLOCKED;

void temperatureTask(void*) {
  // The IDF driver can wait for the sensor. Keep it off the Arduino loop core.
  const temp_sensor_config_t config = TSENS_CONFIG_DEFAULT();
  if (temp_sensor_set_config(config) != ESP_OK || temp_sensor_start() != ESP_OK) {
    vTaskDelete(nullptr);
    return;
  }
  for (;;) {
    Temperature next;
    float celsius = NAN;
    if (temp_sensor_read_celsius(&celsius) == ESP_OK && isfinite(celsius) &&
        celsius >= -40 && celsius <= 125)
      next.tenths = int16_t(roundf(celsius * 10));
    next.measuredUs = esp_timer_get_time();
    portENTER_CRITICAL(&chipLock);
    chip = next;
    portEXIT_CRITICAL(&chipLock);
    vTaskDelay(pdMS_TO_TICKS(TemperaturePeriodMs));
  }
}

bool started = false;
int64_t windowStartUs;
uint32_t peakUs, previous[Cores][2];
struct {
  uint32_t id, durationMs, peakUs;
  int cpu[Cores];
} last;

int16_t chipReading(int64_t now) {
  portENTER_CRITICAL(&chipLock);
  const auto temperature = chip;
  portEXIT_CRITICAL(&chipLock);
  return now - temperature.measuredUs <= 2000 * TemperaturePeriodMs ? temperature.tenths : INT16_MIN;
}
}  // namespace

void begin() {
  if (started) return;
  started = true;
  windowStartUs = esp_timer_get_time();
  allocateLog();
  startSampler();
  // Include stack space for driver error logging. Failed allocation leaves chip_c null.
  xTaskCreatePinnedToCore(temperatureTask, "chip-temp", 3072, nullptr, 1, nullptr, 0);
}

void recordLoop(uint32_t durationUs) {
  if (!started) return;
  if (durationUs > peakUs) peakUs = durationUs;
  const int64_t now = esp_timer_get_time();
  const int64_t elapsed = now - windowStartUs;
  if (elapsed < WindowUs) return;
  windowStartUs = now;
  last.durationMs = elapsed <= 2 * WindowUs ? elapsed / 1000 : 0;
  if (last.durationMs) ++last.id;
  last.peakUs = peakUs;
  peakUs = 0;
  for (unsigned core = 0; core < Cores; ++core) {
    uint32_t delta[2];
    for (unsigned busy = 0; busy < 2; ++busy) {
      const auto count = __atomic_load_n(&ticks[core][busy], __ATOMIC_RELAXED);
      delta[busy] = count - previous[core][busy];  // Unsigned counter rollover.
      previous[core][busy] = count;
    }
    // Drop sparse windows instead of reporting idle when the timer is unavailable.
    const auto total = delta[0] + delta[1];
    last.cpu[core] = -1;
    if (last.durationMs && total >= elapsed / (2 * PeriodUs))
      last.cpu[core] = (100 * delta[1] + total / 2) / total;
  }
  if (auto* log = recorder()) {
    if (!last.durationMs) log->interrupted();
    else log->observe({uint32_t(now / 1000000), ESP.getFreeHeap(), ESP.getFreePsram(), chipReading(now),
                       {int8_t(last.cpu[0]), int8_t(last.cpu[1])}}, last.peakUs);
  }
}

void append(JsonObject monitor) {
  const auto now = esp_timer_get_time();
  const auto temperature = chipReading(now);
  if (recorder()) recorder()->append(monitor);
  else monitor["log_revision"] = nullptr;
  const auto age = now - windowStartUs;
  const bool fresh = last.durationMs && age <= 2 * WindowUs;
  auto cpu = monitor["cpu_pct"].to<JsonArray>();
  for (int pct : last.cpu) {
    if (fresh && pct >= 0) cpu.add(pct);
    else cpu.add(nullptr);
  }
  if (fresh) {
    monitor["sample_id"] = last.id;
    monitor["sample_ms"] = last.durationMs;
    monitor["sample_age_ms"] = uint32_t(age / 1000);
    monitor["loop_peak_us"] = last.peakUs;
  } else {
    monitor["sample_id"] = nullptr;
    monitor["sample_ms"] = nullptr;
    monitor["sample_age_ms"] = nullptr;
    monitor["loop_peak_us"] = nullptr;
  }
  if (temperature != INT16_MIN)
    monitor["chip_c"] = temperature / 10.0;
  else
    monitor["chip_c"] = nullptr;
}
}  // namespace founderMonitor
