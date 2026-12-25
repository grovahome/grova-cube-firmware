#pragma once

#include <algorithm>
#include <array>
#include <chrono>

// Each request goes through the production HTTP parser, history renderer and
// sender. The host uses in-memory sockets and the fixture's captured outputs.
static void requestLiveHistory() {
  testSocket::sent.clear();
  testSocket::input[1] = "GET /api/v1/history HTTP/1.1\r\nHost: cube\r\n\r\n";
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(testSocket::input[1].empty() && testWeb::started->code == 200);
}

static void measureHistoryRequests(bool wide) {
  founderHistory::begin();
  founderDevices::historyCapacityFixture = true;
  founderDevices::ordinaryHistoryValues = !wide;
  for (unsigned i = 0; i < founderHistory::Capacity; ++i) {
    nowMs += founderHistory::IntervalMs;
    founderHistory::loop();
  }
  founderDevices::historyCapacityFixture = false;
  founderDevices::ordinaryHistoryValues = false;
  testString::largestReserve = 0;
  requestLiveHistory();  // Warm up allocations outside the measured interval.
  const auto reserve = testString::largestReserve;
  const auto body = testWeb::started->body;
  JsonDocument history;
  assert(!deserializeJson(history, body));
  assert(history["samples"].size() == founderHistory::Capacity && history["series"].size() == founderHistory::MaxSeries);
  assert(body.length() <= reserve && reserve <= 384 * 1024);
  // The same complete ordinary response previously reserved 110208 bytes.
  if (!wide) assert(reserve <= 86 * 1024);

  // Report host timings, never gate CI on CPU speed or process scheduling.
  using Clock = std::chrono::steady_clock;
  std::array<int64_t, 21> elapsed{};
  for (auto& duration : elapsed) {
    const auto start = Clock::now();
    requestLiveHistory();
    duration = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
    const auto split = testSocket::sent.find("\r\n\r\n");
    assert(split != std::string::npos && testSocket::sent.compare(split + 4, std::string::npos, body.c_str()) == 0);
  }
  std::sort(elapsed.begin(), elapsed.end());
  std::cout << "Host history " << (wide ? "wide" : "ordinary") << " " << elapsed.size() << " requests, "
            << body.length() << " bytes, largest reserve " << reserve << ", p50 " << elapsed[10]
            << " us, p95 " << elapsed[19] << " us, max " << elapsed.back() << " us\n";
}

static void checkHistoryStopLatency() {
  assert(run(rebootConfig));
  founderWeb::begin();
  measureHistoryRequests(false);
  measureHistoryRequests(true);

  // A 100 ms pulse expires during rendering. A 300 ms pulse expires during
  // the blocked send. A separate continuous load needs the queued stop.
  for (const unsigned pulseMs : {100U, 300U}) {
    assert(founderApp::setRest(false));
    assert(run(R"({"cmd":"set_device","id":"dev2","percent":70})"));
    const auto pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":)" + std::to_string(pulseMs) +
                       R"(,"event_id":"latency-)" + std::to_string(pulseMs) + R"("})";
    assert(run(pulse.c_str()) && gpio[founder::OUT5_1] == HIGH);
    static uint32_t started;
    started = nowMs;
    tickDuringDelay = true;
    testSocket::secondSent.clear();
    testSocket::input[2] = controlPost(R"({"cmd":"stop_all"})");
    testString::afterConcat = [] {
      if (nowMs == started) testWeb::nextClient = 2;
      if (nowMs - started < 200) delay(1);  // 200 ms of injected work across JSON fragments.
    };
    testSocket::onSend = [](size_t length) {
      if (testSocket::sent.empty()) return int(length);  // Header accepted, body blocked.
      errno = EAGAIN;
      return -1;
    };
    requestLiveHistory();
    testSocket::onSend = nullptr;
    testString::afterConcat = nullptr;
    tickDuringDelay = false;
    assert(gpio[founder::OUT5_1] == LOW && testSocket::secondSent.empty());
    founderWeb::loop();
    const auto elapsed = nowMs - started;
    assert(elapsed <= 450 && testSocket::secondSent.find("HTTP/1.1 200") == 0);
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 && founderOutputs::applied(3) == 0);
    const auto report = statusJson();
    const auto live = report["history_http_timing"]["live"];
    assert(live["last_build_us"] == 200000 && live["last_send_us"] <= 250000);
    assert(live["send_failure_count"] == (pulseMs == 100 ? 1 : 2));
    assert(report["timed_digital_cutoff"]["max_lag_us"] == 0);
    assert(report["outputs"][1]["commanded_usage_since_boot"]["on_ms"] == (pulseMs == 100 ? 100 : 400));
    std::cout << "Simulated history stall, queued stop served in " << elapsed << " ms, "
              << pulseMs << " ms pump pulse cut off independently with zero simulated lag\n";
  }
}
