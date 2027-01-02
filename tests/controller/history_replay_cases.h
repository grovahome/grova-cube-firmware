#pragma once

static void checkHistoryRecipeCapacity() {
  founderHistory::begin();
  founderDevices::historyCapacityFixture = true;
  for (unsigned i = 0; i < 120; ++i) {
    founderHistory::loop();
    nowMs += 30000;
  }
  // The binary tree has 31 nodes. Its named reference brings the plan to 32.
  std::string tree = R"({"source":"history-probe-56-00000000000000000000","signal":"climate.temperature_c"})";
  for (unsigned i = 0; i < 4; ++i) tree = R"({"op":"mean","args":[)" + tree + "," + tree + "]}";
  std::string request = R"({"schema":1,"definitions":{"tree":)" + tree +
                        R"(,"result":{"ref":"tree"}},"result":"result"})";
  request.resize(founderHistory::MaxRecipeRequestBytes, ' ');
  const String body(request.c_str());
  String reply;
  const auto preview = [&]() {
    return founderHistory::recipeJson(body, reply, founderApp::deviceId(), founderApp::bootSession());
  };
  assert(preview() == 200 && reply.length() < 8192);
  JsonDocument report;
  assert(!deserializeJson(report, reply) && report["values"].size() == 120 && report["uptimes_ms"].size() == 120);
  for (const auto v : report["values"].as<JsonArrayConst>()) assert(v.as<double>() < -3.4e38);
  const auto bytes = reply.length();
  testString::appendLimit = bytes - 1;
  assert(preview() == 503 && reply == founderHistory::HistoryMemoryError);
  testString::appendLimit = testString::NoLimit;
  assert(preview() == 200 && reply.length() == bytes);
  std::cout << "Founder recipe capacity: 32 nodes, 120 captures, " << bytes << " response bytes; OOM recovery passed\n";
}

static void checkHistoryRecipe(bool climate) {
  if (climate) configureNamedClimate();
  founderHistory::begin();
  founderWeb::begin();
  const auto stored = testNvs::data;
  const auto writes = outputDriverWrites;
  auto& server = *testWeb::started;
  server.requestHeaders["Content-Type"] = "application/json";
  if (climate) {
    for (unsigned n = 0; n < 5; ++n) {
      if (n && n != 3) publishNamedClimate();  // Leave one expired sample before recovery.
      founderVirtualSensors::loop();
      founderHistory::loop();
      nowMs += 30000;
    }
  } else {
    // Place the five readings across the end of the physical history ring.
    for (unsigned n = 0; n < founderHistory::Capacity - 2; ++n) {
      founderHistory::loop();
      nowMs += 30000;
    }
    for (auto temperature : {24.0f, 0.0f, 21.0f, 19.0f, 25.0f}) {
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, temperature, "climate-probe");
      founderHistory::loop();
      nowMs += 30000;
    }
    founderHistory::loop();
  }
  String history;
  assert(founderHistory::liveJson(history, founderApp::deviceId(), founderApp::bootSession()) == 200);
  std::cout << history.c_str() << '\n';
  std::string line;
  while (std::getline(std::cin, line)) {
    server.setRequestBody(line.c_str());
    server.request("/api/v1/history/recipe", HTTP_POST);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
    std::cout << server.code << ' ' << server.body.c_str() << '\n';
  }
  assert(stored == testNvs::data && writes == outputDriverWrites);
}

static void checkHistoryMedianCondition() {
  founderHistory::begin();
  founderAutomation::Config config{};
  config.count = 1;
  config.rules[0].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
  JsonDocument expression;
  assert(!deserializeJson(expression, R"({"op":"gt","rule":0,"median_samples":3,"value":25})"));
  auto parse = [&] { return founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition); };
  assert(parse());
  founderAutomation::Decision decision{};
  auto verdict = [&](float raw, bool valid=true, bool timed=true) {
    decision.evaluatedAt = uint32_t(nowMs);
    decision.rules[0].input = {raw, valid, 0, timed};
    JsonDocument report;
    founderAutomation::ConditionTrace trace;
    trace.evidenceOwner = report.to<JsonObject>();
    founderAutomation::applyConfiguredCondition(config, decision, {}, &trace);
    return report;
  };
  founderDevices::replaySensorSkew = 0;
  nowMs = UINT32_MAX - 65000;
  for (float v : {20.f,20.f,100.f}) {
    nowMs = uint32_t(nowMs + 30000);
    founderDevices::replayTemperature = v;
    founderHistory::loop();
  }
  auto report = verdict(100);
  const auto evidence = report["medians"][0];
  assert(evidence["value"] == 20 && evidence["raw_value"] == 100 && evidence["reason"] == "available");
  assert(decision.conditionResult == founderAutomation::ConditionResult::False);
  const auto spikeAt = uint32_t(nowMs);
  // A raw safety action and the configured missing-input fallback retain precedence.
  decision.winner = 0;
  decision.rules[0].action = 100;
  decision.percent = 100;
  verdict(100);
  assert(decision.percent == 100);
  decision.rules[0].action = -1;
  decision.missingMask = 1;
  decision.percent = 65;
  assert(verdict(0,false)["medians"][0]["reason"] == "left_unavailable" && decision.percent == 65);
  decision.missingMask = 0;
  expression["median_samples"] = 5;
  assert(parse());
  assert(verdict(100)["medians"][0]["reason"] == "window_incomplete");
  for (unsigned i=0; i<2; ++i) {
    nowMs = uint32_t(nowMs + 30000);
    founderHistory::loop();
  }
  assert(verdict(100)["medians"][0]["value"] == 100);
  assert(decision.conditionResult == founderAutomation::ConditionResult::True);
  assert(verdict(100,true,false)["medians"][0]["reason"] == "left_unavailable");
  assert(founderHistory::measuredMedian(config.rules[0].source, "climate.temperature_c", spikeAt, 3).value == 20);
  assert(founderHistory::measuredMedian("missing", "climate.temperature_c", nowMs, 3).available == false);
  nowMs = uint32_t(nowMs + 45001);
  assert(verdict(100)["medians"][0]["reason"] == "too_old");
  founderHistory::loop();
  assert(verdict(100)["medians"][0]["reason"] == "sample_gap");
  JsonDocument canonical;
  founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
  assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
  for (int width : {0, 1, 4, 6}) { expression["median_samples"] = width; assert(!parse()); }
  expression["median_samples"] = 3;
  expression["right_rule"] = 0;
  assert(!parse());
  founderHistory::begin();
  assert(!founderHistory::measuredMedian(config.rules[0].source, "climate.temperature_c", nowMs, 3).available);
  std::cout << "Median rule guard: spike, step, stale input, gaps, wrap, reset and raw safety precedence passed\n";
}

static void checkHistoryTrendCondition() {
  founderHistory::begin();
  founderAutomation::Config config{};
  config.count = 1;
  config.rules[0].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
  JsonDocument expression;
  assert(!deserializeJson(expression, R"({"op":"trend_above","rule":0,"minutes":1,"per_minute":1})"));
  founderAutomation::Decision live{};
  live.rules[0].input = {24, true, 0};
  auto verdict = [&]() {
    assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
    live.evaluatedAt = uint32_t(nowMs);
    JsonDocument report;
    founderAutomation::ConditionTrace trace;
    trace.evidenceOwner = report.to<JsonObject>();
    founderAutomation::applyConfiguredCondition(config, live, {}, &trace);
    return report;
  };
  nowMs = UINT32_MAX - 45000;
  assert(verdict()["trends"][0]["reason"] == "window_incomplete");
  founderDevices::replaySensorSkew = 0;
  for (float value : {18.f, 19.f, 20.f}) {
    founderDevices::replayTemperature = value;
    founderHistory::loop();
    if (value < 20) nowMs = uint32_t(nowMs + 30000);
  }
  auto report = verdict();
  assert(live.conditionResult == founderAutomation::ConditionResult::True);
  assert(report["trends"][0]["samples"] == 3 && report["trends"][0]["per_minute"] == 2);
  assert(report["trends"][0]["first_sample_ms"] == UINT32_MAX - 45000);
  expression["per_minute"] = 2.0000001;
  verdict();
  assert(live.conditionResult == founderAutomation::ConditionResult::False);
  expression["op"] = "trend_below";
  expression["per_minute"] = 3;
  verdict();
  assert(live.conditionResult == founderAutomation::ConditionResult::True);
  JsonDocument canonical;
  founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
  assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
  founderHistory::appendAutomationReplay(report["replay"].to<JsonObject>(), config, true, 5, config.condition);
  const auto frames = report["replay"]["frames"].as<JsonArrayConst>();
  assert(frames.size() == 3 && frames[0]["condition_result"] == "UNKNOWN" && frames[2]["condition_result"] == "TRUE");
  nowMs = uint32_t(nowMs + 45001);
  assert(verdict()["trends"][0]["reason"] == "too_old");
  founderHistory::loop();
  assert(verdict()["trends"][0]["reason"] == "sample_gap");
  nowMs = uint32_t(nowMs + 30000);
  founderDevices::replaySensorSkew = -1;
  founderHistory::loop();
  assert(verdict()["trends"][0]["reason"] == "sample_missing");
  live.rules[0].input.valid = false;
  assert(verdict()["trends"][0]["reason"] == "left_unavailable");
  founderHistory::begin();
  live.rules[0].input.valid = true;
  founderDevices::replaySensorSkew = 0;
  expression["op"] = "trend_below";
  expression["minutes"] = 15;
  expression["per_minute"] = 0;
  for (unsigned i = 0; i <= 30; ++i) {
    nowMs = uint32_t(nowMs + 30000);
    founderDevices::replayTemperature = 25.f - float(i) / 2;
    founderHistory::loop();
  }
  auto falling = verdict();
  assert(falling["trends"][0]["per_minute"] == -1 && falling["trends"][0]["samples"] == 31);
  assert(live.conditionResult == founderAutomation::ConditionResult::True);
  expression["minutes"] = 5;
  auto shorter = verdict();
  assert(shorter["trends"][0]["per_minute"] == -1 && shorter["trends"][0]["samples"] == 11);
  for (unsigned i = 0; i < 11; ++i) {
    nowMs = uint32_t(nowMs + 30000);
    founderDevices::replayTemperature = 0;
    founderHistory::loop();
  }
  expression["per_minute"] = -1e-8;
  assert(verdict()["trends"][0]["per_minute"] == 0);
  assert(live.conditionResult == founderAutomation::ConditionResult::False);
  founderHistory::begin();
  assert(verdict()["trends"][0]["reason"] == "window_incomplete");
  expression["minutes"] = 2;
  assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  founderHistory::begin();
  nowMs = UINT32_MAX - 45000;
  assert(!deserializeJson(expression, R"({"op":"mean_above","rule":0,"minutes":1,"value":26})"));
  for (auto offset : {0U, 30000U, 70000U}) {
    nowMs = uint32_t(UINT32_MAX - 45000 + offset);
    founderDevices::replayTemperature = offset ? 30.f : 0.f;
    founderHistory::loop();
    auto evidence = verdict();
    if (offset < 70000) assert(evidence["window_means"][0]["reason"] == "window_incomplete");
    else {
      assert(live.conditionResult == founderAutomation::ConditionResult::True);
      assert(evidence["window_means"][0]["samples"] == 3);
      assert(fabs(evidence["window_means"][0]["value"].as<double>() - 1600.0 / 60) < .00001);
    }
  }
  expression["op"] = "mean_below";
  expression["value"] = 27;
  verdict();
  assert(live.conditionResult == founderAutomation::ConditionResult::True);
  founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
  assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
  founderHistory::appendAutomationReplay(report["replay"].to<JsonObject>(), config, true, 5, config.condition);
  assert(report["replay"]["frames"][0]["condition_result"] == "UNKNOWN");
  assert(report["replay"]["frames"][2]["condition_result"] == "TRUE");
  expression["value"] = 26;
  verdict();
  assert(live.conditionResult == founderAutomation::ConditionResult::False);
  nowMs = uint32_t(nowMs + 45001);
  assert(verdict()["window_means"][0]["reason"] == "too_old");
  founderHistory::loop();
  assert(verdict()["window_means"][0]["reason"] == "sample_gap");
  expression["minutes"] = 2;
  assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  std::cout << "Measured time means: clipped unequal intervals, warmup, gaps, wrap, replay and round trip passed\n";
  std::cout << "Saved trend predicates: measured rate, replay, thresholds, gaps and wrap passed\n";
}

static void checkHistoryReplayPolicy() {
  founderHistory::begin();
  founderAutomation::Config config{};
  config.count = founderAutomation::MaxRules;
  config.fallbackPercent = 7;
  auto policy = std::make_shared<founderAutomation::SourcePolicy>();
  policy->count = founderAutomation::MaxPolicySources;
  policy->quorum = 1;
  policy->maxSpread = 5;
  for (unsigned i = 0; i < policy->count; ++i)
    snprintf(policy->sources[i], sizeof(policy->sources[i]), "SHT4x@ch%u/0x44", i);
  for (auto& rule : config.rules) {
    strcpy(rule.source, policy->sources[0]);
    rule.signal = SIGNAL_CLIMATE_TEMPERATURE_C;
    rule.sourcePolicy = policy;
    rule.raise = false;
    rule.target = 18;
    rule.band = 8;
    rule.delaySeconds = 0;
  }
  nowMs = UINT32_MAX - 15000;
  for (float value : {24.f, NAN, 24.f, 24.f}) {
    founderDevices::replayTemperature = value;
    founderDevices::replaySensorSkew = 0;
    founderHistory::loop();
    nowMs = uint32_t(nowMs + 30000);
  }
  founderDevices::replaySensorSkew = -1;
  founderHistory::loop();
  const auto replay = [&] {
    JsonDocument report;
    founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, {}, 6);
    return report;
  };
  auto report = replay();
  auto frames = report["frames"];
  assert(frames.size() == 5 && frames[0]["demand_percent"] == 75 && frames[1]["demand_percent"] == 25);
  assert(frames[2]["demand_percent"] == 75 && frames[1]["missing_mask"] == 0);
  auto sourcePolicy = report["source_policy"];
  assert(sourcePolicy["priority"] == 6 && sourcePolicy["sources"].size() == 8 && sourcePolicy["quorum"] == 1);
  assert(frames[0]["source_selection"][0] == 0 && frames[1]["source_selection"][0] == 1);
  assert(frames[1]["source_selection"][1] == "fallback" && frames[1]["source_selection"][2] == "MISSING");
  assert(frames[2]["source_selection"][1] == "primary" && frames[4]["source_selection"][0].isNull());
  assert(frames[4]["source_selection"][1] == "below_quorum");
  assert(frames[4]["missing_mask"] == 63 && frames[4]["demand_percent"] == 7);
  config.rules[0].signal = SIGNAL_CLIMATE_HUMIDITY_PCT;
  report = replay();
  assert(report["frames"][0]["missing_mask"] == 1 && report["frames"][1]["missing_mask"] == 1);
  std::cout << "Retained replay: six shared eight-source policies, reserve, missing and distinct quantity passed\n";
}

static void checkHistoryReplaySkew() {
  founderHistory::begin();
  founderAutomation::Config config{};
  config.count = 2;
  strcpy(config.rules[0].source, "SHT4x@ch0/0x44");
  strcpy(config.rules[1].source, "SHT4x@ch1/0x44");
  for (unsigned i = 0; i < 2; ++i) config.rules[i].signal = SIGNAL_CLIMATE_TEMPERATURE_C;
  JsonDocument expression;
  assert(!deserializeJson(expression, R"({"op":"gt","rule":0,"right_rule":1})"));
  assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  nowMs = UINT32_MAX - 15000;
  for (int skew : {2000, 2001, 0}) {
    founderDevices::replaySensorSkew = skew;
    founderHistory::loop();
    nowMs = uint32_t(nowMs + 30000);
  }
  JsonDocument report;
  founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, config.condition);
  auto frames = report["frames"].as<JsonArrayConst>();
  assert(frames.size() == 3);
  for (unsigned i = 0; i < 3; ++i) {
    const char* expected = i == 1 ? "UNKNOWN" : "TRUE";
    assert(frames[i]["missing_mask"] == 0);
    assert(frames[i]["configured_condition_result"] == expected && frames[i]["condition_result"] == expected);
  }
  expression["lookback_minutes"] = 1;
  assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  JsonDocument canonical;
  founderAutomation::appendCondition(canonical.to<JsonObject>(), config.condition);
  assert(canonical.as<JsonObjectConst>() == expression.as<JsonObjectConst>());
  report.clear();
  founderHistory::appendAutomationReplay(report.to<JsonObject>(), config, true, 5, config.condition);
  frames = report["frames"].as<JsonArrayConst>();
  for (unsigned i = 0; i < 3; ++i) {
    const char* expected = i == 2 ? "TRUE" : "UNKNOWN";
    assert(frames[i]["configured_condition_result"] == expected && frames[i]["condition_result"] == expected);
  }
  founderAutomation::Decision live{};
  live.evaluatedAt = uint32_t(UINT32_MAX - 15000 + 60000);
  live.rules[0].input = {19, true, 0};
  live.percent = 90;
  founderAutomation::applyConfiguredCondition(config, live, {});
  assert(live.conditionResult == founderAutomation::ConditionResult::False && live.percent == 0);
  live.rules[0].input = {24, true, 0};
  live.percent = 90;
  founderAutomation::applyConfiguredCondition(config, live, {});
  assert(live.conditionResult == founderAutomation::ConditionResult::True && live.percent == 90);
  live.rules[0].input.sampleTimeKnown = false;
  founderAutomation::applyConfiguredCondition(config, live, {});
  assert(live.conditionResult == founderAutomation::ConditionResult::Unknown && live.percent == 0);
  founderWeb::begin();
  auto& server = *testWeb::started;
  server.arguments = {{"source", "SHT4x@ch1/0x44"}, {"signal", "climate.temperature_c"}, {"identity", "1"}, {"sample_ages", "1"}};
  auto selected = [&]() {
    readJsonRoute(server, "/api/v1/history");
    JsonDocument body;
    assert(!deserializeJson(body, server.body));
    return body;
  };
  auto snapshot = selected();
  assert(server.code == 200 && snapshot["capture"]["cube_id"] == founderApp::deviceId() &&
         snapshot["capture"]["boot_session_id"] == founderApp::bootSession());
  assert(snapshot["samples"].size() == 3 && snapshot["series"].size() == 1);
  auto ages = snapshot["series"][0]["sample_age_ms"].as<JsonArrayConst>();
  assert(ages.size() == 3 && ages[0] == 2000 && ages[1] == 2001 && ages[2] == 0);
  auto timings = statusJson();
  assert(timings["history_http_timing"]["sensor_series"]["response_count"] == 1 &&
         timings["history_http_timing"]["live"].isUnbound());
  server.arguments["identity"] = "0";
  founderDevices::replaySensorSkew = -1;
  founderHistory::loop();
  snapshot = selected();
  assert(snapshot["capture"].isUnbound() && snapshot["series"][0]["values"].size() == 4);
  assert(snapshot["series"][0]["values"][3].isNull() && snapshot["series"][0]["sample_age_ms"][3].isNull());
  server.arguments["source"] = "absent";
  assert(selected()["error"] == "HISTORY_SERIES_NOT_FOUND" && server.code == 404);
  server.arguments = {{"source", "SHT4x@ch1/0x44"}, {"sample_ages", "1"}};
  assert(selected()["error"] == "HISTORY_SERIES_QUERY" && server.code == 400);
  server.arguments.clear();
  auto bulk = selected();
  assert(server.code == 200 && bulk["capture"].isUnbound() && bulk["series"].size() > 1);
  for (auto series : bulk["series"].as<JsonArrayConst>()) assert(series["sample_age_ms"].isUnbound());
  const uint32_t first = UINT32_MAX - 15000;
  assert(!founderHistory::pastReading("SHT4x@ch0/0x44", "climate.temperature_c", first - 1).available);
  auto older = founderHistory::pastReading("SHT4x@ch1/0x44", "climate.temperature_c", first + 28000);
  assert(older.available && older.value == 20 && older.captureUptime == first && older.sampleAge == 2000);
  assert(!founderHistory::pastReading("SHT4x@ch1/0x44", "climate.temperature_c", first + 28001).available);
  assert(!founderHistory::pastReading("SHT4x@ch2/0x44", "climate.temperature_c", first).available);
  assert(!founderHistory::pastReading("SHT4x@ch1/0x44", "climate.humidity_pct", first).available);
  auto evidence = [&](uint32_t now, bool known) {
    live.evaluatedAt = now;
    live.rules[0].input.sampleTimeKnown = known;
    JsonDocument out;
    founderAutomation::ConditionTrace trace;
    trace.evidenceOwner = out.to<JsonObject>();
    founderAutomation::applyConfiguredCondition(config, live, {}, &trace);
    return out;
  };
  auto traced = evidence(first + 60000, true);
  assert(traced["historical_operands"].size() == 1);
  auto item = traced["historical_operands"][0].as<JsonObjectConst>();
  assert(item["reason"] == "available" && item["value"] == 20 && item["target_uptime_ms"] == first &&
         item["capture_uptime_ms"] == first && item["sampled_at_ms"] == first - 2000);
  assert(evidence(first + 88001, true)["historical_operands"][0]["reason"] == "too_old");
  assert(evidence(first, true)["historical_operands"][0]["reason"] == "no_capture");
  assert(evidence(first, false)["historical_operands"][0]["reason"] == "left_unavailable");
  for (int invalid : {0, 60, -1}) {
    expression["lookback_minutes"] = invalid;
    assert(!founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  }
  expression.remove("lookback_minutes");
  assert(founderAutomation::parseCondition(expression.as<JsonObjectConst>(), config, config.condition));
  founderAutomation::Decision unknownTime{};
  unknownTime.rules[0].input = {24, true, 0, false};
  unknownTime.rules[1].input = {20, true, 0};
  assert(founderAutomation::evaluateCondition(config.condition, config, unknownTime) == founderAutomation::ConditionResult::Unknown);
  std::cout << "Founder history replay preserves cross-source age skew across uptime wrap\n";
}
