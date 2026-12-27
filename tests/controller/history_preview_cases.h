#pragma once

// Only the synthetic room receives the proposed fan command. Each replay
// can see the measurements through the current step, never the next one.
static void checkTemperatureFeedback() {
  const auto stored = testNvs::data;
  const auto writes = outputDriverWrites;
  founderAutomation::Config config{};
  config.count = 1;
  config.fallbackPercent = 17;
  auto& rule = config.rules[0];
  strcpy(rule.source, "SHT4x@ch0/0x44");
  rule.signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  rule.target = 22;
  rule.band = 5;
  rule.delaySeconds = 0;
  rule.hysteresis = 0;
  assert(founderAutomation::valid(config, true, false, 0));
  const auto simulate = [&](bool enabled, bool dropout) {
    founderHistory::begin();
    double temperature = 22, fan = 0;
    unsigned increased = 0, rollback = 0;
    double peak = temperature, tailError = 0;
    for (unsigned step = 0; step < 120; ++step) {
      const bool missing = dropout && step == 31;
      founderDevices::replaySensorSkew = missing ? -1 : 0;
      founderDevices::replayTemperature = temperature;
      nowMs += 30000;
      founderHistory::loop();
      JsonDocument report;
      founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 60, {}, 0, enabled);
      assert(!report.overflowed() && report["frames"].size() == step + 1);
      const auto frame = report["frames"][step];
      assert(frame["demand_percent"].is<unsigned>());
      const unsigned ordinary = frame["demand_percent"];
      auto trial = report["temperature_preview"].as<JsonObjectConst>();
      assert(trial.isNull() == !enabled);
      const auto proposed = trial["percent"][step];
      assert(proposed.isNull() || proposed.is<unsigned>());
      const unsigned demand = proposed.isNull() ? ordinary : proposed.as<unsigned>();
      assert(demand >= ordinary && demand <= ordinary + 5 && demand <= 100);
      if (!ordinary) assert(!demand);
      if (demand > ordinary) ++increased;
      if (!rollback && !trial["rollback_index"].isNull()) rollback = step;
      if (rollback) {
        assert(trial["rollback_index"] == rollback && proposed.isNull());
        assert(trial["reason"] == (dropout ? "input_quality" : "prior_error"));
      }
      if (missing) assert(ordinary == config.fallbackPercent && demand == ordinary && rollback == step);
      // 30 s sample period, first-order fan lag and thermal response.
      // At full demand the fan lowers the unloaded equilibrium by 5 C.
      const double unloaded = step < 60 ? 26 : 28;
      fan += (demand - fan) / 3;
      temperature += (unloaded - temperature - 5 * fan / 100) / 40;
      assert(std::isfinite(temperature));
      peak = std::max(peak, temperature);
      if (step >= 110) tailError = std::max(tailError, fabs(temperature - 25));
    }
    std::cout << "Temperature feedback: preview=" << enabled << " dropout=" << dropout
              << " increased=" << increased << " rollback=" << rollback << " peak=" << peak
              << " final ten max error=" << tailError << std::endl;
    assert((increased > 0) == enabled);
    assert((rollback > 0) == enabled);
    assert(peak <= 25.25 && tailError < 0.15);
  };
  simulate(false, false);
  simulate(true, false);
  simulate(true, true);
  assert(testNvs::data == stored && outputDriverWrites == writes && restMode_isEnabled());
}

static void capturePreviewTemperature(float value, int age = 0, uint32_t interval = 30000) {
  founderDevices::replaySensorSkew = age;
  founderDevices::replayTemperature = value;
  nowMs += interval;
  founderHistory::loop();
}

static void checkTemperaturePreview(bool isolation) {
  founderHistory::begin();
  founderWeb::begin();
  auto& server = *testWeb::started;
  server.requestHeaders["Content-Type"] = "application/json";
  const auto stored = testNvs::data;
  const unsigned writes = outputDriverWrites;
  JsonDocument draft, result;
  assert(!deserializeJson(draft, R"({"slot":5,"replay_minutes":60,"configuration":{"expected_revision":0,"equipment":[],"fan_ports":[{"enabled":true,"name":"Vent","mode":"automatic","automation":{"fallback_percent":17,"rules":[{"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","target":22,"direction":"lower","band":5,"delay_s":0,"hysteresis":0}]}},{"enabled":false,"name":"Free"}]}})"));
  const auto compare = [&](int code = 200) {
    String body;
    serializeJson(draft, body);
    server.setRequestBody(body);
    server.request("/api/v1/automation/preview", HTTP_POST);
    assert(server.code == code && server.responseHeaders.at("Cache-Control") == "no-store");
    assert(!deserializeJson(result, server.body));
    if (code == 200) assert(result["simulation"] == true && !result["history_replay"].isNull());
    return result["history_replay"]["temperature_preview"].as<JsonObjectConst>();
  };
  draft["temperature_preview"] = true;
  assert(compare()["reason"] == "no_history");
  nowMs = UINT32_MAX - 300000;
  for (unsigned i = 0; i < 19; ++i) capturePreviewTemperature(22 + i / 16.f);
  assert(compare()["reason"] == "warmup");
  capturePreviewTemperature(22 + 19 / 16.f);
  draft.remove("temperature_preview");
  assert(compare().isNull());
  const JsonDocument ordinary = result;
  draft["temperature_preview"] = true;
  auto proposed = compare();
  assert(proposed["ahead_s"] == 300 && proposed["rollback_index"].isNull());
  assert(proposed["reason"].isUnbound());
  assert(proposed["percent"].size() == 20 && proposed["percent"][18].isNull());
  assert(result["history_replay"]["frames"] == ordinary["history_replay"]["frames"]);
  assert(result["history_replay"]["frames"][19]["demand_percent"] == 24 && proposed["percent"][19] == 29);
  if (isolation) {
    // Apply only the ordinary fan rule to the host driver. Keep the same
    // history and current sample so the comparison differs from demand.
    JsonDocument config;
    config.set(draft["configuration"].as<JsonObjectConst>());
    config["cmd"] = "configure_equipment";
    config["start_plans"] = true;
    String body;
    serializeJson(config, body);
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, founderDevices::replayTemperature, "SHT4x@ch0/0x44");
    assert(run(body.c_str()));
    founderApp::loop();
    assert(!restMode_isEnabled() && manualFans[0] == 24);
    draft["configuration"]["expected_revision"] = statusJson()["equipment_revision"];
    const auto activeSettings = testNvs::data;
    const auto activeWrites = outputDriverWrites;
    for (bool enabled : {true, false, true}) {
      draft["temperature_preview"] = enabled;
      const auto preview = compare();
      assert(enabled ? preview["percent"][19] == 29 : preview.isNull());
      assert(result["history_replay"]["frames"][19]["demand_percent"] == 24);
      assert(outputDriverWrites == activeWrites && manualFans[0] == 24);
      assert(testNvs::data == activeSettings && !restMode_isEnabled());
    }
    nowMs += 1000;
    founderApp::loop();
    assert(manualFans[0] == 24);
    nowMs += 9000;
    founderApp::loop();
    assert(manualFans[0] == 17 && testNvs::data == activeSettings);
    std::cout << "Temperature replay isolated from ordinary host demand, settings and stale fallback\n";
    return;
  }
  auto rule = draft["configuration"]["fan_ports"][0]["automation"]["rules"][0].as<JsonObject>();
  rule["maximum"] = 23.5;
  rule["above_percent"] = 100;
  assert(compare()["percent"][19] == 24);  // a projected limit cannot activate the override
  rule["delay_s"] = 60;
  rule["above_percent"] = 0;
  // The five-minute prediction crosses the limit before the live reading does.
  assert(compare()["percent"][19] == 24);
  rule["maximum"] = 23.125;
  assert(compare()["percent"][19] == 24);  // measured crossing still in the delay
  rule["delay_s"] = 0;
  rule["maximum"] = 23;
  assert(compare()["percent"][19] == 0);
  rule.remove("maximum");
  rule.remove("above_percent");
  rule["target"] = 23.5;
  assert(compare()["percent"][19] == 0);  // no new start
  rule["target"] = 22;
  capturePreviewTemperature(24, -1);
  for (unsigned i = 0; i < 25; ++i) capturePreviewTemperature(22 + i / 16.f);
  proposed = compare();
  assert(proposed["percent"][19] == 29 && proposed["rollback_index"] == 20);
  assert(proposed["reason"] == "input_quality");  // Later good readings cannot replace the first cause.
  assert(result["history_replay"]["frames"][20]["demand_percent"] == 17);
  assert(proposed["percent"][20].isNull() && proposed["percent"][45].isNull());
  draft["replay_minutes"] = 5;
  proposed = compare();
  assert(proposed["rollback_index"].isNull() && proposed["percent"][10] == 35);
  // A change that exceeds the prior estimate's error tolerance rolls back
  // even when all raw observations remain available.
  capturePreviewTemperature(18);
  proposed = compare();
  assert(proposed["rollback_index"] == 10 && proposed["percent"][10].isNull());
  assert(proposed["reason"] == "prior_error");
  for (unsigned i = 0; i < 22; ++i) capturePreviewTemperature(19 + i / 2.f);
  proposed = compare();
  for (auto value : proposed["percent"].as<JsonArrayConst>()) assert(value.isNull());
  assert(proposed["reason"] == "prior_fit");
  draft["replay_minutes"] = 60;
  for (unsigned i = 0; i < 125; ++i) capturePreviewTemperature(23);
  proposed = compare();
  assert(proposed["percent"].size() == 120 && proposed["rollback_index"].isNull());
  for (unsigned i = 0; i < 120; ++i) {
    assert(result["history_replay"]["frames"][i]["demand_percent"] == 20);
    if (i < 19) assert(proposed["percent"][i].isNull());
    else assert(proposed["percent"][i] == 20);
  }
  rule["source"] = "SHT4x@ch1/0x44";
  capturePreviewTemperature(23, 10000);
  proposed = compare();
  assert(proposed["rollback_index"] == 119 && proposed["percent"][119].isNull());
  assert(proposed["reason"] == "input_quality");
  rule["source"] = "SHT4x@ch0/0x44";
  nowMs += 6000;
  capturePreviewTemperature(23);
  proposed = compare();
  assert(proposed["rollback_index"] == 119 && proposed["reason"] == "spacing");
  rule["source"] = "SHT4x@ch2/0x44";
  assert(compare()["reason"] == "no_source");
  // Consistently old samples can be 30 s apart but miss the prediction
  // target. The fit is anchored at the capture, not its sensor timestamp.
  rule["source"] = "SHT4x@ch1/0x44";
  draft["replay_minutes"] = 5;
  for (unsigned i = 0; i < 32; ++i) capturePreviewTemperature(23, 5000);
  proposed = compare();
  assert(proposed["rollback_index"].isNull() && proposed["percent"][10] == 0);
  capturePreviewTemperature(23, 5001);
  proposed = compare();
  assert(proposed["rollback_index"] == 10 && proposed["percent"][10].isNull());
  assert(proposed["reason"] == "horizon");
  rule["source"] = "SHT4x@ch0/0x44";
  draft["temperature_preview"] = false;
  assert(compare().isNull());
  draft["temperature_preview"] = 1;
  compare(400);
  draft["temperature_preview"] = true;
  rule["signal"] = "climate.humidity_pct";
  compare(400);
  rule["signal"] = "climate.temperature_c";
  draft.remove("replay_minutes");
  compare(400);
  assert(testNvs::data == stored && outputDriverWrites == writes && restMode_isEnabled());
  std::cout << "Temperature replay: explicit opt-in, forecast validation, limits and latched rollback passed\n";
}

static void checkPidPreview() {
  constexpr char Request[] = R"({"source":"SHT4x@ch0/0x44","signal":"climate.temperature_c","minutes":60,"direction":"raise","target":25,"kp":2,"ki":0.1,"kd":0,"filter_s":10,"initial_percent":30,"min_percent":0,"max_percent":100,"rate_pct_s":1})";
  founderHistory::begin();
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto stored = testNvs::data;
  const unsigned writes = outputDriverWrites;
  checkPreviewBodyLimits(server);
  server.requestHeaders["Content-Type"] = "application/json";
  JsonDocument report, request;
  assert(!deserializeJson(request, Request));
  const auto preview = [&](int expected = 200) {
    String body;
    serializeJson(request, body);
    server.setRequestBody(body);
    server.request("/api/v1/history/pid", HTTP_POST);
    assert(server.code == expected && server.responseHeaders.at("Cache-Control") == "no-store");
    assert(!deserializeJson(report, server.body));
  };
  preview(404);
  nowMs = UINT32_MAX - 45000;
  capturePreviewTemperature(25);
  capturePreviewTemperature(24, 30000);  // second channel repeats the previous measurement
  capturePreviewTemperature(23, -1);
  capturePreviewTemperature(22, 30001);
  capturePreviewTemperature(21);
  preview();
  assert(report["simulation"] == true && report["cube_id"] == founderApp::deviceId() &&
         report["boot_session_id"] == founderApp::bootSession());
  assert(report["uptimes_ms"].size() == 5 && report["gaps"] == 1 && report["tracked"] == 2);
  const auto values = report["percent"].as<JsonArrayConst>();
  assert(values.size() == 5 && values[0] == 30 && fabs(values[1].as<double>() - 35) < 1e-5 &&
         values[2].isNull() && values[3] == 30 && fabs(values[4].as<double>() - 44) < 1e-5);
  request["source"] = "SHT4x@ch1/0x44";
  preview();
  assert(report["gaps"] == 3 && report["tracked"] == 2 && report["percent"][4] == 30);
  capturePreviewTemperature(20, 0, 45001);
  capturePreviewTemperature(20);
  preview();
  assert(report["gaps"] == 4 && report["percent"][5].isNull() && report["percent"][6] == 30);
  request["minutes"] = 1;
  preview();
  assert(report["percent"].size() == 2 && report["gaps"] == 0);
  request["minutes"] = 61;
  preview(400);
  request["minutes"] = 1;
  request["output"] = "FAN1";
  preview(400);
  request.remove("output");
  request["source"] = "FAN1";
  request["signal"] = "actuation.percent";
  preview(404);
  request["kp"] = "2";
  preview(400);
  request["kp"] = 2;
  request["initial_percent"] = 101;
  preview(400);
  assert(testNvs::data == stored && outputDriverWrites == writes);
}

static void checkClimateScore() {
  constexpr char Path[] = "/api/v1/history/climate-score";
  constexpr char Request[] = R"({"window_min":1,"components":[{"source":"climate-probe","signal":"climate.temperature_c","lower":24,"upper":24,"weight":3},{"source":"climate-probe","signal":"climate.humidity_pct","lower":50,"upper":60,"weight":1}]})";
  founderHistory::begin();
  founderWeb::begin();
  auto& server = *testWeb::started;
  server.requestHeaders["Content-Type"] = "application/json";
  const auto stored = testNvs::data;
  const unsigned writes = outputDriverWrites;
  JsonDocument report;
  const auto score = [&](const String& body, int expected = 200) {
    server.setRequestBody(body);
    server.request(Path, HTTP_POST);
    assert(server.code == expected && server.responseHeaders.at("Cache-Control") == "no-store");
    assert(!deserializeJson(report, server.body));
  };
  const auto capture = [](float humidity) {
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, 24, "climate-probe");
    signalRegistry_publish(SIGNAL_CLIMATE_HUMIDITY_PCT, humidity, "climate-probe");
    founderHistory::loop();
  };
  capture(40);
  score(Request);
  assert(report["score_percent"].isNull());
  assert(report["components"][0]["reason"] == "INSUFFICIENT_COVERAGE");
  nowMs += 45000;
  capture(60);
  score(Request);
  assert(report["minimum_coverage_percent"] == 75 && report["score_percent"] == 87.5);
  assert(report["components"][0]["coverage_percent"] == 75 &&
         report["components"][0]["inside_s"] == 45 && report["components"][0]["points"] == 75);
  assert(report["components"][1]["inside_s"] == 22.5 && report["components"][1]["points"] == 12.5);

  JsonDocument request;
  assert(!deserializeJson(request, Request));
  const auto editedScore = [&](int expected = 200) {
    String encoded;
    serializeJson(request, encoded);
    score(encoded, expected);
  };
  request["window_min"] = 5;
  editedScore();
  assert(report["score_percent"].isNull() && report["components"][0]["coverage_percent"] == 15 &&
         report["components"][0]["reason"] == "INSUFFICIENT_COVERAGE");
  request["window_min"] = 1;
  request["components"][1]["source"] = "not-recorded";
  editedScore();
  assert(report["score_percent"].isNull() && report["components"][1]["reason"] == "SERIES_MISSING");
  request["components"][1]["source"] = "climate-probe";
  request["components"][1]["weight"] = 0;
  editedScore(400);
  request["components"][1]["weight"] = 1;
  request["components"][1]["signal"] = "climate.temperature_c";
  editedScore(400);
  request["components"][1]["signal"] = "actuation.percent";
  editedScore(400);
  request["components"][1]["signal"] = "climate.humidity_pct";
  request["components"][1]["lower"] = 61;
  editedScore(400);
  score(std::string(founderHistory::MaxClimateScoreRequestBytes + 1, ' ').c_str(), 413);
  nowMs += 60000;
  score(Request);
  assert(report["current"] == false && report["score_percent"].isNull() &&
         report["components"][0]["reason"] == "STALE");
  assert(restMode_isEnabled() && testNvs::data == stored && outputDriverWrites == writes);
  std::cout << "Founder climate score weights, coverage boundary, missing data, invalid inputs and read-only preview passed\n";
}
