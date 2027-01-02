#pragma once

static void checkStatusEncoding(WebServer& server) {
  const unsigned reserved = testExternalBlocks, previousLimit = testExternalBlockLimit;
  server.arguments["compression"] = "deflate";
  for (const auto* accept : {"", "deflate;q=0", "gzip", "gzip, deflate;q=0", "x-deflate", "deflate2", "*"}) {
    server.requestHeaders["Accept-Encoding"] = accept;
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && !server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  }
  for (const auto* offer : {"DEFLATE", "gzip, deflate", "gzip, \tDeFlAtE  , br"}) {
    server.requestHeaders["Accept-Encoding"] = offer;
    server.request("/api/v1/status", HTTP_GET);
    assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "deflate");
  }
  server.request("/api/status", HTTP_GET);
  assert(server.code == 200 && server.responseHeaders.at("Content-Encoding") == "deflate");
  assert(server.body.length() == 3 && !memcmp(server.body.c_str(), "a\0b", 3));
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "compressed");
  testDeflateStalled = true;
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "codec_error");
  testDeflateStalled = false;
  for (unsigned limit : {0U, 1U}) {
    testExternalBlockLimit = reserved + limit;
    server.request("/api/v1/status", HTTP_GET);
    assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{' && testExternalBlocks == reserved);
    assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == (limit ? "buffer_unavailable" : "workspace_unavailable"));
  }
  testExternalBlockLimit = reserved + 2;
  testEncoderChunkUs = 26000;
  server.request("/api/v1/status", HTTP_GET);
  assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{' && testExternalBlocks == reserved);
  assert(server.responseHeaders.at("X-GROVA-Status-Encoding") == "deadline" &&
         server.responseHeaders.at("X-GROVA-Encode-Us") == "26000");
  testEncoderChunkUs = 0;
  server.arguments.erase("compression");
  server.request("/api/v1/status", HTTP_GET);
  assert(!server.responseHeaders.count("Content-Encoding") && server.body[0] == '{');
  assert(!server.responseHeaders.count("X-GROVA-Status-Encoding"));
  server.requestHeaders.erase("Accept-Encoding");
  assert(testExternalBlocks == reserved);
  testExternalBlockLimit = previousLimit;
}

static void checkStatusHttpTiming(WebServer& server) {
  const auto originalOffset = simulatedTimerOffsetUs;
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  testString::afterConcat = [] { simulatedTimerOffsetUs += 20; };
  testWeb::afterHeader = [] { simulatedTimerOffsetUs += 900; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 100; };
  const auto firstStart = esp_timer_get_time();
  server.request("/api/v1/status", HTTP_GET);
  const auto firstBuild = esp_timer_get_time() - firstStart - 1000;
  const auto firstBytes = server.body.length();
  assert(firstBuild > 10 && firstBytes > 0 && server.code == 200);
  assert(server.responseHeaders.at("Cache-Control") == "no-store");
  JsonDocument report;
  assert(!deserializeJson(report, server.body));
  assert(report["status_http_timing"].isUnbound());

  testString::afterConcat = [] { simulatedTimerOffsetUs += 1; };
  testWeb::afterSend = [] { simulatedTimerOffsetUs += 700; };
  const auto secondStart = esp_timer_get_time();
  server.request("/api/status", HTTP_GET);
  const auto secondBuild = esp_timer_get_time() - secondStart - 1600;
  const auto secondBytes = server.body.length();
  assert(secondBuild > 0 && secondBuild < firstBuild && server.code == 200);
  assert(secondBytes > firstBytes);
  assert(server.responseHeaders.at("Cache-Control") == "no-store");
  assert(!deserializeJson(report, server.body));
  assert(report["status_http_timing"]["last_status"] == 200);
  assert(report["status_http_timing"]["last_bytes"] == firstBytes);
  assert(report["status_http_timing"]["last_build_us"] == firstBuild);
  assert(report["status_http_timing"]["last_send_us"] == 100);
  assert(report["status_http_timing"]["response_count"] == 1);
  assert(report["status_http_timing"]["unavailable_count"] == 0);

  testString::afterConcat = nullptr;
  testWeb::afterHeader = testWeb::afterSend = nullptr;
  founderApp::status();  // Serial or MQTT can generate status between HTTP replies.
  server.request("/api/v1/status", HTTP_GET);
  assert(server.code == 200 && !deserializeJson(report, server.body));
  const auto timing = report["status_http_timing"];
  assert(timing["last_status"] == 200 && timing["last_bytes"] == secondBytes);
  assert(timing["last_build_us"] == secondBuild && timing["last_send_us"] == 700);
  assert(timing["max_build_us"] == firstBuild && timing["max_send_us"] == 700);
  assert(timing["max_bytes"] == secondBytes);
  assert(timing["response_count"] == 2 && timing["unavailable_count"] == 0);
  assert(report["history_http_timing"].isUnbound());
  simulatedTimerOffsetUs = originalOffset;
  std::cout << "Status HTTP timing passed: both aliases, previous response, timer wrap, phases and peaks\n";
}

static void checkStatusWriteFailures(WebServer& server) {
  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    const auto prior = statusJson();
    const auto previousTiming = prior["status_http_timing"];
    // Exercise the first buffered write and a failure after two complete chunks.
    testString::appendLimit = !strcmp(path, "/api/v1/status") ? 0 : 128;
    server.request(path, HTTP_GET);
    testString::appendLimit = testString::NoLimit;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    const auto errorBytes = server.body.length();
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    const auto timing = recovered["status_http_timing"];
    assert(timing["last_status"] == 503 && timing["last_bytes"] == errorBytes);
    assert(timing["response_count"] == previousTiming["response_count"].as<uint32_t>() + 1);
    assert(timing["unavailable_count"] == previousTiming["unavailable_count"].as<uint32_t>() + 1);
    assert(timing["max_bytes"].as<unsigned>() > errorBytes);
    assert(recovered["cube_id"].is<const char*>());
  }
  std::cout << "Status root write failure: 503 on both aliases, valid recovery and error timing\n";

  String outputs;
  assert(founderOutputs::appendJson(outputs));
  for (size_t limit = 0; limit < outputs.length(); ++limit) {
    String partial;
    testString::appendLimit = limit;
    assert(!founderOutputs::appendJson(partial));
  }
  testString::appendLimit = testString::NoLimit;

  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char Field[] = " ,\"voltage_setpoint\":";
      return size == sizeof(Field) - 1 && !memcmp(data, Field, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["outputs"].size() == 5);
    assert(recovered["status_http_timing"]["last_status"] == 503);
  }
  std::cout << "Status outputs write failure: every byte limit, 503 on both aliases and valid recovery\n";

  for (const auto* path : {"/api/v1/status", "/api/status", "/api/v1/signals"}) {
    const bool signals = !strcmp(path, "/api/v1/signals");
    testString::rejectConcat = [](const char* data, size_t size) {
      return size == strlen(founderDevices::signalCatalog) &&
             !memcmp(data, founderDevices::signalCatalog, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503);
    assert(server.body == (signals ? R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})"
                                   : R"({"error":"STATUS_MEMORY"})"));
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["devices"].is<JsonArray>() && recovered["virtual_sensors"].is<JsonObject>());
  }
  std::cout << "Device section write failure: 503 and recovery on status and signals routes\n";

  String telemetry;
  assert(founderVirtualSensors::telemetry(telemetry));
  String unchanged("previous");
  testString::appendLimit = telemetry.length() - 1;
  assert(!founderVirtualSensors::telemetry(unchanged) && unchanged == "previous");
  testString::appendLimit = testString::NoLimit;
  testString::rejectConcat = [](const char* data, size_t size) {
    constexpr char Prefix[] = "{\"version\":1,";
    return size >= sizeof(Prefix) - 1 && !memcmp(data, Prefix, sizeof(Prefix) - 1);
  };
  server.request("/api/v1/signals", HTTP_GET);
  testString::rejectConcat = nullptr;
  assert(server.code == 503 && server.body == R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})");
  server.request("/api/v1/signals", HTTP_GET);
  JsonDocument compact, recoveredSignals;
  assert(!deserializeJson(compact, telemetry));
  assert(server.code == 200 && !deserializeJson(recoveredSignals, server.body));
  assert(compact.as<JsonVariantConst>() == recoveredSignals["virtual_sensors"].as<JsonVariantConst>());
  std::cout << "Compact signal write failure: final flush and HTTP failure, recovery matches telemetry\n";

  struct DeniedAllocator : ArduinoJson::Allocator {
    void* allocate(size_t) override { return nullptr; }
    void deallocate(void*) override {}
    void* reallocate(void*, size_t) override { return nullptr; }
  } allocator;
  JsonDocument overflow(&allocator);
  overflow["field"] = true;
  assert(overflow.overflowed());
  String equipment;
  const auto epoch = founderClock::calendar().epoch;
  assert(!founderJson::appendObject(equipment, overflow, founderJson::ObjectLayout::Members));
  assert(equipment.length() == 0 && founderEquipment::appendJson(equipment, epoch));
  for (const size_t limit : {size_t(0), size_t(64), equipment.length() - 1}) {
    String partial;
    testString::appendLimit = limit;
    assert(!founderEquipment::appendJson(partial, epoch));
  }
  testString::appendLimit = testString::NoLimit;
  static const char* rejectedEquipmentField;
  for (const auto* field : {"\"equipment_settings_ok\":", "\"device_catalog\":", "\"equipment\":"}) {
    rejectedEquipmentField = field;
    for (const auto* path : {"/api/v1/status", "/api/status"}) {
      testString::rejectConcat = [](const char* data, size_t size) {
        const size_t prefix = strlen(rejectedEquipmentField);
        return size >= prefix && !memcmp(data, rejectedEquipmentField, prefix);
      };
      server.request(path, HTTP_GET);
      testString::rejectConcat = nullptr;
      assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
      assert(server.responseHeaders.at("Cache-Control") == "no-store");
      server.request(path, HTTP_GET);
      JsonDocument recovered;
      assert(server.code == 200 && !deserializeJson(recovered, server.body));
      assert(recovered["fan_ports"].size() == 2 && recovered["equipment"].is<JsonArray>());
      assert(recovered["device_catalog"].is<JsonArray>() && recovered["output_capabilities"].size() == 5);
    }
  }
  std::cout << "Equipment status failure: overflow, all groups, final write and HTTP recovery\n";

  String events;
  assert(founderEvents::snapshot(events));
  String failed;
  testString::appendLimit = events.length() - 1;
  assert(!founderEvents::snapshot(failed));
  testString::appendLimit = testString::NoLimit;
  assert(failed.length() == 0);

  for (const auto* path : {"/api/v1/status", "/api/status", "/api/v1/events"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char FirstField[] = "\"event_log\":";
      const size_t opening = size && data[0] == '{' ? 1 : 0;
      return size >= opening + sizeof(FirstField) - 1 &&
             !memcmp(data + opening, FirstField, sizeof(FirstField) - 1);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503);
    assert(server.body == (!strcmp(path, "/api/v1/events") ? R"({"message":"Event log unavailable","error":"EVENTS_UNAVAILABLE"})"
                                                          : R"({"error":"STATUS_MEMORY"})"));
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["event_log"]["events"].is<JsonArray>());
  }
  std::cout << "Event log write failure: final flush, 503 and recovery on events and status routes\n";

  const String complete = founderApp::status();
  assert(complete.length() && complete[complete.length() - 1] == '}');
  testString::appendLimit = complete.length() - 1;
  assert(founderApp::status().length() == 0);
  testString::appendLimit = testString::NoLimit;
  for (const auto* path : {"/api/v1/status", "/api/status"}) {
    testString::rejectConcat = [](const char* data, size_t size) {
      constexpr char Field[] = "\"fan_control\":{}";
      return size == sizeof(Field) - 1 && !memcmp(data, Field, size);
    };
    server.request(path, HTTP_GET);
    testString::rejectConcat = nullptr;
    assert(server.code == 503 && server.body == R"({"error":"STATUS_MEMORY"})");
    server.request(path, HTTP_GET);
    JsonDocument recovered;
    assert(server.code == 200 && !deserializeJson(recovered, server.body));
    assert(recovered["fan_control"].is<JsonObject>());
  }
  std::cout << "Fan status failure: final delimiter and both status aliases recover\n";
}
