#pragma once

// A valid stop for a scheduled device pauses the whole controller. A
// malformed target must never reach that path or consume a retry ID.
static void checkStopContract(const std::string& scenario) {
  minuteOfDay = 490;
  assert(run(R"({"cmd":"configure_equipment","start_plans":true,"equipment":[
    {"id":"dev1","profile":"light_switch","name":"Light","output":"OUT12_1","voltage":12,
     "plan":{"enabled":true,"slots":[{"start_minute":480,"end_minute":540,"percent":100}]}}],
    "fan_ports":[{"enabled":true,"name":"Fan","mode":"manual","plan":{"enabled":true,
    "slots":[{"start_minute":480,"end_minute":540,"percent":35}]}},{"enabled":false,"name":"Fan 2"}]})"));
  founderApp::loop();
  assert(founderOutputs::applied(0) == 100 && !restMode_isEnabled());
  constexpr char Device[] = R"({"cmd":"stop_device","id":"dev1","cmd_id":"valid-stop","expires_at_s":1800000010})";
  String response;
  if (scenario == "local" || scenario == "remote") {
    const bool remote = scenario == "remote";
    const auto settings = testNvs::data;
    const auto generation = founderApp::operationGeneration();
    for (const char* id : {R"("dev1\u0000extra")", R"("dev1\u0000")", R"("dev10")", R"("dev0")",
                           R"("dev6")", R"("")", "42", "null"}) {
      const auto bad = std::string(R"({"cmd":"stop_device","id":)") + id +
                       R"(,"cmd_id":"valid-stop","expires_at_s":1800000010})";
      assert(!founderApp::command(bad.c_str(), response, remote));
      assert(strstr(response.c_str(), "COMMAND_VALIDATION"));
      assert(founderApp::operationGeneration() == generation && testNvs::data == settings);
      assert(founderOutputs::applied(0) == 100 && !restMode_isEnabled());
    }
    assert(founderApp::command(Device, response, remote));
    assert(restMode_isEnabled() && founderOutputs::applied(0) == 0);
    std::cout << "Complete stop target and reusable command ID passed (" << scenario << ")\n";
    return;
  }
  constexpr char Pause[] = R"({"cmd":"set_rest_mode","enabled":true})";
  constexpr char Fan[] = R"({"cmd":"set_fan_manual","fan":1,"percent":0})";
  constexpr char All[] = R"({"cmd":"stop_all"})";
  const bool retry = scenario == "retry";
  const bool global = retry || scenario == "all";
  const auto generation = founderApp::operationGeneration();
  if (retry) {
    // The second stop succeeds after the first commit acknowledgement was lost.
    testNvs::failCommitKey = "vgrow-rest/enabled";
    testNvs::afterWrite = [](const std::string& key) {
      if (key == "founder-app/operation") testNvs::failCommitKey.clear();
    };
  } else {
    testNvs::failKey = "founder-app/operation";
  }
  const char* command = global ? All : scenario == "device" ? Device : scenario == "fan" ? Fan : Pause;
  assert(!founderApp::command(command, response, false));
  testNvs::afterWrite = {};
  testNvs::failKey.clear();
  assert(restMode_isEnabled() && founderOutputs::applied(0) == 0 && manualFans[0] == 0);
  assert(founderApp::operationGeneration() == generation + (global ? 2 : 1));
  assert(statusJson()["pause_save_failed"] == !retry);
  JsonDocument reply;
  assert(!deserializeJson(reply, response) && reply["ok"] == false);
  assert(reply["error"] == "SETTINGS_STORAGE");
  const auto message = reply["message"].as<std::string>();
  assert(message.find("Outputs off") != std::string::npos);
  assert(message.find(retry ? "saved on retry" : "storage unconfirmed") != std::string::npos);
  assert(run(Pause));
  std::cout << "Pause storage failure response and physical stop passed (" << scenario << ")\n";
}
