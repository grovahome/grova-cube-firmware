#pragma once

// Compare a PWM and a 0–10 V fan on the same input, including requests at
// the driver boundary. A Pause must block normal, fallback and limit demand.
static void checkRuleResume() {
  nowMs = UINT32_MAX - 23000;
  JsonDocument cfg;
  assert(!deserializeJson(cfg, R"({"cmd":"configure_equipment","equipment":[{
    "id":"dev1","profile":"fan_0_10v","output":"0_10V_OUT_1","name":"Vent","mode":"automatic",
    "automation":{"fallback_percent":20,"rules":[{"signal":"climate.temperature_c","source":"SHT4x@ch0/0x44",
    "direction":"lower","target":24,"band":4,"hysteresis":0.5,"delay_s":5,"maximum":30,"above_percent":80}]}}],
    "fan_ports":[{"enabled":true,"name":"PWM","mode":"automatic"},{"enabled":false,"name":"Unused"}]})"));
  cfg["fan_ports"][0]["automation"].set(cfg["equipment"][0]["automation"]);
  String command;
  serializeJson(cfg, command);
  assert(run(command.c_str()));
  const auto publish = [](float value) {
    signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, value, "SHT4x@ch0/0x44");
  };
  const auto pass = [](unsigned elapsed, int demand, unsigned pending) {
    nowMs += elapsed;
    founderApp::loop();
    const bool paused = restMode_isEnabled();
    const int output = paused ? 0 : demand;
    assert(manualFans[0] == output && founderOutputs::applied(3) == output);
    auto status = statusJson();
    for (const char* key : {"equipment", "fan_ports"}) {
      auto a = status[key][0]["automation_status"].as<JsonObjectConst>();
      assert(a["execution_block"] == (paused ? "REST" : "NONE"));
      assert(a["demand_percent"] == demand && a["rules"][0]["pending_ms"] == pending);
    }
  };

  assert(founderApp::setRest(false));
  publish(28);
  pass(0, 0, 5000);
  nowMs += 1000;
  assert(founderApp::setRest(true));
  pass(20000, 20, 0);  // The last good input expired during Pause.
  nowMs += 500;
  publish(28);
  assert(founderApp::setRest(false));
  pass(0, 0, 5000);
  pass(4999, 0, 1);   // Cross millis wrap before the full delay expires.
  pass(1, 100, 0);

  assert(founderApp::setRest(true));
  publish(31);
  pass(0, 100, 0);
  pass(5000, 80, 0);  // Continuously fresh readings can finish their delay in Pause.
  assert(founderApp::setRest(false));
  pass(0, 80, 0);
  std::cout << "PWM and 0–10 V rule delay, loss, fallback and limits across Pause and wrap passed\n";
}

static void checkPolicyCapability() {
  JsonDocument draft;
  assert(!deserializeJson(draft, R"({"slot":0,"configuration":{"expected_revision":0,
    "equipment":[{"id":"dev1","name":"Lamp","profile":"light_0_10v","output":"0_10V_OUT_1","mode":"automatic",
      "automation":{"rules":[{"signal":"distance.mm","source":"mqtt/yard","target":300,"direction":"lower",
        "source_policy":{"signal":"distance.mm","quorum":1,"max_spread":20,"sources":["mqtt/yard","mqtt/room"]}}]}}]}})"));
  auto config = draft["configuration"].as<JsonObject>();
  auto automation = config["equipment"][0]["automation"].as<JsonObject>();
  auto rule = automation["rules"][0].as<JsonObject>();
  auto policy = rule["source_policy"].as<JsonObject>();
  auto sources = policy["sources"].as<JsonArray>();
  constexpr char Laser[] = "VL53L0X@ch0/0x29";
  constexpr char Quorum[] = "Quorum requires enough sources with known sample times";
  constexpr char Range[] = "Rule target, limit or curve input outside sensor range";
  const auto stored = testNvs::data;
  const auto check = [&](const char* expected) {
    String message, body, output;
    const bool accepted = !expected;
    assert(founderEquipment::configure(config, message, true) == accepted);
    serializeJson(draft, body);
    assert(founderEquipment::previewAutomationDraft(body, output) == (accepted ? 200 : 400));
    JsonDocument result;
    assert(!deserializeJson(result, output));
    if (!accepted) {
      assert(message == expected && result["message"] == expected);
      for (bool backup : {false, true}) {
        assert(!founderEquipment::configure(config, message, false, backup) && message == expected);
      }
    }
    assert(testNvs::data == stored);
    return result;
  };
  const auto preview = [&](bool possible) {
    String body, output;
    serializeJson(policy, body);
    assert(founderApp::previewSensorRedundancy(body, output) == (possible ? 200 : 400));
    JsonDocument result;
    assert(!deserializeJson(result, output));
    if (!possible) assert(result["error"] == "SENSOR_POLICY_INVALID" && result["message"] == Quorum);
  };

  // A previously saved rule remains decodable even if a new save would be rejected.
  founderAutomation::Config old;
  String message;
  assert(founderAutomation::parse(automation, old, true, false, 0, message));
  check(Quorum);
  preview(false);
  sources[1] = Laser;
  policy["quorum"] = 2;
  check(Quorum);
  preview(false);
  policy["quorum"] = 1;
  preview(true);
  check(nullptr);  // A supported but unplugged laser is still a possible source.
  rule["target"] = 3000;
  check(Range);
  rule["target"] = 300;
  rule["minimum"] = 29;
  check(Range);
  rule["minimum"] = 30;
  rule["maximum"] = 2001;
  check(Range);
  rule["maximum"] = 2000;
  auto curve = rule["curve"].to<JsonArray>();
  curve[0]["input"] = 30; curve[0]["percent"] = 0;
  curve[1]["input"] = 2001; curve[1]["percent"] = 100;
  check(Range);
  curve[1]["input"] = 2000;
  signalRegistry_publish(SIGNAL_DISTANCE_MM, 345, Laser);
  draft["test_readings"].add(300);  // A hypothetical MQTT value also lacks a precise sample time.
  auto simulated = check(nullptr);
  assert(simulated["automation_status"]["rules"][0]["selected_source"] == Laser);
  sources[0] = "VL53L0X@ch1/0x29";
  rule["source"] = sources[0];
  policy["quorum"] = 2;
  check(nullptr);
  preview(true);
  rule.remove("source_policy");
  rule.remove("curve");
  rule.remove("maximum");
  rule["target"] = 3000;
  rule["source"] = "mqtt/yard";
  check(nullptr);  // Exact MQTT bindings have their own range and do not require a quorum.
  std::cout << "Redundancy timing capability, fallback ranges and single MQTT inputs passed\n";
}

static void checkPumpWindow() {
  JsonDocument cfg;
  assert(!deserializeJson(cfg, R"({"cmd":"configure_equipment","equipment":[{
    "id":"dev1","profile":"pump","output":"OUT5_1","name":"Water","voltage":5,"max_runtime_ms":2000,
    "plan":{"enabled":true,"slots":[{"start_minute":480,"runtime_ms":1000},
    {"start_minute":500,"runtime_ms":1000},{"start_minute":520,"runtime_ms":1000}]}}]})"));
  auto plan = cfg["equipment"][0]["plan"].as<JsonObject>();
  const auto save = [&](unsigned window, unsigned baseline) {
    plan["catch_up_minutes"] = window;
    String command;
    serializeJson(cfg, command);
    assert(restMode_isEnabled() && run(command.c_str()));
    const auto expected = baseline == UINT32_MAX ? baseline : founderSchedule::token(getDateKey(), baseline);
    assert(statusJson()["equipment"][0]["plan"]["since_token"] == expected);
  };
  const auto resume = [] {
    assert(founderApp::setRest(false));
    founderApp::loop();
  };
  const auto& starts = highWrites[founder::OUTPUTS[1].pin];
  nowMs = 90000;
  minuteOfDay = 470;
  save(0, 470);
  nowMs += 1200000;
  testEpoch += 1200;
  minuteOfDay = 490;
  founderApp::loop();
  save(15, 490);  // Enabling catch-up at 08:10 must not activate the 08:00 pulse.
  founderEquipment::begin();
  resume();
  assert(!starts && !founderOutputs::applied(1));
  assert(statusJson()["equipment"][0]["last_run"]["state"] == "NONE");

  assert(founderApp::setRest(true));
  nowMs += 720000;
  testEpoch += 720;
  minuteOfDay = 502;
  save(5, 490);  // A narrower or unchanged window keeps a still-eligible due pulse.
  save(5, 490);
  resume();
  assert(starts == 1 && founderOutputs::applied(1) == 100);
  assert(statusJson()["equipment"][0]["last_run"]["scheduled_minute"] == 500);
  nowMs += 1000;
  testTimer::fire();
  founderApp::loop();
  assert(!founderOutputs::applied(1) && founderApp::setRest(true));
  save(15, 502);
  minuteOfDay = 500;
  testEpoch -= 120;
  save(30, 502);  // A clock rollback cannot move the baseline back.
  resume();
  assert(starts == 1 && !founderOutputs::applied(1));

  assert(founderApp::setRest(true));
  clockReady = false;
  save(60, UINT32_MAX);
  clockReady = true;
  minuteOfDay = 522;
  testEpoch += 1320;
  nowMs += 1320000;
  resume();
  assert(starts == 1 && !founderOutputs::applied(1));
  assert(statusJson()["equipment"][0]["plan"]["since_token"] == founderSchedule::token(getDateKey(), 522));
  std::cout << "Pulse catch-up edits, rollback, unknown time and consumed guards passed\n";
}
