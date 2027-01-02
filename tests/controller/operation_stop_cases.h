#pragma once

// These checks run in fresh host processes. Fault injection is limited to the
// selected record so the independent Pause writes can still be verified.
static void checkPulseReadback(bool event, bool marker, bool transient) {
  JsonDocument config;
  assert(!deserializeJson(config, rebootConfig));
  config["equipment"][0]["max_daily_runtime_ms"] = 1000;
  String body;
  serializeJson(config, body);
  assert(run(body.c_str()) && founderApp::setRest(false));
  nowMs = 600000;
  const auto pin = founder::OUTPUTS[1].pin;
  const auto before = highWrites[pin];
  assert(run(R"({"cmd":"set_device","id":"dev2","percent":70})"));
  assert(run(R"({"cmd":"set_fan_manual","fan":1,"percent":50})"));
  assert(founderOutputs::applied(0) == 100 && founderOutputs::applied(3) == 70);
#ifdef GROVA_TEST_REAL_FANS
  fan_loop();
  assert(driverPwm[0] > 0);
#endif
  const auto key = event ? (marker ? "founder-devices/events-used" : "founder-devices/events")
                         : "founder-devices/pump-budget";
  testNvs::afterWrite = [&](const std::string& written) {
    if (written != key) return;
    if (event && !transient) testNvs::data.at(written).back() ^= 1;
    else testNvs::failReadKey = written;
  };
  const char* pulse = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"readback"})";
  assert(!run(pulse));
  testNvs::afterWrite = {};
  testNvs::failReadKey.clear();
  assert(testNvs::data.count(key));
  const auto failed = statusJson();
  const auto record = failed["pump_records"][event ? "manual_events" : "pump_budget"];
  assert(!record.isUnbound() && record.isNull());
  if (event) {
    assert(!founderEquipment::settingsReady() && restMode_isEnabled());
    assert(failed["schedule_run_enabled"] == false && failed["schedule_resume_pending"] == false);
    assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{1});
    assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
    assert(!founderApp::setRest(false));
  } else {
    // Loss of the per-pump budget alone must not interrupt unrelated loads.
    assert(founderEquipment::pumpBudgetRepairNeeded() && !restMode_isEnabled());
  }
  auto checkLoads = [&]() {
    assert(founderOutputs::applied(0) == (event ? 0 : 100));
    assert(founderOutputs::applied(3) == (event ? 0 : 70));
#ifdef GROVA_TEST_REAL_FANS
    assert((driverPwm[0] == 0) == event);
#else
    assert(manualFans[0] == (event ? 0 : 50));
#endif
  };
  checkLoads();
  nowMs += 60000;
  founderApp::loop();
  checkLoads();
  assert(!run(pulse));
  assert(highWrites[pin] == before && founderOutputs::applied(1) == 0);
  if (transient) {
    // The journal itself is healthy again. Only the persisted Pause can block resume.
    founderApp::bootSafetyBegin("POWER_ON");
    founderApp::settingsBegin();
    founderOutputs::begin();
    founderEquipment::begin();
    founderApp::finishBootAcceptance();
    founderApp::loop();
    const auto restored = statusJson();
    assert(founderEquipment::settingsReady() && restMode_isEnabled());
    assert(restored["schedule_run_enabled"] == false && restored["schedule_resume_pending"] == false);
    checkLoads();
  }
}

#ifdef GROVA_TEST_REAL_FANS
// Use the production fan driver, with ledcWrite and flash replaced by host
// observations. Zero demand alone leaves the previous PWM on the hardware.
static void checkStopBeforeWrite(const char* config, bool stopAll, bool rejectLedger) {
  minuteOfDay = 450;
  JsonDocument plan;
  assert(!deserializeJson(plan, config));
  auto fans = plan["fan_ports"].to<JsonArray>();
  for (const char* name : {"Zuluft", "Abluft"}) {
    auto entry = fans.add<JsonObject>();
    entry["enabled"] = true;
    entry["name"] = name;
  }
  String body;
  serializeJson(plan, body);
  assert(run(body.c_str()));
  assert(run(R"({"cmd":"set_fan_manual","fan":1,"percent":50})"));
  assert(run(R"({"cmd":"set_fan_manual","fan":2,"percent":60})"));
  nowMs = 600000;
  minuteOfDay = 480;
  founderApp::loop();
  fan_loop();
  assert(driverPwm[0] && driverPwm[1] && founderOutputs::applied(1) == 100);
  nowMs += 100;
  unsigned writes = 0;
  testNvs::afterWrite = [&](const std::string& key) {
    for (int duty : driverPwm) assert(duty == 0);
    for (unsigned i = 0; i < 5; ++i) assert(!founderOutputs::applied(i));
    if (writes++ == 0) {
      assert(key == "founder-devices/plan-ledger");
      nowMs += 600;
      if (rejectLedger) testNvs::failReadKey = key;
    }
  };
  if (stopAll) assert(run(R"({"cmd":"stop_all"})"));
  else assert(founderApp::setRest(true));
  testNvs::afterWrite = {};
  testNvs::failReadKey.clear();
  assert(writes && restMode_isEnabled() && founderEquipment::settingsReady() != rejectLedger);
  assert(statusJson()["schedule_run_enabled"] == false);
  assert(!driverPwm[0] && !driverPwm[1]);
}
#endif
