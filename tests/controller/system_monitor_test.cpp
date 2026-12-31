#include <Arduino.h>
#include <driver/timer.h>
#include <esp_timer.h>
#include <freertos/task.h>
#include <cassert>

unsigned long millis() { return 0; }

constexpr int TIMER_GROUP_0 = 0, TIMER_1 = 1;
using TaskHandle_t = const int*;
static int idleTask[2], work;
static TaskHandle_t current[2];
static TaskHandle_t xTaskGetIdleTaskHandleForCPU(unsigned core) { return &idleTask[core]; }
static TaskHandle_t xTaskGetCurrentTaskHandleForCPU(unsigned core) { return current[core]; }
static int xTaskCreatePinnedToCore(void (*fn)(void*), const char* name, unsigned bytes, void* arg,
                                   unsigned priority, void* handle, unsigned core) {
  assert(core == 0 && priority == 1 && bytes >= 3072);
  return xTaskCreate(fn, name, bytes, arg, priority, handle);
}
struct Sleep {};
static void vTaskDelay(unsigned ticks) {
  assert(ticks == 5000);
  throw Sleep{};
}

// Exercise the real timer callback, task and serializer with deterministic peripherals.
#include "controller/system_monitor.cpp"

static JsonDocument status() {
  JsonDocument doc;
  founderMonitor::append(doc.to<JsonObject>());
  assert(!doc.overflowed() && doc.size() == 6);
  assert(doc["cpu_pct"].size() == 2);
  return doc;
}

static void unavailable(const JsonDocument& doc) {
  assert(doc["cpu_pct"][0].isNull() && doc["cpu_pct"][1].isNull());
  assert(doc["sample_id"].isNull() && doc["sample_ms"].isNull());
  assert(doc["sample_age_ms"].isNull() && doc["loop_peak_us"].isNull());
}

static void measure(float celsius, int code = ESP_OK) {
  testTemperature::celsius = celsius;
  testTemperature::readResult = code;
  try {
    testTasks::pending(nullptr);
    assert(false);
  } catch (const Sleep&) {
  }
}

int main(int argc, char**) {
  using namespace founderMonitor;
  static_assert(Group == TIMER_GROUP_0 && Timer == TIMER_1, "Do not touch the cutoff timer");
  testTasks::defer = true;
  testTimer::fail = testTasks::reject = argc > 1;
  begin();
  begin();
  unavailable(status());
  if (testTimer::fail) {
    assert(!testTimer::callback && !testTasks::pending);
    simulatedTimerOffsetUs = 3000000;
    recordLoop(72);
    const auto doc = status();
    assert(doc["cpu_pct"][0].isNull() && doc["cpu_pct"][1].isNull() && doc["chip_c"].isNull());
    assert(doc["loop_peak_us"] == 72 && doc["sample_id"] == 1);
    return 0;
  }
  assert(testTimer::callback && testTasks::pending && testTasks::starts == 1);
  assert(status()["chip_c"].isNull() && testTemperature::reads == 0);
  testTemperature::configResult = -1;
  testTasks::pending(nullptr);
  testTemperature::configResult = 0;
  testTemperature::startResult = -1;
  testTasks::pending(nullptr);
  assert(testTasks::deletes == 2 && testTemperature::reads == 0);
  testTemperature::startResult = 0;
  measure(-40);
  assert(status()["chip_c"] == -40);
  measure(125);
  assert(status()["chip_c"] == 125);
  for (float invalid : {NAN, INFINITY, -40.5f, 125.5f}) {
    measure(invalid);
    assert(status()["chip_c"].isNull());
  }
  measure(42, -1);
  assert(status()["chip_c"].isNull());
  measure(42.74f);

  // Both active and idle counters can wrap during an otherwise normal window.
  ticks[0][0] = previous[0][0] = ticks[1][1] = previous[1][1] = UINT32_MAX - 100;
  for (unsigned i = 0; i < 768; ++i) {
    current[0] = i < 192 ? &work : &idleTask[0];
    current[1] = i < 512 ? &work : &idleTask[1];
    testTimer::fire();
  }
  simulatedTimerOffsetUs = 2999999;
  recordLoop(7312);
  unavailable(status());
  ++simulatedTimerOffsetUs;
  recordLoop(125);
  const auto first = status();
  assert(first["cpu_pct"][0] == 25 && first["cpu_pct"][1] == 67);
  assert(first["sample_id"] == 1 && first["sample_ms"] == 3000 && first["sample_age_ms"] == 0);
  assert(first["loop_peak_us"] == 7312 && first["chip_c"] == 42.7);
  simulatedTimerOffsetUs += 321000;
  assert(status()["sample_id"] == 1 && status()["sample_age_ms"] == 321);

  current[1] = &work;
  for (unsigned i = 0; i < 768; ++i) testTimer::fire();
  simulatedTimerOffsetUs = 6005000;
  recordLoop(200);
  const auto second = status();
  assert(second["cpu_pct"][0] == 0 && second["cpu_pct"][1] == 100);
  assert(second["sample_id"] == 2 && second["sample_ms"] == 3005 && second["loop_peak_us"] == 200);
  testTimer::fire();
  simulatedTimerOffsetUs += 3000000;
  recordLoop(250);
  assert(status()["cpu_pct"][1].isNull() && status()["loop_peak_us"] == 250);
  simulatedTimerOffsetUs += 6000001;
  unavailable(status());
  assert(status()["chip_c"].isNull());
  recordLoop(300);
  unavailable(status());
  assert(testTemperature::reads == 8);  // HTTP status reads did not sample the chip.
}
