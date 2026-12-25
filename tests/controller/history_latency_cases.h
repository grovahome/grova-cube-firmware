#pragma once

#include <algorithm>
#include <array>
#include <chrono>

// Each request goes through the production HTTP parser, history renderer and
// sender. The host uses in-memory sockets and the fixture's captured outputs.
static void requestLiveHistory(bool drain = true) {
  testSocket::sent.clear();
  testSocket::input[1] = "GET /api/v1/history HTTP/1.1\r\nHost: cube\r\n\r\n";
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(testSocket::input[1].empty() && testWeb::started->code == 200);
  if (drain) finishHistoryRead(*testWeb::started);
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

  // A pulse ending during the build still relies on the timer. A longer
  // pulse now stops early, as soon as the queued command can be served.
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
      if (nowMs - started < 200) delay(1);
    };
    testSocket::onSend = [](size_t length) {
      if (testSocket::sent.empty()) return int(length);
      errno = EAGAIN;
      return -1;
    };
    requestLiveHistory(false);
    testString::afterConcat = nullptr;
    assert(nowMs - started == 200 && testSocket::secondSent.empty());
    assert(gpio[founder::OUT5_1] == (pulseMs == 100 ? LOW : HIGH));
    founderWeb::loop();
    const auto elapsed = nowMs - started;
    assert(elapsed == 200 && testSocket::secondSent.find("HTTP/1.1 200") == 0);
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 && founderOutputs::applied(3) == 0);
    assert(gpio[founder::OUT5_1] == LOW);
    delay(250);
    founderWeb::loop();
    tickDuringDelay = false;
    testSocket::onSend = nullptr;
    const auto report = statusJson();
    const auto live = report["history_http_timing"]["live"];
    assert(live["last_build_us"] == 200000 && live["last_send_us"] == 250000);
    assert(live["send_failure_count"] == (pulseMs == 100 ? 1 : 2));
    assert(report["timed_digital_cutoff"]["max_lag_us"] == 0);
    assert(report["outputs"][1]["commanded_usage_since_boot"]["on_ms"] == (pulseMs == 100 ? 100 : 300));
    std::cout << "Simulated history stall, queued stop served in " << elapsed << " ms, "
              << pulseMs << " ms pulse ended at " << std::min(200U, pulseMs) << " ms\n";
  }

  // With no stop request the timer must still expire during a blocked send.
  assert(founderApp::setRest(false));
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":300,"event_id":"timer-alone"})"));
  tickDuringDelay = true;
  delay(200);
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  requestLiveHistory(false);
  assert(testSocket::sent.empty());
  delay(99);
  founderWeb::loop();
  assert(gpio[founder::OUT5_1] == HIGH);
  delay(1);
  assert(gpio[founder::OUT5_1] == LOW);
  tickDuringDelay = false;
  assert(statusJson()["timed_digital_cutoff"]["max_lag_us"] == 0);
  testSocket::onSend = nullptr;
  founderWeb::loop();  // The previously blocked header can now be sent.
  finishHistoryRead(*testWeb::started);
  assert(founderApp::setRest(true));

  // Retain one complete snapshot and yield on short writes or a stalled
  // header. A second history read must not allocate another response.
  requestLiveHistory();
  const auto reference = testSocket::sent;
  const auto before = statusJson()["history_http_timing"]["live"]["response_count"].as<unsigned>();
  testSocket::attempts = 0;
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts == 1) return 3;
    if (testSocket::attempts == 2) { errno = EINTR; return -1; }
    if (testSocket::attempts == 3) return int(length);
    if (testSocket::attempts == 4) return 7;
    errno = EAGAIN;
    return -1;
  };
  requestLiveHistory(false);
  assert(testSocket::attempts == 2 && testSocket::sent.size() == 3);
  testString::largestReserve = 0;
  testSocket::secondSent.clear();
  testSocket::input[2] = "GET /api/v1/history/daily HTTP/1.1\r\nHost: cube\r\n\r\n";
  testWeb::nextClient = 2;
  founderWeb::loop();
  assert(testSocket::sent.size() == reference.find("\r\n\r\n") + 4 + 7);
  assert(testSocket::secondSent.find("HTTP/1.1 503") == 0);
  assert(testSocket::secondSent.find("HISTORY_BUSY") != std::string::npos);
  assert(testWeb::started->responseHeaders.at("Retry-After") == "1");
  assert(testString::largestReserve < 4096);
  assert(statusJson()["history_http_timing"]["live"]["response_count"] == before);
  testSocket::input[3] = "GET /api/v1/history HTTP/1.1\r\nHost: cube\r\n\r\n";
  testWeb::nextClient = 3;
  testSocket::onThirdSend = [](size_t) { errno = EAGAIN; return -1; };
  const auto start = nowMs;
  founderWeb::loop();
  assert(nowMs == start && testSocket::thirdSent.empty());
  testSocket::onThirdSend = nullptr;
  testSocket::onSend = nullptr;
  for (unsigned pass = 0; testSocket::sent.size() < reference.size() && pass < 16; ++pass) {
    const auto attempts = testSocket::attempts;
    founderWeb::loop();
    assert(testSocket::attempts - attempts <= 4);
  }
  assert(testSocket::sent == reference);
  auto report = statusJson();
  const auto live = report["history_http_timing"]["live"];
  assert(live["response_count"] == before + 2 && live["send_failure_count"] == 3);
  assert(live["unavailable_count"] == 1 && live["last_status"] == 200);
  assert(report["history_http_timing"]["daily"]["unavailable_count"] == 1);
  for (int error : {0, EPIPE}) {
    testSocket::onSend = error ? +[](size_t) { errno = EPIPE; return -1; } : +[](size_t) { return 0; };
    requestLiveHistory(false);
    testSocket::onSend = nullptr;
    requestLiveHistory();
    assert(testSocket::sent == reference);
  }
  assert(statusJson()["history_http_timing"]["live"]["send_failure_count"] == 5);
  std::cout << "History partial writes, busy peer, independent timer, byte-exact retry and disconnects passed\n";

  // Model the pinned S3 TCP send buffer and the main loop's 5 ms delay.
  // Even a progressing peer needs over 250 ms for a full wide response.
  requestLiveHistory();
  const auto wide = testSocket::sent;
  static size_t window;
  window = 5760;
  testSocket::onSend = [](size_t count) {
    if (!window) { errno = EAGAIN; return -1; }
    const size_t accepted = std::min(window, count);
    window -= accepted;
    return int(accepted);
  };
  const uint32_t transferStart = nowMs;
  requestLiveHistory(false);
  for (unsigned pass = 0; pass < 200 && testSocket::sent.size() < wide.size(); ++pass) {
    nowMs += 5;
    window = 5760;
    founderWeb::loop();
  }
  const auto elapsed = uint32_t(nowMs) - transferStart;
  assert(elapsed > 250 && elapsed < 1000 && testSocket::sent == wide);
  assert(statusJson()["history_http_timing"]["live"]["last_send_us"] == elapsed * 1000);
  std::cout << "History " << wide.size() << " wire bytes in " << elapsed
            << " simulated ms with a 5760-byte window passed\n";

  // A peer accepting one byte at a time cannot keep the slot indefinitely.
  nowMs = UINT32_MAX - 500;
  window = 1;
  requestLiveHistory(false);
  for (unsigned pass = 1; pass <= 10; ++pass) {
    nowMs += 100;
    window = 1;
    founderWeb::loop();
    assert(testSocket::sent.size() == std::min(pass + 1, 10U));
  }
  testSocket::onSend = nullptr;
  const auto expired = statusJson();
  assert(expired["history_http_timing"]["live"]["last_send_us"] == 1000000);
  assert(expired["history_http_timing"]["live"]["send_failure_count"] == 6);
  requestLiveHistory();
  std::cout << "History absolute timeout across clock wrap and slot reuse passed\n";
}
