#pragma once

// Boot and rollback tests stage the simulated flash and NVS before the
// shared boot sequence. Their checks run before automatic acceptance.

static void prepareOtaReturn(int argc, char** argv) {
  assert(argc == 4);
  loadNvs(argv[2]);
  runningState = ESP_OTA_IMG_VALID;
  runningStateResult = ESP_OK;
  otherPartition = &fakeOta1;
  if (!strcmp(argv[3], "reverse")) std::swap(runningPartition, otherPartition);
  otherImageByte = 0x72;
}

static void checkOtaReturn(const std::string& fault) {
  founderApp::finishBootAcceptance();
  assert(!founderApp::hasFault() && founderApp::prepareOtaTransfer());
  const auto paused = testNvs::data;
  const auto boot = [](const char* reason) {
    founderApp::bootSafetyBegin(reason);
    founderApp::settingsBegin();
    founderOutputs::begin();
    founderEquipment::begin();
  };
  if (fault == "record") {
    founderOta::RecoveryPair entry{}, received{};
    founderOta::RetainedRecovery retained{};
    retained.save(entry, founderOta::Staged);
    assert(retained.take(received, "SOFTWARE"));
    assert(!retained.take(received, "SOFTWARE"));
    for (auto& byte : retained.data) {
      retained.save(entry, founderOta::Staged);
      byte ^= 1;
      assert(!retained.take(received, "SOFTWARE"));
    }
    entry.publisher[0] = 'a';
    retained.save(entry, founderOta::Staged);
    assert(!retained.take(received, "SOFTWARE"));
    return;
  }
  bootPartition = otherPartition;
  otherState = ESP_OTA_IMG_NEW;
  if (fault == "unverified-source") runningState = ESP_OTA_IMG_UNDEFINED;
  if (fault == "unselected") bootPartition = runningPartition;
  if (fault == "same-image") otherImageByte = imageByte;
  if (fault == "not-new") otherState = ESP_OTA_IMG_VALID;
  if (fault == "preflight-empty") otherImageByte = 0;
  founderApp::rememberOtaTransfer();
  assert(testNvs::data == paused);
  if (fault == "aborted" || fault == "wrong-state") {
    // The bootloader returned before the candidate reached setup().
    bootPartition = runningPartition;
    otherState = fault == "aborted" ? ESP_OTA_IMG_ABORTED : ESP_OTA_IMG_NEW;
    boot("SOFTWARE");
    founderApp::finishBootAcceptance();
    assert(!rollbackCalls && restMode_isEnabled() && testNvs::data == paused);
    const bool verified = fault == "aborted";
    assert(statusJson()["ota_rollback"] == (verified ? "returned" : "unavailable"));
    assert(founderApp::setRest(false) == verified);
    return;
  }
  // Simulate the SDK selecting the completed application on a warm restart.
  std::swap(runningPartition, otherPartition);
  std::swap(imageByte, otherImageByte);
  bootPartition = runningPartition;
  otherState = ESP_OTA_IMG_VALID;
  runningState = ESP_OTA_IMG_PENDING_VERIFY;
  if (fault == "preflight-empty") imageByte = 0x72;
  if (fault == "candidate-changed") ++imageByte;
  if (fault == "source-changed") ++otherImageByte;
  if (fault == "source-empty") otherImageByte = 0;
  if (fault == "source-read") otherImageResult = ESP_ERR_NOT_SUPPORTED;
  if (fault == "source-invalid") otherState = ESP_OTA_IMG_INVALID;
  if (fault == "missing") otherPartition = nullptr;
  auto overlap = fakeOta0;
  overlap.size += 4096;
  if (fault == "overlap") otherPartition = &overlap;
  if (fault == "wrong-boot") bootPartition = otherPartition;
  if (fault == "extra-slot") slotCount = 3;
  if (fault == "no-state") runningStateResult = ESP_ERR_NOT_FOUND;
  if (fault == "sdk-refused") canRollback = false;
  if (fault == "sdk-returned") failRollback = true;
  if (fault == "lost-pause") testNvs::failReadKey = "vgrow-rest/enabled";
  if (fault == "settings") testNvs::failBegin = "founder-devices";
  if (fault == "confirm") confirmResult = ESP_ERR_NOT_SUPPORTED;
  if (fault == "uncertain") confirmationReadResult = ESP_ERR_NOT_SUPPORTED;
  failOutputInit = fault != "accepted" && fault != "confirm" && fault != "uncertain" && fault != "settings";
  boot(fault == "power" ? "POWER_ON" : "SOFTWARE");
  bool restarted = false;
  try {
    founderApp::finishBootAcceptance();
  } catch (const SimulatedRollback&) {
    restarted = true;
  }
  if (fault == "accepted") {
    assert(!restarted && !rollbackCalls && confirmCalls == 1);
    assert(!founderApp::bootAcceptanceBlocksOperation() && restMode_isEnabled());
    assert(statusJson()["ota_rollback"].isUnbound());
    return;
  }
  assert(founderOutputs::inhibited() && restMode_isEnabled() && !founderApp::setRest(false));
  for (unsigned i = 0; i < 5; ++i) assert(!founderOutputs::applied(i));
  assert(!fanUnderTest);
  const bool expected = fault == "driver" || fault == "reverse" || fault == "settings" ||
                        fault == "confirm" || fault == "bad-return";
  assert(restarted == expected);
  founderApp::finishBootAcceptance();
  assert(rollbackCalls == unsigned(expected || failRollback));
  if (!expected) {
    const auto report = statusJson();
    assert(report["ota_rollback"] == (failRollback ? "request_failed" : "unavailable"));
    assert(report["warning"] == "OTA_BOOT");
    assert(!founderApp::prepareOtaTransfer());
    return;
  }
  assert(testNvs::data == paused);
  std::swap(runningPartition, otherPartition);
  std::swap(imageByte, otherImageByte);
  bootPartition = runningPartition;
  runningState = ESP_OTA_IMG_VALID;
  otherState = ESP_OTA_IMG_INVALID;
  failOutputInit = false;
  testNvs::failBegin.clear();
  if (fault == "bad-return") ++imageByte;
  boot("SOFTWARE");
  founderApp::finishBootAcceptance();
  const auto restored = statusJson();
  assert(restMode_isEnabled() && !restored["schedule_run_enabled"].as<bool>());
  assert(!restored["schedule_resume_pending"].as<bool>());
  assert(rollbackCalls == 1 && testNvs::data == paused);
  if (fault == "bad-return") {
    assert(restored["ota_rollback"] == "unavailable");
    assert(founderOutputs::inhibited() && !founderApp::setRest(false));
  } else {
    assert(restored["firmware_ota"]["running_slot"] == (fault == "reverse" ? "ota_1" : "ota_0"));
    assert(restored["ota_rollback"] == "returned" && restored["healthy"] == true);
    assert(founderApp::setRest(false));
  }
}

static void prepareOtaBoot(const char* mode, int argc, char** argv) {
  assert(argc == 3 || argc == 4);
  loadNvs(argv[2]);  // Existing equipment and a durable release.
  runningPartition = &fakeOta1;
  runningState = ESP_OTA_IMG_PENDING_VERIFY;
  runningStateResult = ESP_OK;
  clockReady = false;
  if (!strcmp(mode, "--ota-boot-settings")) testNvs::failBegin = "founder-devices";
  if (!strcmp(mode, "--ota-boot-driver")) failOutputInit = true;
  if (!strcmp(mode, "--ota-boot-image-read")) imageResult = ESP_ERR_NOT_SUPPORTED;
  if (!strcmp(mode, "--ota-boot-image-empty")) imageByte = 0;
  if (!strcmp(mode, "--ota-boot-rest")) testNvs::failKey = "vgrow-rest/enabled";
  if (!strcmp(mode, "--ota-boot-confirm")) confirmResult = ESP_ERR_NOT_SUPPORTED;
  if (!strcmp(mode, "--ota-boot-still-pending")) confirmedState = ESP_OTA_IMG_PENDING_VERIFY;
  if (!strcmp(mode, "--ota-boot-unrecorded")) confirmationReadResult = ESP_ERR_NOT_FOUND;
  if (!strcmp(mode, "--ota-boot-readback")) confirmationReadResult = ESP_ERR_NOT_SUPPORTED;
  if (!strcmp(mode, "--ota-boot-state")) runningStateResult = ESP_ERR_NOT_SUPPORTED;
  if (!strcmp(mode, "--ota-boot-missing")) runningPartition = nullptr;
  if (!strcmp(mode, "--ota-boot-factory")) runningPartition = &fakeFactoryApp;
  if (!strcmp(mode, "--ota-boot-misaligned")) runningPartition = &fakeMisaligned;
  if (!strcmp(mode, "--ota-boot-new")) runningState = ESP_OTA_IMG_NEW;
  if (!strcmp(mode, "--ota-boot-invalid")) runningState = ESP_OTA_IMG_INVALID;
  if (!strcmp(mode, "--ota-boot-aborted")) runningState = ESP_OTA_IMG_ABORTED;
  if (!strcmp(mode, "--ota-boot-unknown")) runningState = static_cast<esp_ota_img_states_t>(42);
}

static void checkOtaBoot(const char* mode, int argc, char** argv) {
  const bool accepted = !strcmp(mode, "--ota-boot-accept");
  const bool confirmFailed = !strcmp(mode, "--ota-boot-confirm") || confirmedState != ESP_OTA_IMG_VALID ||
                             confirmationReadResult != ESP_OK;
  const bool invalidSlot = !runningPartition || runningPartition == &fakeFactoryApp ||
                           runningPartition == &fakeMisaligned;
  const bool stateFailed = invalidSlot || runningStateResult != ESP_OK ||
                           runningState != ESP_OTA_IMG_PENDING_VERIFY;
  assert(!confirmCalls && restMode_isEnabled());
  assert(founderApp::bootAcceptanceBlocksOperation());
  assert(!founderApp::setRest(false));
  if (!strcmp(mode, "--ota-boot-output")) {
    fanHw_writePwm(2, 1);  // A nonzero duty cycle below the displayed 1% threshold.
    assert(fanHw_getPwm(2) == 1 && getFan2Percent() == 0);
  }
  founderApp::finishBootAcceptance();
  founderApp::finishBootAcceptance();
  assert(!fanHw_getPwm(1) && !fanHw_getPwm(2));
#ifdef GROVA_TEST_REAL_FANS
  assert(!driverPwm[0] && !driverPwm[1]);
#endif
  assert(founderApp::bootAcceptanceBlocksOperation() == !accepted);
  assert(confirmCalls == unsigned(accepted || confirmFailed));
  const bool verified = !invalidSlot && imageResult == ESP_OK && imageByte;
  imageResult = ESP_OK;
  imageByte = 0xcc;
  const auto boot = statusJson();
  const auto report = boot["update_self_test"];
  if (stateFailed) {
    assert(report.isUnbound());
  } else {
    assert(report.size() == 6);
    assert(report["image"] == verified);
    assert(report["confirmed"] == accepted);
    assert(report["idle"] == (strcmp(mode, "--ota-boot-output") != 0));
    if (!strcmp(mode, "--ota-boot-driver")) assert(report["drivers"] == false);
    if (!strcmp(mode, "--ota-boot-settings")) assert(report["settings"] == false);
    if (!strcmp(mode, "--ota-boot-rest")) assert(report["pause"] == false);
    if (accepted) for (const auto key : {"pause", "settings", "drivers"}) assert(report[key] == true);
  }
  assert(imageChecks == unsigned(!invalidSlot));
  assert(metadataReads == unsigned(verified));
  assert(boot["system_monitor"]["app_bytes"].isUnbound() == !verified);
  if (verified) {
    assert(boot["firmware_image_sha256"] ==
           "5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a");
  } else {
    assert(!boot["firmware_image_sha256"].isUnbound() && boot["firmware_image_sha256"].isNull());
  }
  assert(boot["firmware_ota"]["acceptance"] ==
         (accepted ? "accepted" : confirmFailed ? "confirmation_failed" :
          stateFailed ? "state_unavailable" : "safety_failed"));
  if (invalidSlot) {
    assert(boot["firmware_ota"]["running_slot"].isUnbound());
    assert(boot["firmware_ota"]["state"].isUnbound());
  } else {
    const char* expectedState = !strcmp(mode, "--ota-boot-new") ? "new" :
                                !strcmp(mode, "--ota-boot-invalid") ? "invalid" :
                                !strcmp(mode, "--ota-boot-aborted") ? "aborted" :
                                confirmationReadResult == ESP_ERR_NOT_FOUND ? "not_recorded" :
                                confirmationReadResult != ESP_OK ? "unavailable" :
                                accepted ? "valid" : stateFailed ? "unavailable" : "pending_verify";
    assert(boot["firmware_ota"]["state"] == expectedState);
    assert(boot["firmware_ota"]["running_slot"] == "ota_1");
  }
  assert(boot["healthy"] == accepted && boot["warning"] == (accepted ? "OK" : "OTA_BOOT"));
  assert(founderOutputs::inhibited() == !accepted);
  if (!strcmp(mode, "--ota-boot-rest")) {
    assert(!accepted);
  } else {
    Preferences persisted;
    assert(persisted.begin("vgrow-rest", true) && persisted.getBool("enabled", false));
  }
  clockReady = true;
  founderApp::loop();
  assert(restMode_isEnabled());
  for (unsigned i = 0; i < 5; ++i) assert(founderOutputs::applied(i) == 0);
  // Save the boot decision before the explicit release attempt below.
  // A new process must not resume the plan, even if the Rest write failed.
  if (argc == 4) saveNvs(argv[3]);
  assert(founderApp::setRest(false) == accepted);
  if (confirmationReadResult != ESP_OK) {
    // A later status read succeeding must not retroactively release the boot latch.
    runningStateResult = ESP_OK;
    founderApp::finishBootAcceptance();
    const auto recovered = statusJson();
    assert(confirmCalls == 1 && recovered["firmware_ota"]["state"] == "valid");
    assert(recovered["firmware_ota"]["acceptance"] == "confirmation_failed");
    assert(restMode_isEnabled() && founderOutputs::inhibited() && !founderApp::setRest(false));
  }
  if (!accepted) {
    // Another ArduinoOTA write would target the previous application.
    const auto writes = testNvs::writeAttempts;
    assert(!founderApp::prepareOtaTransfer());
    assert(testNvs::writeAttempts == writes);
    assert(restMode_isEnabled() && founderOutputs::inhibited());
  }
}

static void checkPlanOtaStart(const char* config, int argc, char** argv) {
  assert(argc == 4);
  minuteOfDay = 450;
  assert(run(config));
  nowMs = 600000;
  minuteOfDay = 480;
  founderApp::loop();
  assert(founderOutputs::applied(0) == 100 && founderOutputs::applied(1) == 100);
  const std::string fault = argv[3];
  if (fault == "rest") testNvs::failKey = "vgrow-rest/enabled";
  if (fault == "intent") testNvs::failKey = "founder-app/operation";
  if (fault == "read-rest") testNvs::failReadKey = "vgrow-rest/enabled";
  if (fault == "read-intent") testNvs::failReadKey = "founder-app/operation";
  if (fault == "ledger") testNvs::failKey = "founder-devices/plan-ledger";
  if (fault == "both") {
    testNvs::failKey = "vgrow-rest/enabled";
    testNvs::secondFailKey = "founder-app/operation";
  }
  failFanSave = fault == "fan";
  const auto assertStopped = [] {
    assert(founderOutputs::inhibited() && restMode_isEnabled());
    for (unsigned port = 0; port < 5; ++port) assert(founderOutputs::applied(port) == 0);
  };
  testNvs::afterWrite = [&](const std::string&) { assertStopped(); };
  assert(founderApp::prepareOtaTransfer() == (fault == "normal"));
  testNvs::afterWrite = {};
  testNvs::failKey.clear();
  testNvs::failReadKey.clear();
  testNvs::secondFailKey.clear();
  failFanSave = false;
  assertStopped();
  if (fault == "both") {
    assert(testNvs::data.at("vgrow-rest/enabled") == std::vector<uint8_t>{0});
    assert(testNvs::data.at("founder-app/operation").size() == 10 * sizeof(uint32_t));
    assert(testNvs::data.at("founder-app/resume-block").size() == 2 * sizeof(uint32_t));
  }
  assert(!founderApp::setRest(false));
  saveNvs(argv[2]);
}

static void checkOtaProgressWatch() {
  nowMs = UINT32_MAX - 100;
  founderWeb::begin();
  assert(otaObserver && otaAvailable);
  const auto saved = testNvs::data;
  const auto writes = outputDriverWrites;
  auto& server = *testWeb::started;
  const std::string pin = std::string("X-GROVA-Core: ") + founderApp::deviceId() + "\r\n";
  const auto requestWatch = [](int socket, const std::string& fields) {
    testSocket::input[socket] = "GET /api/v1/ota/progress HTTP/1.1\r\nHost: cube\r\n" + fields + "\r\n";
    testWeb::nextClient = socket;
    founderWeb::loop();
    assert(testSocket::input[socket].empty());
  };
  requestWatch(1, "");
  assert(server.code == 409);
  requestWatch(1, "X-GROVA-Core: wrong\r\n");
  assert(server.code == 409);
  requestWatch(1, pin + "Origin: http://other\r\n");
  assert(server.code == 403);
  server.localAddress = 2;
  setupPortalActive = true;
  requestWatch(1, pin);
  assert(server.code == 403);
  setupPortalActive = false;
  server.localAddress = 1;
  otaAvailable = false;
  requestWatch(1, pin);
  assert(server.code == 503);
  otaAvailable = true;
  const auto start = [&]() {
    testSocket::sent.clear();
    requestWatch(1, pin);
    assert(testSocket::sent.find("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson") == 0);
    assert(testSocket::sent.find("Cache-Control: no-store") != std::string::npos);
    assert(testSocket::sent.find(std::string("\r\n\r\n{\"state\":\"ready\",\"boot\":\"") +
                                founderApp::bootSession() + "\"}\n") != std::string::npos);
  };
  start();
  requestWatch(2, pin);
  assert(server.code == 503);
  nowMs += 300;
  founderWeb::loop();
  const auto offset = testSocket::sent.size();
  otaObserver(OtaTransferEvent::Progress, {0, 2048});
  otaObserver(OtaTransferEvent::Progress, {2048, 2048});
  otaObserver(OtaTransferEvent::Failed, {2048, 2048});
  otaObserver(OtaTransferEvent::Finished, {2048, 2048});
  assert(testSocket::sent.substr(offset) ==
      "{\"state\":\"progress\",\"written\":0,\"total\":2048}\n"
      "{\"state\":\"progress\",\"written\":2048,\"total\":2048}\n"
      "{\"state\":\"failed\",\"written\":2048,\"total\":2048}\n");
  start();
  otaObserver(OtaTransferEvent::Finished, {5000, 5000});
  assert(testSocket::sent.find("\"state\":\"finished\"") != std::string::npos);
  for (int fault = 0; fault < 2; ++fault) {
    start();
    if (fault) testSocket::onSend = [](size_t n) { return int(n) - 1; };
    else testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    const auto before = testSocket::attempts;
    otaObserver(OtaTransferEvent::Progress, {0, 4096});
    otaObserver(OtaTransferEvent::Progress, {2048, 4096});
    otaObserver(OtaTransferEvent::Finished, {4096, 4096});
    assert(testSocket::attempts == before + 1);
    testSocket::onSend = nullptr;
  }
  start();
  nowMs += 120000;
  auto before = testSocket::attempts;
  otaObserver(OtaTransferEvent::Progress, {0, 4096});
  assert(testSocket::attempts == before);
  start();
  testSocket::readError[1] = 0;
  nowMs += 250;
  founderWeb::loop();
  testSocket::readError[1] = EAGAIN;
  start();
  otaAvailable = false;
  founderWeb::loop();
  before = testSocket::attempts;
  otaObserver(OtaTransferEvent::Failed, {});
  assert(testSocket::attempts == before);
  assert(testNvs::data == saved && outputDriverWrites == writes);
  std::cout << "OTA progress: identity, isolation, slow observers, end states and timeout passed\n";
}

static void checkOtaHostname() {
  const char* change = R"({"cmd":"set_ota_hostname","prefix":"rack-1"})";
  assert(run(change) && statusJson()["ota_hostname_prefix"] == "rack-1");
  assert(statusJson()["ota_hostname"] == wifiOTA_hostname());
  assert(!run(R"({"cmd":"set_ota_hostname","prefix":"rack\u0000extra"})"));
  assert(!run(R"({"cmd":"set_ota_hostname","prefix":1})"));
  assert(!run(change, true));
  assert(founderApp::setRest(false));
  assert(!run(R"({"cmd":"set_ota_hostname","prefix":""})"));
  assert(founderApp::setRest(true) && run(R"({"cmd":"set_ota_hostname","prefix":""})"));
  assert(statusJson()["ota_hostname_prefix"] == "");
}
