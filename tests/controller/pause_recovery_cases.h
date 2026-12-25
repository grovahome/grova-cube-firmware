#pragma once

// Write a real settings snapshot and consume it in a new process. Failures
// are removed before reboot, so the former release could become readable.
static int checkPauseRecovery(int argc, char** argv) {
  constexpr char Rest[] = "vgrow-rest/enabled";
  constexpr char Intent[] = "founder-app/operation";
  constexpr char Block[] = "founder-app/resume-block";
  constexpr char Pause[] = R"({"cmd":"set_rest_mode","enabled":true})";
  constexpr char Release[] = R"({"cmd":"set_rest_mode","enabled":false})";
  assert(argc >= 3);
  const std::string mode(argv[2]);
  minuteOfDay = 490;
  if (mode == "reboot") {
    founderApp::loop();
    const auto status = statusJson();
    std::cout << "Recovery on power-up: Pause=" << restMode_isEnabled()
              << ", output=" << founderOutputs::applied(0) << std::endl;
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    assert(status["pause_save_failed"] == true && status["settings_checks"]["application"] == false);
    assert(status["pause_save_reason"] == "RECOVERY_INHERITED");
    assert(status["schedule_resume_pending"] == false && status["schedule_run_enabled"] == false);
    assert(!run(Release) && !founderApp::stationChangeAllowed());
    testNvs::failKey = Block;
    assert(!run(Pause) && !run(Release));
    assert(statusJson()["pause_save_reason"] == "RECOVERY_INHERITED");
    testNvs::failKey.clear();
    // A failed clear must not turn a block inherited from startup into
    // permission for an ordinary equipment save to clear it.
    const auto unchanged = testNvs::data;
    String response;
    assert(!founderApp::command(R"({"cmd":"configure_equipment","equipment":[]})", response, false));
    assert(strstr(response.c_str(), "PAUSE_REQUIRED") && testNvs::data == unchanged);
    assert(run(Pause) && !statusJson()["pause_save_failed"].as<bool>());
    assert(statusJson()["pause_save_reason"].isUnbound());
    founderApp::loop();
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    assert(run(Release));
    founderApp::loop();
    assert(!restMode_isEnabled() && founderOutputs::applied(0) == 100);
    return 0;
  }
  if (mode == "repair") {
    policyHealthy[1] = false;
    assert(!founderApp::canResume());
    const auto prior = founderApp::operationGeneration();
    const std::string repair = std::string(R"({"cmd":"repair_fan_policy","fan":2,"boot_session_id":")") +
                               founderApp::bootSession() + R"("})";
    assert(run(repair.c_str()) && restMode_isEnabled());
    String response;
    const auto unchanged = testNvs::data;
    assert(!founderApp::httpCommand(Release, response, prior));
    assert(strstr(response.c_str(), "CONTROL_CHANGED") && testNvs::data == unchanged);
    assert(founderApp::httpCommand(Release, response, founderApp::operationGeneration()));
    std::cout << "Fan policy repair rejected an older partially received release and accepted a fresh one\n";
    return 0;
  }

  assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[{"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,"plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}]})"));
  founderApp::loop();
  assert(founderOutputs::applied(0) == 100);
  if (mode == "active-stop") {
    testNvs::failKey = Intent;
    bool sawPause = false;
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == Rest) {
        assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
        sawPause = true;
      }
    };
    assert(!run(Release) && sawPause);
    testNvs::afterWrite = {};
    assert(testNvs::data.at(Rest) == std::vector<uint8_t>{1} && !testNvs::data.count(Block));
    std::cout << "Failed active release stopped the output before writing Pause\n";
    return 0;
  }
  if (mode == "fan") {
    failFanSave = true;
    assert(!run(Pause) && statusJson()["pause_save_failed"] == true);
    assert(statusJson()["pause_save_reason"] == "FAN_SAVE");
    failFanSave = false;
    assert(!founderApp::canResume() && !run(Release));
    assert(run(Pause) && run(Release));
    std::cout << "Failed fan stop save requires an explicit confirmed Pause before release\n";
    return 0;
  }
  assert(argc == 4);
  if (mode == "release-read" || mode == "release-commit") {
    assert(run(Pause));
    if (mode == "release-commit") testNvs::failCommitKey = Rest;
    testNvs::afterWrite = [&](const std::string& key) {
      if (key == Rest) {
        if (mode == "release-read") testNvs::failReadKey = Rest;
        testNvs::failKey = Intent;
      }
    };
    assert(!run(Release));
  } else {
    assert(mode == "pause" || mode == "stop" || mode == "retry" || mode == "active-release");
    testNvs::failKey = Rest;
    testNvs::secondFailKey = Intent;
    if (mode == "retry") {
      testNvs::afterWrite = [&](const std::string& key) {
        if (key == Block) {
          static unsigned attempts = 0;
          if (!attempts++) testNvs::data.erase(key);
        }
      };
    }
    const char* command = mode == "active-release" ? Release : mode == "pause" ? Pause : R"({"cmd":"stop_all"})";
    assert(!run(command));
  }
  testNvs::afterWrite = {};
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
  assert(statusJson()["pause_save_reason"] == "RECOVERY_CURRENT");
  assert(testNvs::data.at(Rest) == std::vector<uint8_t>{0});
  assert(testNvs::data.at(Intent).size() == 40);
  saveNvs(argv[3]);
  return 0;
}
