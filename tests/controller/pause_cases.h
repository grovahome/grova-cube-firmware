#pragma once

static void checkBlockedRest(uint8_t originalRest, const char* snapshot) {
  founderApp::finishBootAcceptance();
  assert(!confirmCalls && !restMode_settingsReady());
  nowMs = 600000;
  minuteOfDay = 481;
  founderApp::loop();
  assert(restMode_isEnabled() && !statusJson()["schedule_resume_pending"].as<bool>());
  assert(!founderApp::setRest(false));
  for (unsigned port : {0U, 1U}) assert(!highWrites[founder::OUTPUTS[port].pin]);
  assert(statusJson()["pause_save_failed"] == true);
  assert(testNvs::data.at("founder-app/operation").size() == 2 * sizeof(uint32_t));
  // The next process can read the original Rest byte again.
  assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{originalRest});
  saveNvs(snapshot);
}

static void checkPauseSaveWarning() {
  assert(run(R"({"cmd":"configure_equipment","equipment":[{"id":"dev1","profile":"switch","name":"Light","output":"OUT12_1","voltage":12}]})"));
  assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
  assert(run(R"({"cmd":"set_device","id":"dev1","state":true})") && founderOutputs::applied(0) == 100);
  testNvs::failKey = "founder-app/operation";
  assert(!run(R"({"cmd":"stop_all"})"));
  auto status = statusJson();
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
  assert(status["healthy"] == false && status["warning"] == "PAUSE_SAVE_FAILED" &&
         status["pause_save_failed"] == true && status["schedule_run_enabled"] == false);
  assert(status["pause_save_reason"] == "INTENT_INVALID");
  assert(founderApp::activeFaultMask() != 0);
  founderApp::loop();
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
  testNvs::failKey.clear();
  assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
  status = statusJson();
  assert(status["healthy"] == true && status["warning"] == "OK" &&
         status["pause_save_failed"] == false && status["rest_mode"]["enabled"] == true);
  assert(status["pause_save_reason"].isUnbound());
  assert(founderApp::activeFaultMask() == 0);
  assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
  testNvs::failKey = "vgrow-rest/enabled";
  assert(!run(R"({"cmd":"stop_all"})"));
  assert(statusJson()["pause_save_reason"] == "REST_INVALID");
  testNvs::failKey.clear();
  testNvs::failWrites = true;
  assert(!run(R"({"cmd":"stop_all"})"));
  assert(statusJson()["pause_save_reason"] == "SAVE_UNCONFIRMED");
  testNvs::failWrites = false;
  assert(run(R"({"cmd":"stop_all"})") && statusJson()["pause_save_reason"].isUnbound());
  std::cout << "Founder incomplete Pause storage warning, stop and explicit retry passed\n";
}

static void checkPauseReleaseStorage() {
  constexpr char Release[] = R"({"cmd":"set_rest_mode","enabled":false})";
  constexpr char Pause[] = R"({"cmd":"stop_all"})";
  constexpr char RestKey[] = "vgrow-rest/enabled";
  constexpr char IntentKey[] = "founder-app/operation";
  minuteOfDay = 490;
  assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
  founderApp::loop();
  assert(founderOutputs::applied(0) == 100);

  const auto releaseRecord = testNvs::data.at(IntentKey);
  testNvs::failKey = RestKey;
  assert(!run(Pause));
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
  const auto pauseRecord = testNvs::data.at(IntentKey);
  assert(pauseRecord != releaseRecord);
  assert(!run(Release));
  assert(testNvs::data.at(IntentKey) == pauseRecord);
  testNvs::failKey.clear();

  const auto reboot = [] {
    founderApp::bootSafetyBegin("POWER_ON");
    founderApp::settingsBegin();
    founderOutputs::begin();
    founderEquipment::begin();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    founderApp::loop();
  };
  const auto checkPaused = [] {
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    const auto status = statusJson();
    assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
  };
  reboot();
  checkPaused();

  testNvs::afterWrite = [&](const std::string& key) {
    if (key != IntentKey) return;
    const auto& rest = testNvs::data.at(RestKey);
    assert(rest.size() == 1 && rest.front() == 1);
    // Simulate losing the final Rest write after the Run record commits.
    testNvs::failKey = RestKey;
  };
  assert(!run(Release));
  testNvs::afterWrite = {};
  assert(testNvs::data.at(IntentKey) == releaseRecord);
  testNvs::failKey.clear();
  reboot();
  checkPaused();

  failFanSave = true;
  assert(run(Pause) == false);
  assert(!run(Release));
  assert(testNvs::data.at(IntentKey) == pauseRecord);
  failFanSave = false;
  reboot();
  checkPaused();
  assert(run(Release));
  reboot();
  assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);

  // A full-length record with a damaged complement must fail closed as well.
  assert(run(R"({"cmd":"set_targets","temperature_c":26,"humidity_pct":54})"));
  const auto equipmentRevision = statusJson()["equipment_revision"].as<unsigned>();
  testNvs::data.at(IntentKey).back() ^= 1;
  const auto damagedIntent = testNvs::data.at(IntentKey);
  reboot();
  checkPaused();
  auto damaged = statusJson();
  assert(damaged["settings_checks"]["application"] == false &&
         damaged["pause_save_failed"] == true && damaged["warning"] == "PAUSE_SAVE_FAILED" &&
         damaged["targets"]["temperature_c"] == 26);
  assert(!run(Release));
  testNvs::failKey = IntentKey;
  assert(!run(Pause));
  assert(testNvs::data.at(IntentKey) == damagedIntent);
  checkPaused();
  assert(statusJson()["pause_save_failed"] == true);
  testNvs::failKey.clear();
  assert(run(Pause));
  assert(testNvs::data.at(IntentKey) == pauseRecord);
  reboot();
  checkPaused();
  const auto repaired = statusJson();
  assert(repaired["settings_checks"]["application"] == true &&
         repaired["pause_save_failed"] == false && repaired["equipment_revision"] == equipmentRevision &&
         repaired["targets"]["temperature_c"] == 26);
  assert(run(Release));
  founderApp::loop();
  assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
  for (const std::vector<uint8_t>& broken : std::vector<std::vector<uint8_t>>{{2}, {255}, {0, 1}}) {
    testNvs::data[RestKey] = broken;
    reboot();
    checkPaused();
    const auto invalid = statusJson();
    assert(invalid["settings_checks"]["pause"] == false && testNvs::data.at(RestKey) == broken);
    // The dashboard must offer a Pause retry even though a release is disabled.
    assert(invalid["pause_save_failed"] == true && invalid["warning"] == "PAUSE_SAVE_FAILED");
    assert(!run(Release));
    testNvs::failKey = RestKey;
    assert(!run(Pause) && testNvs::data.at(RestKey) == broken);
    testNvs::failKey.clear();
    assert(run(Pause) && statusJson()["settings_checks"]["pause"] == true);
    assert(statusJson()["pause_save_failed"] == false);
    reboot();
    checkPaused();
    assert(run(Release));
    founderApp::loop();
    assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
  }
  // A full byte count from putBytes is insufficient if the readback disagrees.
  assert(run(Pause));
  for (size_t offset = 0; offset < releaseRecord.size(); ++offset) {
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == IntentKey) testNvs::data.at(key).at(offset) ^= 1;
    };
    assert(!run(Release));
    testNvs::afterWrite = {};
    checkPaused();
    assert(testNvs::data.at(RestKey).at(0) == 1);
    assert(statusJson()["pause_save_failed"] == true);
    assert(!run(Release));
    assert(run(Pause));
  }
  testNvs::failReadKey = IntentKey;
  assert(!run(Release));
  testNvs::failReadKey.clear();
  checkPaused();
  reboot();
  checkPaused();
  assert(run(Pause));
  assert(run(Release));
  testNvs::afterWrite = [&](const std::string& key) {
    if (key == IntentKey) testNvs::data.at(key).pop_back();
  };
  assert(!run(Pause));
  testNvs::afterWrite = {};
  checkPaused();
  assert(!run(Release));
  assert(run(Pause));
  assert(run(Release));
  assert(run(Pause));
  testNvs::data.at(RestKey)[0] = 0;  // Cached Pause no longer agrees with flash.
  assert(!run(Release));
  assert(testNvs::data.at(IntentKey) == pauseRecord);
  checkPaused();
  assert(run(Pause));
  for (bool unreadable : {false, true}) {
    testNvs::afterWrite = [&](const std::string& key) {
      if (key != RestKey) return;
      if (unreadable) testNvs::failReadKey = key;
      else testNvs::data.at(key)[0] = 1;
    };
    assert(!run(Release));
    testNvs::afterWrite = {};
    testNvs::failReadKey.clear();
    checkPaused();
    assert(testNvs::data.at(IntentKey) == pauseRecord);
    assert(!restMode_settingsReady());
    assert(statusJson()["pause_save_failed"] == true);
    reboot();
    checkPaused();
    assert(run(Pause));
  }
  testNvs::afterWrite = [&](const std::string& key) {
    if (key == RestKey) {
      testNvs::failReadKey = key;
      testNvs::failKey = IntentKey;
    }
  };
  assert(!run(Release));
  testNvs::afterWrite = {};
  checkPaused();
  assert(statusJson()["pause_save_failed"] == true);
  testNvs::failReadKey.clear();
  testNvs::failKey.clear();
  assert(run(Pause));
  assert(statusJson()["pause_save_failed"] == false);
  reboot();
  checkPaused();
  assert(run(Release));
  std::cout << "Founder split Pause/release storage, write verification, cold restart and corrupt intent repair passed\n";
}

static void checkPauseInterlock() {
  assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Secured light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
  assert(!restMode_isEnabled() && statusJson()["schedule_run_enabled"] == true);
  testing = true;
  assert(restMode_setEnabled(true, false));
  founderApp::loop();
  assert(statusJson()["schedule_resume_pending"] == true);
  assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
  assert(run(R"({"cmd":"set_rest_mode","enabled":true})"));
  auto status = statusJson();
  assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
  testing = false;
  founderApp::loop();
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);

  assert(run(R"({"cmd":"set_rest_mode","enabled":false})"));
  founderOutputs::inhibit();
  assert(restMode_setEnabled(true, false));
  assert(run(R"({"cmd":"stop_all","cmd_id":"interlocked-stop","expires_at_s":1800000010})", true));
  assert(founderOutputs::inhibited() && restMode_isEnabled());
  assert(!run(R"({"cmd":"set_rest_mode","enabled":false})"));
  founderApp::bootSafetyBegin("POWER_ON");
  founderApp::settingsBegin();
  founderOutputs::begin();
  founderApp::loop();
  status = statusJson();
  assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
  std::cout << "Founder explicit Pause revokes automatic recovery during WLAN and OTA interlocks\n";
}
