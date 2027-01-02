#pragma once
#include "controller/monitor_log.h"

static void checkControlAcknowledgments(WebServer& server) {
  assert(statusJson()["control_http_timing"].isUnbound());
  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  testNvs::afterWrite = [](const std::string& key) {
    if (key == "founder-app/targets") simulatedTimerOffsetUs += 80;
  };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 30; };
  server.requestHeaders["Content-Type"] = "application/json";
  server.setRequestBody(R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":63})");
  testString::appendLimit = 1;
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 200 && server.usedSendP);
  assert(server.body == R"({"ok":true,"message":"Command accepted"})");
  assert(getTargetTemp() == 27 && getTargetHum() == 63);
  const auto firstBytes = server.body.length();
  testNvs::afterWrite = {};
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 44; };

  server.setRequestBody(R"({"cmd":"set_targets","temperature_c":26,"humidity_pct":54})");
  testNvs::failKey = "founder-app/targets";
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 400 && server.usedSendP);
  assert(server.body == R"({"ok":false,"message":"Command rejected","error":"COMMAND_REJECTED"})");
  assert(getTargetTemp() == 27 && getTargetHum() == 63);
  const auto secondBytes = server.body.length();
  testNvs::failKey.clear();
  testString::appendLimit = testString::NoLimit;
  testWeb::afterSend = nullptr;

  const auto fallbackReport = statusJson();
  const auto fallbacks = fallbackReport["control_http_timing"];
  assert(fallbacks["last_status"] == 400 && fallbacks["last_bytes"] == secondBytes);
  assert(fallbacks["response_count"] == 2 && fallbacks["fallback_count"] == 2);
  assert(fallbacks["last_build_us"] == 0 && fallbacks["max_build_us"] == 80);
  assert(fallbacks["last_send_us"] == 44 && fallbacks["max_send_us"] == 44);
  assert(fallbacks["max_bytes"] == std::max(firstBytes, secondBytes));

  server.request("/api/v1/control", HTTP_POST);
  JsonDocument ack;
  assert(server.code == 200 && !server.usedSendP && !deserializeJson(ack, server.body));
  assert(ack["ok"] == true && getTargetTemp() == 26 && getTargetHum() == 54);
  server.requestHeaders["Content-Type"] = "text/plain";
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 415);
  const auto finalReport = statusJson();
  const auto timing = finalReport["control_http_timing"];
  assert(timing["last_status"] == 200 && timing["response_count"] == 3 && timing["fallback_count"] == 2);
  assert(timing["max_build_us"] == 80 && timing["max_send_us"] == 44);
  simulatedTimerOffsetUs = originalOffset;
  std::cout << "Founder control acknowledgments preserve committed and rejected outcomes under memory pressure\n";

  server.requestHeaders["Content-Type"] = "application/json";
  std::string command = R"({"cmd":"set_targets","temperature_c":28,"humidity_pct":60,"cmd_id":"body-limit"})";
  command.resize(founderEquipment::BackupMaxBytes, ' ');
  const auto before = testNvs::data;
  server.setRequestBody((command + " ").c_str());
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 400 && server.usedSendP && server.indexedArgumentReads == 0);
  assert(server.body == R"({"ok":false,"message":"Invalid command JSON","error":"REQUEST_BODY_TOO_LARGE"})");
  assert(testNvs::data == before && getTargetTemp() == 26 && getTargetHum() == 54);
  assert(statusJson()["control_http_timing"]["response_count"] == 3);

  server.setRequestBody(command.c_str());
  server.request("/api/v1/control", HTTP_POST);
  assert(server.code == 200 && server.indexedArgumentReads == 1);
  assert(getTargetTemp() == 28 && getTargetHum() == 60);
  assert(statusJson()["control_http_timing"]["response_count"] == 4);
  std::cout << "Control body limit passed: exact capacity and 400 before the application copy\n";
}

static void checkPreviewHttpTiming(WebServer& server) {
  assert(statusJson()["preview_http_timing"].isUnbound());
  server.request("/api/v1/automation/preview", HTTP_GET);
  assert(server.code == 400 && server.responseHeaders.at("Cache-Control") == "no-store");
  JsonDocument error;
  assert(!deserializeJson(error, server.body) && error["error"] == "EQUIPMENT_SLOT");
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 415 && server.responseHeaders.at("Cache-Control") == "no-store");
  assert(!deserializeJson(error, server.body) && error["error"] == "JSON_MEDIA_TYPE");
  server.requestHeaders["Content-Type"] = "application/json";
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 400 && statusJson()["preview_http_timing"].isUnbound());

  const auto originalOffset = simulatedTimerOffsetUs;
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  server.arguments = {{"slot", "0"}};
  server.request("/api/v1/automation/preview", HTTP_GET);
  assert(server.code == 404);
  server.arguments.clear();
  server.setRequestBody("{}");
  server.request("/api/v1/automation/preview", HTTP_POST);
  assert(server.code == 400);
  server.request("/api/v1/profiles/import/preview", HTTP_POST);
  assert(server.code == 400);

  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 910;
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  const auto start = esp_timer_get_time();
  server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
  const auto build = esp_timer_get_time() - start - 1000;
  const auto bytes = server.body.length();
  assert(server.code == 400 && build > 10);

  testString::afterConcat = nullptr;
  testString::appendLimit = 0;
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  server.request("/api/v1/profiles/bindings/preview", HTTP_POST);
  assert(server.code == 503 && server.usedSendP);
  assert(server.body == R"({"message":"Profile binding preview unavailable","error":"PROFILE_PREVIEW_UNAVAILABLE"})");
  const auto fallbackBytes = server.body.length();
  testString::appendLimit = testString::NoLimit;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  simulatedTimerOffsetUs = originalOffset;
  server.requestHeaders.clear();
  server.setRequestBody("");

  const auto report = statusJson();
  const auto timings = report["preview_http_timing"];
  assert(timings.size() == 4);
  for (const auto* key : {"automation_saved", "automation_draft", "profile_import"}) {
    const auto timing = timings[key];
    assert(timing["last_status"] == (!strcmp(key, "automation_saved") ? 404 : 400));
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    assert(timing["last_send_us"] == 100 && timing["max_send_us"] == 100);
  }
  const auto bindings = timings["profile_bindings"];
  assert(bindings["last_status"] == 503 && bindings["last_bytes"] == fallbackBytes);
  assert(bindings["last_build_us"] == 0 && bindings["last_send_us"] == 700);
  assert(bindings["max_bytes"] == std::max(bytes, fallbackBytes));
  assert(bindings["max_build_us"] == build && bindings["max_send_us"] == 700);
  assert(bindings["response_count"] == 2 && bindings["unavailable_count"] == 1);
  std::cout << "Preview HTTP timing passed: four routes, preflight, timer wrap, phases and failure peaks\n";
}

static void checkPreviewBodyLimits(WebServer& server) {
  const struct {
    const char* path;
    const char* timingKey;
    size_t limit;
    const char* error;
  } routes[] = {
    {"/api/v1/history/pid", "pid", founderHistory::MaxPidRequestBytes,
     R"({"error":"PID_SIZE"})"},
    {"/api/v1/history/climate-score", "climate_score", founderHistory::MaxClimateScoreRequestBytes,
     R"({"error":"CLIMATE_SCORE_SIZE"})"},
    {"/api/v1/history/recipe", "history_recipe", founderHistory::MaxRecipeRequestBytes,
     R"({"error":"RECIPE_SIZE"})"},
    {"/api/v1/automation/preview", "automation_draft", founderAutomation::ConfigMaxBytes,
     R"({"message":"Draft exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/profiles/bindings/preview", "profile_bindings", founderProfile::MaxProfileBytes,
     R"({"message":"Profile exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/sensors/redundancy/preview", "sensor_redundancy", 1024,
     R"({"message":"Sensor policy exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/configuration/restore/preview", "restore", founderEquipment::BackupMaxBytes,
     R"({"message":"Restore preview exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
    {"/api/v1/profiles/import/preview", "profile_import", founderProfile::MaxImportBytes,
     R"({"message":"Profile request exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})"},
  };
  server.requestHeaders["Content-Type"] = "application/json";
  for (const auto& route : routes) {
    const auto before = statusJson();
    const auto count = before["preview_http_timing"][route.timingKey]["response_count"].as<unsigned>();
    const auto body = "{}" + std::string(route.limit - 2, ' ');
    server.setRequestBody((body + " ").c_str());
    server.request(route.path, HTTP_POST);
    assert(server.code == 413 && server.usedSendP && server.body == route.error);
    assert(server.responseHeaders.at("Cache-Control") == "no-store" && server.indexedArgumentReads == 0);
    assert(statusJson()["preview_http_timing"][route.timingKey]["response_count"].as<unsigned>() == count);

    server.setRequestBody(body.c_str());
    server.request(route.path, HTTP_POST);
    assert(server.code == 400 && server.indexedArgumentReads == 1);
    assert(statusJson()["preview_http_timing"][route.timingKey]["response_count"] == count + 1);
  }
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Preview body limits passed: exact capacity and 413 before the application copy\n";
}

static void checkSnapshotHttpTiming(WebServer& server) {
  const auto beforeSetup = statusJson();
  assert(beforeSetup["http_route_counts_omit_zero"] == true);
  assert(beforeSetup["snapshot_http_timing"].isUnbound());
  const auto stored = testNvs::data;
  const auto writes = testNvs::writeAttempts;
  const auto driverWrites = outputDriverWrites;
  unsigned reads = 0, posts = 0;
  setupPortalActive = true;
  server.localAddress = 2;
  server.requestHeaders["Content-Type"] = "application/json";
  server.requestHeaders["Host"] = "grova.local";
  server.requestHeaders["Origin"] = "http://grova.local";
  server.requestHeaders["X-GROVA-Local-Request"] = "1";
  for (const auto& entry : server.routes) {
    const auto& [path, method] = entry.first;
    if (setupRoute(path) || (path == "/" && method == HTTP_GET)) continue;
    if (method == HTTP_POST) ++posts;
    if (method == HTTP_GET) ++reads;
    server.setRequestBody(method == HTTP_POST ? R"({"cmd":"set_rest_mode","enabled":false})" : "");
    server.request(path.c_str(), method);
    assert(server.code == 403 && server.responseHeaders.at("Cache-Control") == "no-store");
    JsonDocument error;
    assert(!deserializeJson(error, server.body) && error["error"] == "SETUP_INTERFACE");
    assert(error["message"] == (path == "/api/v1/control" ? "Setup network: controls disabled" : "Setup network"));
    assert(error.size() <= 3 && server.indexedArgumentReads == 0);
    assert(testNvs::writeAttempts == writes && testNvs::data == stored);
    assert(outputDriverWrites == driverWrites && restMode_isEnabled());
  }
  assert(reads >= 16 && posts >= 9);
  std::cout << "Setup isolation: " << reads << " GET and " << posts << " POST handlers denied before dispatch\n";
  server.requestHeaders.clear();
  server.setRequestBody("");
  setupPortalActive = false;
  server.localAddress = 1;
  const auto afterSetup = statusJson();
  for (const char* key : {"status_http_timing", "history_http_timing", "snapshot_http_timing",
                         "preview_http_timing"}) {
    assert(beforeSetup[key].isUnbound() && afterSetup[key].isUnbound());
  }

  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 910;
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  const char* routes[] = {"/api/v1/events", "/api/v1/signals", "/api/v1/configuration",
                          "/api/v1/virtual-sensors/configuration"};
  const char* keys[] = {"events", "signals", "equipment_configuration", "virtual_sensor_configuration"};
  uint32_t eventBuild = 0, eventBytes = 0;
  for (unsigned i = 0; i < 4; ++i) {
    const auto start = esp_timer_get_time();
    server.request(routes[i], HTTP_GET);
    const auto build = esp_timer_get_time() - start - 1000;
    if (server.code != 200 || build <= 10) {
      std::cerr << routes[i] << " returned " << server.code << " after " << build << " build us\n";
    }
    assert(server.code == 200 && server.body.length() && build > 10);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    testString::afterConcat = nullptr;
    const auto report = statusJson();
    const auto timing = report["snapshot_http_timing"][keys[i]];
    assert(report["snapshot_http_timing"].size() == i + 1);
    assert(timing["last_status"] == 200 && timing["last_bytes"] == server.body.length());
    assert(timing["last_build_us"] == build && timing["last_send_us"] == 100);
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    if (i == 0) {
      eventBuild = build;
      eventBytes = server.body.length();
    }
    testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  }
  testString::afterConcat = nullptr;
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  testString::appendLimit = 0;
  server.request(routes[0], HTTP_GET);
  testString::appendLimit = testString::NoLimit;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  simulatedTimerOffsetUs = originalOffset;
  assert(server.code == 503 && server.usedSendP && server.body == R"({"message":"Event log unavailable","error":"EVENTS_UNAVAILABLE"})");
  const auto recovered = statusJson();
  const auto events = recovered["snapshot_http_timing"]["events"];
  assert(events["last_status"] == 503 && events["last_bytes"] == server.body.length());
  assert(events["last_build_us"] == 0 && events["last_send_us"] == 700);
  assert(events["max_build_us"] == eventBuild && events["max_send_us"] == 700);
  assert(events["max_bytes"] == std::max<size_t>(eventBytes, server.body.length()));
  assert(events["response_count"] == 2 && events["unavailable_count"] == 1);
  assert(recovered["snapshot_http_timing"]["signals"]["max_send_us"] == 100);
  std::cout << "Snapshot HTTP timing passed: four independent routes, wrap, preflight and failure\n";
}

// History has its own nonblocking sender. Read the actual wire bytes instead
// of the WebServer mock's synchronous send() capture.
static void finishHistoryRead(WebServer& server) {
  const auto& wire = testSocket::sent;
  const size_t split = wire.find("\r\n\r\n");
  assert(split != std::string::npos);
  assert(wire.find("Content-Type: application/json\r\n") < split);
  const size_t bytes = std::stoul(server.responseHeaders.at("Content-Length").c_str());
  const size_t end = split + 4 + bytes;
  for (unsigned pass = 0; wire.size() < end && pass < 100; ++pass) founderWeb::loop();
  assert(wire.size() == end && bytes);
  server.body = wire.c_str() + split + 4;
  assert(server.body.length() == bytes);
}

static void readJsonRoute(WebServer& server, const char* path) {
  testSocket::sent.clear();
  server.request(path, HTTP_GET);
  if (!server.body.length()) finishHistoryRead(server);
}

static void checkHistoryHttpTiming() {
  founderWeb::begin();
  assert(testWeb::started);
  auto& server = *testWeb::started;
  checkPreviewHttpTiming(server);
  checkPreviewBodyLimits(server);
  checkJsonMediaTypes(server);
  checkJsonBodyFraming(server);
  checkStatusHttpTiming(server);
  checkStatusWriteFailures(server);
  checkStatusEncoding(server);
  JsonDocument report;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  assert(report["history_http_timing"].isUnbound());

  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  uint32_t liveBuild = 0, liveBytes = 0;
  const char* const routes[] = {
      "/api/v1/history", "/api/v1/history/daily", "/api/v1/history/weekly",
      "/api/v1/history/monthly", "/api/v1/history/summary"};
  const char* const keys[] = {"live", "daily", "weekly", "monthly", "summary"};
  server.arguments = {{"source", "FAN1"}, {"signal", "actuation.percent"}, {"minutes", "5"}};
  for (unsigned i = 0; i < 5; ++i) {
    testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
    testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
    testSocket::onSend = [](size_t size) { simulatedTimerOffsetUs += 350; return int(size); };
    const auto started = esp_timer_get_time();
    readJsonRoute(server, routes[i]);
    const auto build = esp_timer_get_time() - started - 1600;
    const auto bytes = server.body.length();
    assert(build > 0 && server.code == 200 && bytes);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    testString::afterConcat = nullptr;
    testWeb::afterHeader = nullptr;
    testSocket::onSend = nullptr;

    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && !deserializeJson(report, server.body));
    const auto timing = report["history_http_timing"][keys[i]];
    assert(timing["last_status"] == 200 && timing["last_bytes"] == bytes);
    assert(timing["last_build_us"] == build && timing["last_send_us"] == 700);
    assert(timing["response_count"] == 1 && timing["unavailable_count"] == 0);
    assert(timing["max_build_us"] == build && timing["max_send_us"] == 700 && timing["max_bytes"] == bytes);
    if (i == 0) {
      liveBuild = build;
      liveBytes = bytes;
    }
  }

  testString::reserveLimit = 64;
  testSocket::onSend = [](size_t size) { simulatedTimerOffsetUs += 50; return int(size); };
  readJsonRoute(server, "/api/v1/history");
  assert(server.code == 503 && server.body == R"({"error":"HISTORY_MEMORY"})");
  const auto errorBytes = server.body.length();
  testString::reserveLimit = testString::NoLimit;
  testSocket::onSend = nullptr;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  const auto live = report["history_http_timing"]["live"];
  assert(live["last_status"] == 503 && live["last_bytes"] == errorBytes);
  assert(live["response_count"] == 2 && live["unavailable_count"] == 1);
  assert(report["history_http_timing"]["daily"]["response_count"] == 1);
  assert(report["history_http_timing"]["daily"]["unavailable_count"] == 0);
  assert(live["last_build_us"] == 0 && live["last_send_us"] == 100);
  assert(live["max_build_us"] == liveBuild && live["max_send_us"] == 700 && live["max_bytes"] == liveBytes);
  assert(report["history_http_timing"].size() == 5);
  for (const auto* path : {"/api/v1/history", "/api/v1/history/summary"}) {
    testString::appendLimit = 64;
    readJsonRoute(server, path);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.body == R"({"error":"HISTORY_MEMORY"})");
    readJsonRoute(server, path);
    assert(server.code == 200 && !deserializeJson(report, server.body));
  }
  assert(report["capture"].isUnbound());
  server.arguments["identity"] = "1";
  readJsonRoute(server, "/api/v1/history/summary");
  assert(server.code == 200 && !deserializeJson(report, server.body));
  assert(report["capture"]["cube_id"] == founderApp::deviceId());
  assert(report["capture"]["boot_session_id"] == founderApp::bootSession());
  server.arguments.erase("identity");
  simulatedTimerOffsetUs = originalOffset;
  const char* system = "/api/v1/history/system";
  readJsonRoute(server, system);
  assert(server.code == 503 && server.body == founderHistory::HistoryMemoryError);
  const auto allocated = testExternalBlocks;
  founderMonitor::allocateLog();
  auto*& log = founderMonitor::recorder();
  assert(log && testExternalBlocks == allocated + 1);
  log->observe({3, 200000, 6291456, -235, {30, -1}}, 20000);
  readJsonRoute(server, system);
  assert(server.code == 200 && server.responseHeaders.at("Cache-Control") == "no-store");
  assert(!deserializeJson(report, server.body) && report["cube_id"] == founderApp::deviceId());
  assert(report["boot_session_id"] == founderApp::bootSession() && report["rows"][0][3] == -235);
  assert(statusJson()["history_http_timing"]["system"]["response_count"] == 2);
  log->~Log();
  heap_caps_free(log);
  log = nullptr;
  std::cout << "History HTTP timing passed: production routes, timer wrap, phases, bytes and error peaks\n";
}

static void checkBackupHttpWriteFailures(WebServer& server) {
  for (const auto* path : {"/api/v1/configuration", "/api/v1/virtual-sensors/configuration"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char prefix[] = "{\"revision\":";
      return size >= sizeof(prefix) - 1 && !memcmp(data, prefix, sizeof(prefix) - 1);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    JsonDocument backup;
    assert(server.code == 200 && !deserializeJson(backup, server.body));
    const String complete = server.body;
    testString::appendLimit = complete.length() - 1;
    server.request(path, HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.usedSendP);
    assert(server.body == R"({"ok":false,"message":"Configuration unavailable","error":"CONFIGURATION_UNAVAILABLE"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    assert(server.code == 200 && server.body == complete.c_str());
  }

  JsonDocument bounded;
  bounded["value"] = "test";
  String response;
  const size_t length = measureJson(bounded);
  testString::largestReserve = 0;
  assert(!founderJson::writeBoundedObject(response, bounded, length - 1));
  assert(testString::largestReserve == 0);
  assert(founderJson::writeBoundedObject(response, bounded, length) && response.length() == length);
  std::cout << "Backup writes: 503 on both routes, complete recovery and size checked before reserve\n";
}
