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
  assert(!doc.overflowed() && !doc["log_revision"].isUnbound());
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

static JsonDocument history() {
  String output;
  assert(founderMonitor::historyJson(output, "grova-test", "aabbccddeeff0011") == 200);
  JsonDocument doc;
  assert(!deserializeJson(doc, output.c_str()) && output.length() <= 16384);
  assert(doc["cube_id"] == "grova-test" && doc["boot_session_id"] == "aabbccddeeff0011");
  return doc;
}

static void autonomousHistory() {
  using namespace founderMonitor;
  // Exercise the production loop for an entire day without opening a dashboard.
  for (unsigned i = 0; i < 28800; ++i) {
    simulatedTimerOffsetUs += 3000000;
    recordLoop(800);
  }
  auto doc = history();
  assert(doc["rows"].size() == 288 && doc["revision"] == 289);
  assert(doc["rows"][0][0] == 303 && doc["rows"][287][0] == 86403);
  assert(doc["rows"][0][1].isNull() && doc["rows"][0][3].isNull() && doc["incident"].isNull());
  assert(doc["rows"][0][4] == ESP.getFreeHeap() && doc["rows"][0][5] == ESP.getFreePsram());
  auto& log = *recorder();
  Point high{86420, 200000, 6291456, 750, {90, 95}};
  for (int i = 0; i < 2; ++i) {
    log.observe(high, 750000);
    high.up += 3;
  }
  log.interrupted();
  for (int i = 0; i < 2; ++i) {
    log.observe(high, 750000);
    high.up += 3;
  }
  assert(history()["incident"].isNull());
  log.observe(high, 750000);
  doc = history();
  assert(doc["incident"]["flags"] == (Log::Cpu0 | Log::Cpu1 | Log::Peak | Log::Chip));
  assert(doc["incident"]["peak_us"] == 750000 && doc["incident"]["before"].size() == 7);
  assert(doc["incident"]["sample"][0] == high.up);
  high.up += 3;
  log.observe(high, 800000);
  assert(history()["revision"] == 290); // Same episode, keep the onset.

  Point point{172900, 200000, 6291456, -400, {0, 80}};
  for (unsigned i = 0; i < 7; ++i) {
    log.observe(point, 5000);
    point.up += 300;
    point.heap -= 3200;
    point.psram -= 32000;
  }
  doc = history();
  assert(doc["rows"].size() == 7 && doc["rows"][6][3] == -400);
  assert(doc["incident"]["flags"] == (Log::HeapTrend | Log::PsramTrend));
  assert(status()["log_warnings"] == (Log::HeapTrend | Log::PsramTrend));
  assert(doc["incident"]["before"][0][0] == 172900);
  point.heap = 200000;
  point.psram = 6291456;
  log.observe(point, 1000);
  assert(status()["log_warnings"] == 0);
  assert(history()["incident"]["flags"] == (Log::HeapTrend | Log::PsramTrend));
  point.up += 3;
  point.heap = 128 * 1024 - 1;
  point.psram = 512 * 1024 - 1;
  log.observe(point, 1000);
  assert(status()["log_warnings"] == (Log::Heap | Log::Psram));
  assert(history()["incident"]["sample"][0] == point.up);

  String output;
  const auto fail = [&] {
    assert(historyJson(output, "grova-test", "aabbccddeeff0011") == 503 && !output.length());
  };
  testString::reserveLimit = 0;
  fail();
  testString::reserveLimit = testString::NoLimit;
  testString::appendLimit = 128;
  fail();
  testString::appendLimit = testString::NoLimit;
  testString::afterConcat = [] { simulatedTimerOffsetUs += 5000; };
  fail();
  testString::afterConcat = nullptr;
  assert(history()["rows"].size() == 8 && testExternalAttempts == 1);
}

int main(int argc, char**) {
  using namespace founderMonitor;
  static_assert(Group == TIMER_GROUP_0 && Timer == TIMER_1, "Do not touch the cutoff timer");
  testTasks::defer = true;
  testTimer::fail = testTasks::reject = argc > 1;
  if (argc > 1) testExternalBlockLimit = 0;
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
    assert(!recorder() && doc["log_revision"].isNull() && testExternalAttempts == 1);
    String output;
    assert(historyJson(output, "grova-test", "aabbccddeeff0011") == 503 && !output.length());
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
  autonomousHistory();
}
