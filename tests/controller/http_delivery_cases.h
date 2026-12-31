#pragma once

#include <algorithm>
#include <array>
#include <chrono>

static size_t dashboardBodySteps(size_t bytes, size_t chunk = 16 * 1024) {
  return (bytes + chunk - 1) / chunk;
}

static void checkDashboardTransfer(int argc, char** argv) {
  assert(argc == 4 || argc == 5);
  founderWeb::begin();
  auto& server = *testWeb::started;
  std::string page;
  const auto reserved = testExternalBlocks;
  constexpr size_t PartialWrite = 4096;
  constexpr size_t WritesAfterEagain = 3;
  const auto fetch = [&](const char* offer) {
    const auto calls = testDecodeCalls;
    testSocket::sent.clear();
    testSocket::attempts = 0;
    server.requestHeaders["Accept-Encoding"] = offer;
    server.request("/", HTTP_GET);
    assert(server.code == 200 && testSocket::attempts == 0);
    const auto length = std::stoul(server.responseHeaders.at("Content-Length").c_str());
    checkPageProtection(server);
    assert(server.responseHeaders.at("Vary") == "Accept-Encoding");
    assert(server.responseHeaders.at("Content-Type") == "text/html; charset=utf-8");
    // The slowest client needs one header write and a partial write per
    // body chunk, with EAGAIN before each group of successful writes.
    const size_t writes = 1 + dashboardBodySteps(length, PartialWrite);
    const size_t retries = (writes + WritesAfterEagain - 1) / WritesAfterEagain;
    for (size_t i = 0; i < writes + retries; ++i) {
      const auto attempts = testSocket::attempts;
      const auto sent = testSocket::sent.size();
      founderWeb::loop();
      if (testSocket::attempts == attempts) break;
      assert(testSocket::attempts == attempts + 1 && testSocket::sent.size() - sent <= 16 * 1024);
    }
    const auto end = testSocket::sent.find("\r\n\r\n");
    assert(end != std::string::npos);
    page = testSocket::sent.substr(end + 4);
    assert(page.size() == length);
    assert(testExternalBlocks == reserved);
    const auto windows = server.responseHeaders.count("Content-Encoding") ? 0 : dashboardBodySteps(length);
    assert(testDecodeCalls - calls == windows);  // No re-inflate on a partial write or retry.
  };
  for (const char* offer : {"", "br", "*", "gzip;q=0", "x-gzip2", "gzip, br;q=0.5"}) {
    fetch(offer);
    assert(!server.responseHeaders.count("Content-Encoding") && page.find("<!doctype html>") != std::string::npos);
  }
  const auto identity = page;
  assert(std::ofstream(argv[2], std::ios::binary).write(page.data(), page.size()));
  for (const char* offer : {"gzip", "br, GZip, deflate"}) {
    fetch(offer);
    assert(server.responseHeaders.at("Content-Encoding") == "gzip" && page.size() < identity.size());
  }
  const auto gzip = page;
  assert(std::ofstream(argv[3], std::ios::binary).write(page.data(), page.size()));
  if (argc == 5) {
    const auto end = testSocket::sent.find("\r\n\r\n");
    assert(end != std::string::npos);
    assert(std::ofstream(argv[4], std::ios::binary).write(testSocket::sent.data(), end + 4));
  }
  testSocket::onSend = [](size_t length) {
    simulatedTimerOffsetUs += 37;
    if (testSocket::attempts % (WritesAfterEagain + 1) == 1) {
      errno = EAGAIN;
      return -1;
    }
    return int(std::min(length, size_t(PartialWrite)));
  };
  fetch("gzip");
  assert(page == gzip);
  fetch("identity");
  assert(page == identity);
  testSocket::onSend = nullptr;
  nowMs = UINT32_MAX - 100;
  const uint32_t started = nowMs;
  server.request("/", HTTP_GET);
  founderWeb::loop();
  server.clientSocket = 2;
  server.requestHeaders["Accept-Encoding"] = "gzip";
  server.request("/", HTTP_GET);
  assert(server.code == 200);
  assert(statusJson()["dashboard_http_timing"]["active"] == 2);
  server.clientSocket = 1;
  server.request("/", HTTP_GET);
  assert(server.code == 503 && server.responseHeaders.at("Retry-After") == "1");
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200);
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  // Two alternating sockets, one header step and one step per 16 KiB of payload.
  const size_t rounds = 1 + dashboardBodySteps(gzip.size());
  for (size_t i = 0; i < 2 * rounds; ++i) {
    const auto before = testSocket::attempts;
    founderWeb::loop();
    assert(testSocket::attempts == before + 1);
  }
  const auto split = testSocket::secondSent.find("\r\n\r\n");
  assert(split != std::string::npos && testSocket::secondSent.substr(split + 4) == gzip);
  nowMs = started + 4999U;
  const auto attempts = testSocket::attempts;
  founderWeb::loop();
  assert(testSocket::attempts == attempts + 1 && uint32_t(nowMs) - started == 4999);
  nowMs = started + 5000U;
  founderWeb::loop();
  assert(testSocket::attempts == attempts + 1);
  testSocket::onSend = [](size_t) { errno = EPIPE; return -1; };
  server.request("/", HTTP_GET);
  assert(server.code == 200);
  founderWeb::loop();
  testSocket::onSend = nullptr;
  fetch("gzip");
  assert(page == gzip);
  // Fragment the header separately from the body. An interrupt must not
  // duplicate its first bytes or advance the payload offset.
  const std::string complete = testSocket::sent;
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts == 1) return 3;
    if (testSocket::attempts == 2) { errno = EINTR; return -1; }
    return int(length);
  };
  fetch("gzip");
  assert(testSocket::sent == complete);

  // A closed peer after a partial body frees the slot without a retry
  // or a spurious completion. The next client gets a fresh header.
  testSocket::sent.clear();
  testSocket::attempts = 0;
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts == 1) return int(length);
    return testSocket::attempts == 2 ? 7 : 0;
  };
  server.requestHeaders["Accept-Encoding"] = "gzip";
  server.request("/", HTTP_GET);
  for (unsigned i = 0; i < 4; ++i) founderWeb::loop();
  assert(testSocket::attempts == 3);
  assert(testSocket::sent == complete.substr(0, complete.find("\r\n\r\n") + 4 + 7));
  assert(statusJson()["dashboard_http_timing"]["active"] == 0);
  testSocket::onSend = nullptr;
  fetch("gzip");
  assert(testSocket::sent == complete);
  const auto report = statusJson();
  const auto timing = report["dashboard_http_timing"];
  assert(timing["active"] == 0 && timing["completed"] == 14);
  assert(timing["timeouts"] == 1 && timing["busy"] == 1 && timing["errors"] == 2);
  assert(timing["max_step_us"] == 37 && timing["max_elapsed_ms"] == 5000);
  const auto mqtt = founderApp::status(founderApp::StatusView::Mqtt);
  assert(mqtt.length() && !strstr(mqtt.c_str(), "dashboard_http_timing"));
  // Memory pressure cannot strand an identity reader, consume a gzip slot
  // or silently deliver compressed bytes to a client that cannot decode them.
  testExternalBlockLimit = reserved;
  server.requestHeaders["Accept-Encoding"] = "gzip;q=0";
  server.request("/", HTTP_GET);
  assert(server.code == 503 && !server.responseHeaders.count("Content-Encoding"));
  assert(founderWeb::dashboardTiming().active == 0 && testExternalBlocks == reserved);
  fetch("gzip");
  assert(page == gzip);
  testExternalBlockLimit = std::numeric_limits<unsigned>::max();
  testDecodeFailure = true;
  server.requestHeaders["Accept-Encoding"] = "";
  server.request("/", HTTP_GET);
  assert(server.code == 200 && testExternalBlocks == reserved + 1);
  founderWeb::loop();
  founderWeb::loop();
  assert(founderWeb::dashboardTiming().active == 0 && testExternalBlocks == reserved);
  assert(founderWeb::dashboardTiming().errors == 3);
  testDecodeFailure = false;
  fetch("identity");
  assert(page == identity);
  setupPortalActive = true;
  server.localAddress = 2;
  server.request("/", HTTP_GET);
  assert(server.code == 200 && server.usedSendP && !server.responseHeaders.count("Content-Encoding"));
}

// Two independent identity decoders and a third client asking for live
// status. Model a 5 ms poll interval, partial writes and a congested peer.
// Report wall time separately so runner scheduling cannot break the gate.
static void checkDashboardLoad() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const unsigned reserved = testExternalBlocks;
  constexpr unsigned Cycles = 16, Reads = 8;
  std::array<uint64_t, Cycles * Reads> wallUs{};
  unsigned maxMs = 0, maxRetained = 0;
  testSocket::onSend = [](size_t size) {
    static unsigned attempts = 0;
    if (++attempts % 5 == 0) { errno = EAGAIN; return -1; }
    return int(std::min(size, size_t(4096)));
  };
  for (unsigned cycle = 0; cycle < Cycles; ++cycle) {
    testSocket::sent.clear();
    testSocket::secondSent.clear();
    for (unsigned client : {1U, 2U}) {
      server.clientSocket = client;
      server.requestHeaders["Accept-Encoding"] = "identity";
      server.request("/", HTTP_GET);
      assert(server.code == 200 && testExternalBlocks == reserved + client);
    }
    const auto length = std::stoul(server.responseHeaders.at("Content-Length").c_str());
    for (unsigned read = 0; read < Reads; ++read) {
      assert(founderWeb::dashboardTiming().active == 2);
      testSocket::thirdSent.clear();
      testSocket::input[3] = "GET /api/v1/status HTTP/1.1\r\nHost: cube\r\n\r\n";
      testWeb::nextClient = 3;
      auto queued = nowMs;
      auto start = std::chrono::steady_clock::now();
      do {
        nowMs += 5;
        founderWeb::loop();
        assert(nowMs - queued <= 250);
      } while (testSocket::thirdSent.empty());
      wallUs[cycle * Reads + read] = std::chrono::duration_cast<std::chrono::microseconds>(
          std::chrono::steady_clock::now() - start).count();
      maxMs = std::max(maxMs, unsigned(nowMs - queued));
      assert(testSocket::thirdSent.find("HTTP/1.1 200") == 0);
      JsonDocument response;
      assert(!deserializeJson(response, server.body) && response["dashboard_http_timing"]["active"] == 2);
      for (unsigned step = 0; step < 8; ++step) { nowMs += 5; founderWeb::loop(); }
    }
    while (founderWeb::dashboardTiming().active) { nowMs += 5; founderWeb::loop(); }
    const auto split = testSocket::sent.find("\r\n\r\n");
    assert(split != std::string::npos && testSocket::sent.size() == split + 4 + length);
    assert(testSocket::sent == testSocket::secondSent);
    assert(founderWeb::dashboardTiming().completed == 2 * (cycle + 1));
    assert(testExternalBlocks >= reserved);
    maxRetained = std::max(maxRetained, testExternalBlocks - reserved);
  }
  testSocket::onSend = nullptr;
  std::sort(wallUs.begin(), wallUs.end());
  std::cout << "{\"dashboard_downloads\":" << founderWeb::dashboardTiming().completed
            << ",\"status_requests\":" << wallUs.size()
            << ",\"status_simulated_max_ms\":" << maxMs
            << ",\"status_host_p95_us\":" << wallUs[(95 * wallUs.size() + 99) / 100 - 1]
            << ",\"retained_external_blocks\":" << maxRetained << "}\n";
  assert(maxRetained == 0);
}

static void checkHttpIngress(const char* mode) {
  const unsigned initial = testExternalBlocks;
  const bool internal = !strcmp(mode, "--http-ingress-internal");
  if (internal) testExternalBlockLimit = initial;
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
  assert(founderApp::setRest(false));
  nowMs = 600000;
  founderWeb::begin();
  auto& server = *testWeb::started;
  const std::string header = "POST /api/v1/control HTTP/1.1\r\nHost: cube\r\nContent-Type: application/json\r\n";
  const std::string get = "GET /api/v1/status HTTP/1.1\r\nHost: cube\r\n\r\n";
  const std::string command = R"({"cmd":"set_rest_mode","enabled":true})";
  const auto post = [&](const std::string& extra, const std::string& body) {
    return header + extra + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  };
  const auto step = [](int client = -1) {
    assert(testWeb::nextClient == -1);
    const auto before = nowMs;
    const auto reads = testSocket::receives;
    testWeb::nextClient = client;
    founderWeb::loop();
    assert(testSocket::receives - reads <= 1 && nowMs == before);
  };
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"ingress"})"));
  const auto before = testNvs::data;
  const auto full = post("", command);
  testSocket::input[1] = full.substr(0, full.size() - 1);
  step(1);
  assert(!restMode_isEnabled() && testSocket::sent.empty());
  testSocket::input[2] = get;
  step(2);
  assert(server.code == 200 && testSocket::secondSent.find("HTTP/1.1 200") == 0);
  JsonDocument overlap;
  assert(!deserializeJson(overlap, server.body));
  assert(overlap["http_input"]["active"] == 1 && overlap["http_input"]["max_active"] == 2 &&
         overlap["http_input"]["complete"] == 1);
  for (unsigned tick = 1; tick <= 120; ++tick) {
    ++nowMs;
    step();
    testTimer::fire();
    assert(gpio[founder::OUT5_1] == (tick < 100 ? HIGH : LOW));
  }
  testSocket::input[1] = "}";
  nowMs = 605000;
  step();
  assert(!restMode_isEnabled() && testSocket::sent.empty() && testSocket::input[1] == "}");
  assert(testNvs::data == before && highWrites[founder::OUT5_1] == 1);

  // An idle peer and a peer sending one byte at a time share the same
  // absolute lifetime, even across the millisecond counter rollover.
  nowMs = UINT32_MAX - 1000;
  testSocket::input[1] = "P";
  step(1);
  step(2);
  for (unsigned i = 1; i < 5; ++i) {
    nowMs = uint32_t(nowMs + 1000);
    testSocket::input[1] = "O";
    step();
    step();
  }
  nowMs = uint32_t(nowMs + 1000);
  testSocket::input[2] = get;
  step();
  step();
  assert(testSocket::input[2] == get && testSocket::sent.empty());
  testSocket::input[2].clear();

  const auto single = [&](const std::string& wire, int code) {
    testSocket::sent.clear();
    testSocket::input[1] = wire;
    step(1);
    while (!testSocket::input[1].empty()) {
      const auto remaining = testSocket::input[1].size();
      step();
      assert(testSocket::input[1].size() < remaining);
    }
    assert(testSocket::sent.find("HTTP/1.1 " + std::to_string(code)) == 0);
  };
  single(header + "Content-Length: 16385\r\n\r\n", 400);
  assert(testSocket::sent.find("REQUEST_BODY_TOO_LARGE") != std::string::npos);
  single(post("Origin: http://other\r\n", command), 403);
  single(post("Sec-Fetch-Site: cross-site\r\n", command), 403);
  single(post("Origin: http://cube\r\norigin: http://other\r\n", command), 400);
  single(post("Transfer-Encoding: chunked\r\n", command), 400);
  for (int error : {0, ECONNRESET}) {
    testSocket::sent.clear();
    testSocket::input[1] = full.substr(0, full.size() - 1);
    step(1);
    testSocket::readError[1] = error;
    step();
    assert(testSocket::sent.empty());
  }
  testSocket::readError[1] = EAGAIN;
  assert(testNvs::data == before && !restMode_isEnabled());
  const auto large = command + std::string(16384 - command.size(), ' ');
  single(post("Origin: http://CUBE:80\r\n", large), 200);
  assert(restMode_isEnabled());
  single(get, 200);
  assert(!server.hasHeader("Origin") && !server.hasHeader("Content-Type") && !server.args());
  single("GET /api/v1/history?source=SHT4x%40ch3%2F0x44&signal=climate.temperature_c HTTP/1.0\r\n\r\n", 200);
  assert(server.arg("source") == "SHT4x@ch3/0x44");
  assert(testExternalBlocks == initial + (internal ? 0 : 2));
  const auto local = statusJson();
  const auto input = local["http_input"];
  assert(input["slots"] == 2 && input["external_slots"] == (internal ? 0 : 2));
  assert(input["active"] == 0 && input["max_active"] == 2);
  assert(input["complete"] == 6 && input["rejected"] == 3 && input["idle"] == 1);
  assert(input["timeouts"] == 2 && input["disconnected"] == 1 && input["errors"] == 1);
  assert(input["max_elapsed_ms"] == 5000 && input["max_step_us"] == 0);
  const auto mqtt = founderApp::status(founderApp::StatusView::Mqtt);
  assert(mqtt.length() && !strstr(mqtt.c_str(), "http_input"));
  const auto protectedSettings = testNvs::data;
  const auto protectedOutputs = outputDriverWrites;
  const std::string target = founderApp::deviceId();
  assert(!target.empty());
  const std::string pin = "x-grova-core: " + target + "\r\n";
  const std::string release = R"({"cmd":"set_rest_mode","enabled":false})";
  for (const auto& other : {target + "X", target.substr(0, target.size() - 1), std::string("grova-core-ABCDEF123456")}) {
    single(post("X-GROVA-Core: " + other + "\r\n", release), 409);
    assert(server.indexedArgumentReads == 0 && testSocket::sent.find("CORE_CHANGED") != std::string::npos);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
  }
  single(post("X-GROVA-Core: \t\r\n", release), 400);
  single(post(pin + "X-GROVA-Core: other\r\n", release), 400);
  assert(testNvs::data == protectedSettings && outputDriverWrites == protectedOutputs && restMode_isEnabled());
  single(post(pin, release), 200);
  assert(!restMode_isEnabled());
  single(post("", command), 200);
  assert(restMode_isEnabled());
  std::cout << "Core target: wrong, empty and duplicate identities refused, pinned and legacy requests passed\n";
  std::cout << "Founder HTTP ingress: two peers, timer, rollover, disconnect, maximum command and origin checks passed\n";
}

static void checkHttpMemoryRecovery() {
  using Frame = founderHttp::Request;
  constexpr size_t full = sizeof(Frame) + Frame::BodyBytes + 1;
  const auto saved = testNvs::data;
  const unsigned blocks = testExternalBlocks;
  const uint32_t boot = UINT32_MAX - 1500;
  const auto at = [&](uint32_t offset) {
    nowMs = uint32_t(boot + offset);
    founderWeb::loop();
  };
  // Total free bytes alone do not make a contiguous allocation possible.
  testExternalMaxBlock = full - 1;
  rejectAllocationSize = sizeof(Frame);
  nowMs = boot;
  founderWeb::begin();
  assert(founderWeb::inputTiming().slots == 0 && testExternalBlocks == blocks);
  const auto attempts = testExternalAttempts;
  for (uint32_t elapsed = 0; elapsed < 5000; elapsed += 5) at(elapsed);
  assert(testExternalAttempts == attempts && testSocket::receives == 0);

  testExternalMaxBlock = full;
  testExternalBlockLimit = blocks + 1;
  at(5000);
  assert(founderWeb::inputTiming().slots == 1 && founderWeb::inputTiming().externalSlots == 1);
  assert(testExternalBlocks == blocks + 1);
  const std::string get = "GET /api/v1/status HTTP/1.1\r\nHost: cube\r\n\r\n";
  testSocket::input[1] = get;
  testWeb::nextClient = 1;
  at(5005);
  assert(testSocket::sent.find("HTTP/1.1 200") == 0);
  testSocket::sent.clear();
  const std::string form = R"({"cmd":"set_rest_mode","enabled":false})";
  const auto wire = controlPost(form);
  testSocket::input[1] = wire.substr(0, wire.size() - 1);
  testWeb::nextClient = 1;
  at(9999);
  assert(founderWeb::inputTiming().active == 1 && testSocket::sent.empty());
  // The second receiver regains only a small header allocation. Preparing
  // it must leave the partially read first request intact.
  rejectAllocationSize = 0;
  testWeb::nextClient = 2;
  testSocket::input[2] = get;
  at(10000);
  auto timing = founderWeb::inputTiming();
  assert(timing.slots == 2 && timing.externalSlots == 1 && timing.active == 1 && timing.maxActive == 2);
  assert(testSocket::secondSent.find("HTTP/1.1 200") == 0);
  assert(restMode_isEnabled() && testNvs::data == saved);

  const auto large = form + std::string(Frame::BodyBytes - form.size(), ' ');
  // Keep slot one busy while denying just the internal POST body.
  testSocket::secondSent.clear();
  testWeb::nextClient = 2;
  testSocket::input[2] = controlPost(large).substr(0, 1024);
  rejectAllocationSize = Frame::BodyBytes + 1;
  at(10005);
  at(10010);
  rejectAllocationSize = 0;
  assert(testSocket::secondSent.find("HTTP/1.1 503") == 0);
  assert(testNvs::data == saved && founderWeb::inputTiming().active == 1);
  testSocket::input[1] = "}";
  at(10015);
  assert(testSocket::sent.find("HTTP/1.1 200") == 0 && !restMode_isEnabled());
  const auto prepared = testExternalAttempts;
  at(20000);
  assert(testExternalAttempts == prepared && testExternalBlocks == blocks + 1);
  assert(founderWeb::inputTiming().active == 0);
  std::cout << "HTTP input recovery: no slots, then one and two, header " << sizeof(Frame)
            << " bytes, full " << full << " bytes, partial command and failed POST allocation passed\n";
}

static void checkHistoryRender() {
  assert(founderApp::setRest(true) && founderOutputTest::available());
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto stored = testNvs::data;
  const auto writes = testNvs::writeAttempts;
  founderDevices::historyCapacityFixture = true;
  for (unsigned h = 0; h < 720; ++h) {
    nowMs += 3600000;
    founderHistory::loop();
  }
  founderDevices::historyCapacityFixture = false;
  static uint32_t deadline, observed;
  const char* routes[] = {"/api/v1/history", "/api/v1/history/daily", "/api/v1/history/weekly",
                          "/api/v1/history/monthly", "/api/v1/history", "/api/v1/history",
                          "/api/v1/history/monthly"};
  const char* source = "history-probe-00-00000000000000000000";
  tickDuringDelay = true;
  for (unsigned port = 0; port < founderOutputTest::PortCount; ++port) {
    server.arguments = {{"source", source}, {"signal", "climate.temperature_c"}};
    if (port == 5) server.arguments["sample_ages"] = "1";
    if (port == 6) server.arguments.clear();  // Full catalog.
    readJsonRoute(server, routes[port]);
    assert(server.code == 200);
    const auto reference = server.body;
    // The microsecond counter rolls over 50 ms into the first build.
    if (!port) simulatedTimerOffsetUs +=
        int64_t(UINT32_MAX) - uint32_t(esp_timer_get_time()) - 10000000;
    assert(founderOutputTest::start(port, port < 3 ? 100 : 40));
    deadline = nowMs + founderOutputTest::DurationMs;
    nowMs = deadline - 50;
    observed = UINT32_MAX;
    testString::afterConcat = [] {
      delay(1);
      if (!founderOutputTest::running() && observed == UINT32_MAX) observed = nowMs;
    };
    readJsonRoute(server, routes[port]);
    testString::afterConcat = nullptr;
    std::cout << "History render port " << port << " build " << nowMs - (deadline - 50)
              << " ms, observed stop lag " << observed - deadline << " ms\n";
    assert(observed >= deadline && observed - deadline <= 17);
    assert(!founderOutputTest::running() && !founderOutputs::testing() && !fan_testing());
    if (port < 5) assert(founderOutputs::applied(port) == 0);
    assert(nowMs - (deadline - 50) <= 270);
    if (port == 6) {
      // Catalog metadata still fits the time budget.
      assert(server.code == 200 && server.body == reference.c_str());
    } else {
      assert(server.code == 503 && server.body == R"({"error":"HISTORY_BUSY"})");
    }
    readJsonRoute(server, routes[port]);
    assert(server.code == 200 && server.body == reference.c_str());
  }
  const auto status = statusJson();
  assert(status["timed_digital_cutoff"]["deadline_count"] == 3);
  assert(status["timed_digital_cutoff"]["max_lag_us"] == 0);
  assert(status["history_http_timing"]["live"]["unavailable_count"] == 2);
  assert(status["history_http_timing"]["monthly"]["unavailable_count"] == 1);
  // Exercise the final fragment after the last periodic checkpoint.
  static unsigned fragments, remaining;
  String live;
  testString::afterConcat = [] { ++fragments; };
  assert(founderHistory::liveJson(live) == 200 && fragments > 15000);
  static uint32_t cost;
  for (cost = 249999; cost <= 250000; ++cost) {
    remaining = fragments;
    testString::afterConcat = [] { if (!--remaining) simulatedTimerOffsetUs += cost; };
    String output;
    const int code = founderHistory::liveJson(output);
    assert(!remaining);
    if (cost == 249999) assert(code == 200 && output == live.c_str());
    else assert(code == 503 && output == R"({"error":"HISTORY_BUSY"})");
  }
  testString::afterConcat = nullptr;
  assert(testNvs::writeAttempts == writes && testNvs::data == stored);
  std::cout << "Seven delayed history builds: deadline service, 503, unchanged retry and no NVS writes passed\n";
}

static void checkHttpServiceTest() {
  assert(founderApp::setRest(true));
  assert(founderOutputTest::available());
  founderWeb::begin();
  const auto pause = controlPost(R"({"cmd":"set_rest_mode","enabled":true})");
  const auto release = controlPost(R"({"cmd":"set_rest_mode","enabled":false})");
  static unsigned current;
  static uint32_t deadline;
  tickDuringDelay = true;
  testSocket::onThirdSend = [](size_t) {
    if (current < 3) assert(gpio[founder::OUTPUTS[current].pin] == (nowMs < deadline ? HIGH : LOW));
    assert(restMode_isEnabled() && founderOutputTest::running() == (nowMs < deadline));
    if (current == 3 || current == 4)
      assert(founderOutputs::applied(current) == (nowMs < deadline ? 40 : 0));
    if (current >= 5) assert(fan_testing() == (nowMs < deadline));
    errno = EAGAIN;
    return -1;
  };
  for (current = 0; current < founderOutputTest::PortCount; ++current) {
    assert(founderOutputTest::start(current, current < 3 ? 100 : 40));
    const auto saved = testNvs::data;
    deadline = nowMs + founderOutputTest::DurationMs;
    nowMs = deadline - 100;
    // A slow Pause occupies one receiver. A second peer asks to release
    // operation and stops reading the denial across the test deadline.
    testSocket::sent.clear();
    testSocket::input[1] = pause.substr(0, pause.size() - 1);
    testWeb::nextClient = 1;
    founderWeb::loop();
    assert(testSocket::input[1].empty() && testSocket::sent.empty());
    testSocket::input[3] = release;
    testWeb::nextClient = 3;
    founderWeb::loop();
    assert(testSocket::input[3].empty() && testWeb::started->code == 400);
    assert(nowMs == deadline + 150 && testNvs::data == saved && restMode_isEnabled());
    assert(!founderOutputTest::remainingMs());
    // No display pass has occurred since the test began.
    assert(!founderOutputTest::running() && !founderOutputs::testing() && !fan_testing());
    if (current < 5) assert(founderOutputs::applied(current) == 0);
    testSocket::input[1] = "}";
    founderWeb::loop();
    assert(testSocket::sent.find("HTTP/1.1 200") == 0 && restMode_isEnabled());
  }
  const auto local = statusJson();
  assert(local["control_http_timing"]["send_failure_count"] == 7);
  assert(local["timed_digital_cutoff"]["deadline_count"] == 3);
  assert(local["timed_digital_cutoff"]["max_lag_us"] == 0);
  std::cout << "Seven service tests under HTTP contention: release denied, digital expiry and cooperative stop passed\n";
}

static void checkHttpStopOrder() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto release = controlPost(R"({"cmd":"set_rest_mode","enabled":false,"cmd_id":"reviewed-run"})");
  const auto pause = controlPost(R"({"cmd":"set_rest_mode","enabled":true})");
  const auto stop = controlPost(R"({"cmd":"stop_all"})");
  const auto beginSlow = [](const std::string& wire) {
    testSocket::input[1] = wire.substr(0, wire.size() - 1);
    testSocket::sent.clear();
    testWeb::nextClient = 1;
    founderWeb::loop();
    assert(testSocket::input[1].empty() && testSocket::sent.empty());
  };
  const auto second = [&](const std::string& wire) {
    testSocket::input[2] = wire;
    testSocket::secondSent.clear();
    testWeb::nextClient = 2;
    for (int i = 0; i < 2 && testSocket::secondSent.empty(); ++i) founderWeb::loop();
    assert(testSocket::secondSent.find("HTTP/1.1 200") == 0);
  };
  const auto finish = [&](bool allowed) {
    testSocket::input[1] = "}";
    founderWeb::loop();
    assert(testSocket::input[1].empty());
    if (!allowed && server.code != 400)
      std::cerr << "Delayed command returned " << server.code << ", paused=" << restMode_isEnabled() << std::endl;
    assert(server.code == (allowed ? 200 : 400));
    if (!allowed) assert(testSocket::sent.find("CONTROL_CHANGED") != std::string::npos);
  };
  // An explicit Stop must also cancel a release started while already paused.
  for (const auto& halt : {stop, pause}) {
    beginSlow(release);
    second(halt);
    const auto stopped = testNvs::data;
    finish(false);
    assert(restMode_isEnabled() && testNvs::data == stopped);
  }
  // A fresh review may reuse the identity. An earlier Stop still wins.
  beginSlow(stop);
  second(release);
  assert(!restMode_isEnabled());
  finish(true);
  assert(restMode_isEnabled());
  // A delayed plan activation must not write equipment after a local stop.
  beginSlow(controlPost(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
  assert(founderApp::setRest(true));
  const auto stopped = testNvs::data;
  finish(false);
  assert(testNvs::data == stopped && restMode_isEnabled());
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
  nowMs = 600000;
  const auto pulse = controlPost(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"pending-run"})");
  beginSlow(pulse);
  assert(founderApp::setRest(false));
  const auto released = testNvs::data;
  finish(false);
  assert(testNvs::data == released && highWrites[founder::OUT5_1] == 0);
  second(pulse);
  assert(highWrites[founder::OUT5_1] == 1);
  second(stop);
  assert(restMode_isEnabled() && gpio[founder::OUT5_1] == LOW);
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev2","profile":"switch","name":"Light","output":"OUT12_1","voltage":12},{"id":"dev3","profile":"fan_0_10v","name":"Analog fan","output":"0_10V_OUT_1"}],"fan_ports":[{"enabled":true,"name":"PWM fan"},{"enabled":false,"name":"Unused"}]})"));
  unsigned sequence = 0;
  for (const auto& demand : {
           R"({"cmd":"set_device","id":"dev2","state":true})",
           R"({"cmd":"set_device","id":"dev3","percent":40})",
           R"({"cmd":"set_fan_manual","fan":1,"percent":30})",
           R"({"cmd":"test_output","output":"OUT12_2","state":true})"}) {
    assert(founderApp::setRest(false));
    beginSlow(controlPost(demand));
    std::string remote = R"({"cmd":"stop_all","cmd_id":"stop-)" + std::to_string(++sequence) +
                         R"(","expires_at_s":1800000010})";
    assert(run(remote.c_str(), true) && restMode_isEnabled());
    assert(founderApp::setRest(false));
    const auto writes = outputDriverWrites;
    finish(false);
    assert(!restMode_isEnabled() && writes == outputDriverWrites && !manualFans[0]);
    assert(run(demand));
    assert(founderApp::setRest(true));
  }
  for (const auto& off : {
           R"({"cmd":"set_device","id":"dev2","state":false})",
           R"({"cmd":"set_device","id":"dev3","percent":0})",
           R"({"cmd":"stop_device","id":"dev2"})",
           R"({"cmd":"set_fan_manual","fan":1,"percent":0})",
           R"({"cmd":"test_output","output":"OUT12_2","state":false})"}) {
    beginSlow(controlPost(off));
    assert(founderApp::setRest(false));
    finish(true);
    assert(founderApp::setRest(true));
  }
  std::cout << "Overlapping HTTP commands respect Pause, global Stop and operation release\n";
}

static void checkDashboardCutoff() {
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
  assert(founderApp::setRest(false));
  nowMs = 600000;
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto reserved = testExternalBlocks;
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  server.request("/", HTTP_GET);
  assert(server.code == 200);
  server.clientSocket = 2;
  server.requestHeaders["Accept-Encoding"] = "gzip";
  server.request("/", HTTP_GET);
  assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "gzip");
  const auto gzipBytes = std::stoul(server.responseHeaders.at("Content-Length").c_str());
  server.clientSocket = 3;
  server.request("/", HTTP_GET);
  assert(server.code == 503 && server.responseHeaders.at("Retry-After") == "1");
  assert(run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"two-readers"})"));
  const auto oneStep = [] {
    const auto calls = testSocket::attempts;
    const auto before = nowMs;
    founderWeb::loop();
    assert(testSocket::attempts == calls + 1 && nowMs == before);
  };
  oneStep();
  oneStep();
  // During a third client's blocked status send, the independent timer
  // still expires. Both page transfers remain queued until the loop returns.
  testSocket::onThirdSend = [](size_t) {
    testTimer::fire();
    assert(gpio[founder::OUT5_1] == (nowMs < 600100 ? HIGH : LOW));
    errno = EAGAIN;
    return -1;
  };
  server.request("/api/v1/status", HTTP_GET);
  assert(server.client().stopped && nowMs == 600250);
  testSocket::onThirdSend = nullptr;
  // The header has already been sent. Each remaining body chunk gets
  // one turn after the stalled reader, including a partial final chunk.
  for (size_t i = 0; i < dashboardBodySteps(gzipBytes); ++i) {
    const auto before = testSocket::secondSent.size();
    oneStep();
    assert(testSocket::secondSent.size() == before);
    oneStep();
    assert(testSocket::secondSent.size() > before);
  }
  const auto split = testSocket::secondSent.find("\r\n\r\n");
  assert(split != std::string::npos && testSocket::secondSent.size() - split - 4 == gzipBytes);
  assert(testSocket::sent.empty() && testExternalBlocks == reserved + 1);
  nowMs = 605000;
  founderWeb::loop();
  assert(testExternalBlocks == reserved);
  server.request("/api/v1/status", HTTP_GET);
  JsonDocument fresh;
  assert(server.code == 200 && !deserializeJson(fresh, server.body));
  const auto timing = fresh["dashboard_http_timing"];
  assert(timing["active"] == 0 && timing["busy"] == 1 && timing["timeouts"] == 1 && timing["completed"] == 1);
  assert(fresh["status_http_send_failures"] == 1);
  assert(fresh["timed_digital_cutoff"]["outputs"]["OUT5_1"]["deadline_count"] == 1);
  assert(gpio[founder::OUT5_1] == LOW && highWrites[founder::OUT5_1] == 1);
  std::cout << "Two dashboard readers and a stalled status client: cutoff, gzip and recovery passed\n";
}

static void checkControlSendBudget() {
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"pump","name":"Pump","output":"OUT5_1","voltage":5,"max_runtime_ms":2000}]})"));
  assert(founderApp::setRest(false));
  nowMs = 600000;
  founderWeb::begin();
  auto& server = *testWeb::started;
  server.requestHeaders["Content-Type"] = "application/json";
  const char* pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"lost-http-ack"})";
  server.setRequestBody(pulse);
  testSocket::onSend = [](size_t) {
    testTimer::fire();
    assert(gpio[founder::OUTPUTS[1].pin] == (nowMs < 600100 ? HIGH : LOW));
    errno = EAGAIN;
    return -1;
  };
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 200 && server.client().stopped && nowMs == 600250);
  const auto ledger = testNvs::data.at("founder-devices/events");
  testSocket::onSend = nullptr;
  server.request("/api/v1/status", HTTP_GET);
  JsonDocument fresh;
  assert(server.code == 200 && !server.client().stopped && !deserializeJson(fresh, server.body));
  const auto timing = fresh["control_http_timing"];
  assert(timing["last_status"] == 200 && timing["last_send_us"] == 250000 &&
         timing["send_failure_count"] == 1 && timing["response_count"] == 1);
  assert(fresh["timed_digital_cutoff"]["deadline_count"] == 1);
  auto expired = fresh["timed_digital_cutoff"]["outputs"];
  assert(expired.size() == 1 && expired["OUT5_1"]["deadline_count"] == 1);
  assert(expired["OUT5_1"]["last_lag_us"] == fresh["timed_digital_cutoff"]["last_lag_us"]);
  server.setRequestBody(pulse);
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 400 && testNvs::data.at("founder-devices/events") == ledger);
  assert(gpio[founder::OUTPUTS[1].pin] == LOW && founderOutputs::remainingMs(1) == 0);
  std::cout << "Control ACK stalled: independent cutoff, fresh status and no duplicate run passed\n";
}

static void checkHttpRejectionBudget() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto before = testNvs::data;
  nowMs = UINT32_MAX - 100;
  const auto check = [&](const char* path, int method, int expectedStatus) {
    const uint32_t start = nowMs;
    testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    server.request(path, method);
    assert(server.code == expectedStatus && server.client().stopped);
    assert(uint32_t(nowMs) - start == 250 && server.indexedArgumentReads == 0);
  };
  server.requestHeaders["Content-Type"] = "text/plain";
  check("/api/v1/control", HTTP_POST, 415);
  check("/api/v1/absent", HTTP_GET, 404);
  server.requestHeaders["Origin"] = "http://unrelated.test";
  check("/api/v1/control", HTTP_POST, 403);
  testSocket::onSend = nullptr;
  server.requestHeaders.clear();
  server.request("/api/v1/status", HTTP_GET);
  JsonDocument fresh;
  assert(server.code == 200 && !server.client().stopped && !deserializeJson(fresh, server.body));
  assert(fresh["control_http_timing"].isUnbound() && testNvs::data == before);
  std::cout << "Rejected API writes share the socket budget and leave command state intact\n";
}

static void checkStatusSendBudget() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  nowMs = UINT32_MAX - 100;
  const uint32_t started = nowMs;
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts == 1) {
      nowMs += 240;
      return int(length);
    }
    if (testSocket::attempts == 2) return 8;
    errno = EAGAIN;
    return -1;
  };
  server.request("/api/v1/status", HTTP_GET);
  assert(uint32_t(nowMs) - started == 250 && server.client().stopped);
  assert(testSocket::attempts == 12 && testSocket::sent.find("\r\n\r\n{") != std::string::npos);
  assert(testSocket::sent.size() - testSocket::sent.find("\r\n\r\n") - 4 == 8);
  auto status = statusJson();
  const auto failedBody = status["last_status_write_failure"];
  assert(failedBody["phase"] == "body" && failedBody["reason"] == "deadline" && failedBody["accepted_bytes"] == 8 &&
         failedBody["requested_bytes"] == server.body.length());
  assert(status["status_http_timing"]["last_send_us"] == 250000 &&
         status["status_http_send_failures"] == 1 &&
         status["status_http_timing"]["unavailable_count"] == 0);

  testSocket::attempts = 0;
  testSocket::sent.clear();
  testSocket::onSend = [](size_t) {
    errno = EPIPE;
    return -1;
  };
  server.request("/api/status", HTTP_GET);
  assert(server.client().stopped && testSocket::attempts == 1 && testSocket::sent.empty());
  const auto failedStatus = statusJson();
  assert(failedStatus["status_http_send_failures"] == 2 &&
         failedStatus["last_status_write_failure"]["phase"] == "header" &&
         failedStatus["last_status_write_failure"]["reason"] == "socket_error" &&
         failedStatus["last_status_write_failure"]["accepted_bytes"] == 0 &&
         failedStatus["last_status_write_failure"]["requested_bytes"].as<unsigned>() > 0);

  testSocket::attempts = 0;
  testSocket::onSend = nullptr;
  testString::appendLimit = 0;
  server.request("/api/status", HTTP_GET);
  testString::appendLimit = testString::NoLimit;
  const auto errorStart = testSocket::sent.find("\r\n\r\n");
  assert(errorStart != std::string::npos && testSocket::attempts == 2 && !server.client().stopped);
  assert(server.code == 503 && server.usedSendP &&
         testSocket::sent.substr(errorStart + 4) == founderApp::StatusMemoryError);

  testSocket::sent.clear();
  server.request("/api/v1/status", HTTP_GET);
  const auto bodyStart = testSocket::sent.find("\r\n\r\n");
  assert(server.code == 200 && !server.client().stopped && bodyStart != std::string::npos);
  assert(testSocket::sent.substr(bodyStart + 4) == server.body.c_str());
  assert(!deserializeJson(status, server.body));
  assert(status["last_status_write_failure"]["reason"] == "socket_error");
  assert(status["status_http_timing"]["response_count"] == 3 &&
         status["status_http_send_failures"] == 2 &&
         status["status_http_timing"]["unavailable_count"] == 1);
  // The binary deflate fixture contains a NUL. Losing the peer after it must
  // account for both accepted bytes and release the compression workspace.
  const unsigned blocks = testExternalBlocks;
  server.arguments["compression"] = "deflate";
  server.requestHeaders["Accept-Encoding"] = "deflate";
  testSocket::sent.clear();
  testSocket::attempts = 0;
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts == 1) return int(length);
    if (testSocket::attempts == 2) { errno = EINTR; return -1; }
    if (testSocket::attempts == 3) return 2;
    return 0;
  };
  const uint32_t beforeWrite = nowMs;
  server.request("/api/v1/status", HTTP_GET);
  testSocket::onSend = nullptr;
  const auto split = testSocket::sent.find("\r\n\r\n");
  assert(server.client().stopped && split != std::string::npos && testSocket::attempts == 4);
  assert(testSocket::sent.substr(split + 4) == std::string("a\0", 2));
  assert(uint32_t(nowMs) - beforeWrite == 1 && testExternalBlocks == blocks);
  const auto afterZero = statusJson();
  const auto failure = afterZero["last_status_write_failure"];
  assert(afterZero["status_http_send_failures"] == 3 && failure["reason"] == "zero_write");
  assert(failure["phase"] == "body" && failure["requested_bytes"] == 3 && failure["accepted_bytes"] == 2);

  testSocket::sent.clear();
  server.request("/api/status", HTTP_GET);
  const auto retry = testSocket::sent.find("\r\n\r\n");
  assert(!server.client().stopped && server.responseHeaders.at("Content-Encoding") == "deflate");
  assert(retry != std::string::npos && testSocket::sent.substr(retry + 4) == std::string("a\0b", 3));
  assert(testExternalBlocks == blocks && statusJson()["status_http_send_failures"] == 3);
  std::cout << "Founder status shared HTTP send budget, short header, 503 and recovery passed\n";
}

static void checkReadSendBudget() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const struct {
    const char* path;
    const char* group;
    const char* route;
    int method;
  } cases[] = {
    {"/api/v1/history", "history_http_timing", "live", HTTP_GET},
    {"/api/v1/events", "snapshot_http_timing", "events", HTTP_GET},
    {"/api/v1/dashboard/layout", "snapshot_http_timing", "dashboard_layout", HTTP_GET},
    {"/api/v1/profiles/bindings/preview", "preview_http_timing", "profile_bindings", HTTP_POST},
  };
  for (const auto& item : cases) {
    if (item.method == HTTP_POST) {
      std::ifstream profile("profiles/examples/storage-monitoring.json", std::ios::binary);
      assert(profile);
      const std::string bytes{std::istreambuf_iterator<char>(profile), std::istreambuf_iterator<char>()};
      server.requestHeaders["Content-Type"] = "application/json";
      server.setRequestBody(bytes.c_str());
    }
    nowMs = UINT32_MAX - 100;
    const uint32_t started = nowMs;
    testSocket::attempts = 0;
    testSocket::sent.clear();
    testSocket::onSend = [](size_t length) {
      if (testSocket::attempts == 1) {
        nowMs += 245;
        return int(length);
      }
      if (testSocket::attempts == 2) return 5;
      errno = EAGAIN;
      return -1;
    };
    server.request(item.path, item.method);
    const bool history = !strcmp(item.group, "history_http_timing");
    if (history) {
      assert(uint32_t(nowMs) - started == 245 && testSocket::attempts == 1);
      nowMs += 4;
      founderWeb::loop();  // A short body write and EAGAIN.
      assert(testSocket::attempts == 3 && uint32_t(nowMs) - started == 249);
      nowMs += 249;
      founderWeb::loop();  // Still within the idle budget after the short write.
      assert(testSocket::attempts == 4);
      nowMs += 1;
      founderWeb::loop();  // Idle expiry across the wrap, no further writes.
      assert(testSocket::attempts == 4);
    } else {
      assert(uint32_t(nowMs) - started == 250 && server.client().stopped);
    }
    auto status = statusJson();
    assert(status[item.group][item.route]["send_failure_count"] == 1);
    assert(status[item.group][item.route]["unavailable_count"] == 0);
    assert(status["status_http_send_failures"] == 0);
    testSocket::onSend = nullptr;
    testSocket::sent.clear();
    server.request(item.path, item.method);
    if (history) finishHistoryRead(server);
    const auto headerEnd = testSocket::sent.find("\r\n\r\n");
    assert(server.code == 200 && !server.client().stopped && headerEnd != std::string::npos);
    assert(testSocket::sent.substr(headerEnd + 4) == server.body.c_str());
    status = statusJson();
    assert(status[item.group][item.route]["response_count"] == 2);
    assert(status[item.group][item.route]["send_failure_count"] == 1);
  }
}
