#pragma once

// Keep the pre-boot marker across the same startup as the event and plan
// ledgers so the post-boot checks can detect an unintended repair.
struct JournalPresenceCase {
  bool manualPresenceTest = false;
  std::string journalKey, presenceKey;
  std::vector<uint8_t> markerBefore;

  void prepare(int argc, char** argv) {
    manualPresenceTest = argc == 5 && !strcmp(argv[3], "manual");
    assert(argc == 5 && (manualPresenceTest || !strcmp(argv[3], "scheduled")));
    journalKey = manualPresenceTest ? "founder-devices/events" : "founder-devices/plan-ledger";
    presenceKey = manualPresenceTest ? "founder-devices/events-used" : "founder-devices/plan-used";
    assert(testNvs::data.at(presenceKey).size() == 8 && testNvs::data.count(journalKey));
    const std::string fault = argv[4];
    if (fault == "missing") testNvs::data.erase(journalKey);
    else if (fault == "probe") testNvs::missKeyOnce = presenceKey;
    else if (fault == "read") testNvs::failReadKey = presenceKey;
    else if (fault == "short") testNvs::data.at(presenceKey).pop_back();
    else if (fault == "legacy" || fault == "failed-save" || fault == "unconfirmed") {
      testNvs::data.erase(presenceKey);
      if (fault == "failed-save") testNvs::failKey = presenceKey;
      if (fault == "unconfirmed") testNvs::failCommitKey = presenceKey;
    } else {
      testNvs::data.at(presenceKey).at(std::stoul(fault)) ^= 1;
    }
    if (testNvs::data.count(presenceKey)) markerBefore = testNvs::data.at(presenceKey);
  }

  void check(const std::string& fault) const {
    const auto pin = founder::OUTPUTS[1].pin;
    nowMs = 600000;
    minuteOfDay = 480;
    if (fault == "legacy") {
      assert(founderEquipment::settingsReady() && testNvs::data.at(presenceKey).size() == 8);
      const auto writes = testNvs::writeAttempts;
      founderEquipment::begin();
      assert(founderEquipment::settingsReady() && writes == testNvs::writeAttempts);
      if (manualPresenceTest) {
        assert(founderApp::setRest(false));
        assert(!run(R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":"alpha"})"));
      } else {
        founderApp::loop();
        assert(!restMode_isEnabled());
      }
    } else {
      founderApp::finishBootAcceptance();
      founderApp::loop();
      assert(restMode_isEnabled() && !founderEquipment::settingsReady() && !founderApp::setRest(false));
      const auto diagnostic = statusJson();
      assert(diagnostic["equipment_storage_checks"][manualPresenceTest ? "manual_events" : "scheduled_runs"] == false);
      if (fault == "missing") assert(!testNvs::data.count(journalKey));
      if (fault == "failed-save") assert(!testNvs::data.count(presenceKey));
      if (!markerBefore.empty()) assert(testNvs::data.at(presenceKey) == markerBefore);
    }
    assert(!highWrites[pin] && founderOutputs::applied(1) == 0);
  }
};

static void prepareEventJournal(int argc, char** argv, std::vector<uint8_t>& savedEvents) {
  assert(argc == 4);
  auto& bytes = testNvs::data.at("founder-devices/events");
  // Schema 1 stores a two-word header and 16 pairs of 48-byte ID and slot.
  constexpr size_t first = 8, stride = 49, last = first + 16 * stride;
  assert(bytes.size() == last + sizeof(uint32_t));
  const std::string fault = argv[3];
  if (fault == "probe") {
    testNvs::missKeyOnce = "founder-devices/events";
  } else if (fault != "wrapped") {
    assert(bytes[4] == 2 && bytes[first] == 'a' && bytes[first + stride] == 'b');
    if (fault == "cursor") bytes[4] = 0;
    else if (fault == "gap") memset(bytes.data() + first, 0, stride);
    else if (fault == "shortened") bytes[first + 1] = 0;
    else if (fault == "control") bytes[first] = 1;
    else if (fault == "duplicate" || fault == "other-slot") {
      memcpy(bytes.data() + first + stride, bytes.data() + first, stride);
      if (fault == "other-slot") bytes[first + stride + 48] = 1;
    } else {
      assert(fault == "partial");
    }
    const auto checksum = founderStorage::bytesChecksum(bytes.data(), last);
    memcpy(bytes.data() + last, &checksum, sizeof(checksum));
  }
  savedEvents = bytes;
}

static void checkEventJournal(bool eventJournal, int argc, char** argv,
                              const std::vector<uint8_t>& savedEvents) {
  const auto pulse = [](const std::string& id) {
    const std::string cmd = R"({"cmd":"run_device","id":"dev1","runtime_ms":100,"event_id":")" + id + R"("})";
    return run(cmd.c_str());
  };
  const auto stop = [] { assert(run(R"({"cmd":"stop_device","id":"dev1"})")); };
  nowMs = 600000;
  if (!eventJournal) {
    assert(argc == 4 && run(rebootConfig) && founderApp::setRest(false));
    for (const auto* id : {"alpha", "beta"}) {
      assert(pulse(id));
      stop();
    }
    saveNvs(argv[2]);
    for (unsigned i = 0; i < 16; ++i) {
      assert(pulse("event-" + std::to_string(i)));
      stop();
    }
    saveNvs(argv[3]);
    return;
  }
  const std::string state = argv[3];
  if (state == "wrapped" || state == "partial" || state == "other-slot") {
    assert(founderApp::setRest(false));
    if (state == "wrapped") {
      for (unsigned i = 0; i < 16; ++i) assert(!pulse("event-" + std::to_string(i)));
    } else {
      assert(!pulse("alpha"));
      if (state == "partial") assert(!pulse("beta"));
    }
    assert(highWrites[founder::OUTPUTS[1].pin] == 0 && pulse("fresh"));
  } else {
    const bool released = founderApp::setRest(false);
    assert(!pulse(state == "duplicate" ? "beta" : "alpha"));
    assert(!released);
    assert(highWrites[founder::OUTPUTS[1].pin] == 0);
    assert(restMode_isEnabled() && !founderEquipment::settingsReady());
    const auto fault = statusJson();
    assert(fault["equipment_storage_checks"]["manual_events"] == false);
    assert(fault["equipment_storage_checks"]["scheduled_runs"] == true);
    assert(testNvs::data.at("founder-devices/events") == savedEvents);
  }
}

static void prepareInvalidJournal(int argc, char** argv, std::vector<uint8_t>& damagedJournal) {
  assert(argc == 4);
  auto& bytes = testNvs::data.at("founder-devices/plan-ledger");
  const std::string fault = argv[3];
  if (fault == "probe") {
    testNvs::missKeyOnce = "founder-devices/plan-ledger";
  } else if (fault == "legacy-day") {
    uint32_t legacy[] = {1, 0, founderSchedule::token(2025365, 480), 0, 0, 0, 0};
    legacy[6] = founderStorage::bytesChecksum(legacy, 6 * sizeof(uint32_t));
    bytes.resize(sizeof(legacy));
    memcpy(bytes.data(), legacy, sizeof(legacy));
  } else {
    // Schema 2: five tokens followed by five 68-byte run records and the checksum.
    constexpr size_t token = 2, record = 6 + 17;  // Pump in the second equipment slot.
    constexpr size_t checksum = 6 + 5 * 17;
    uint32_t words[checksum + 1];
    assert(bytes.size() == sizeof(words));
    memcpy(words, bytes.data(), sizeof(words));
    assert(words[0] == 2 && words[token] == founderSchedule::token(getDateKey(), 480));
    assert(words[record] == words[token] && words[record + 1] == 2 && words[record + 2] == 500);
    if (fault == "empty-with-run") {
      // Erased state and both tokens, but the stored command still describes a run.
      words[token] = words[record] = words[record + 1] = 0;
    } else if (fault == "empty-with-time") {
      const auto time = words[record + 5];
      memset(words + record, 0, 17 * sizeof(uint32_t));
      words[token] = 0;
      words[record + 5] = time;
    } else if (fault == "legacy-with-run") {
      words[record + 1] = 7;  // A migrated v1 token has no run details.
    } else if (fault == "zero-token") words[token] = words[record] = 0;
    else if (fault == "bad-day") words[token] = words[record] = founderSchedule::token(2025365, 480);
    else if (fault == "bad-century") words[token] = words[record] = founderSchedule::token(2100365, 480);
    else if (fault == "zero-duration") words[record + 2] = 0;
    else if (fault == "missing-start") words[record + 4] = 0;
    else if (fault == "analog-port") words[record + 6] = 3;
    else if (fault == "started-elapsed") words[record + 3] = 1;
    else if (fault == "unknown-elapsed") {
      words[record + 1] = 4;
      words[record + 3] = 1;
    } else if (fault == "interrupted-no-start") {
      words[record + 1] = 8;
      words[record + 4] = 0;
    } else if (fault == "reserved-start") words[record + 1] = 1;
    else if (fault == "failed-start") words[record + 1] = 5;
    else if (fault == "skipped-start") words[record + 1] = 6;
    else assert(false);
    words[checksum] = founderStorage::bytesChecksum(words, checksum * sizeof(uint32_t));
    memcpy(bytes.data(), words, sizeof(words));
  }
  damagedJournal = bytes;
}

static void checkInvalidJournal(const std::vector<uint8_t>& damagedJournal) {
  nowMs = 600000;
  founderApp::loop();
  assert(highWrites[founder::OUTPUTS[1].pin] == 0);
  assert(restMode_isEnabled() && !founderEquipment::settingsReady() && !founderApp::setRest(false));
  const auto fault = statusJson();
  assert(fault["equipment_storage_checks"]["manual_events"] == true);
  assert(fault["equipment_storage_checks"]["scheduled_runs"] == false);
  assert(testNvs::data.at("founder-devices/plan-ledger") == damagedJournal);
}

static void checkPlanReservationReadback(const char* config, int argc) {
  minuteOfDay = 450;
  assert(run(config));
  nowMs = 600000;
  minuteOfDay = 480;
  const auto pin = founder::OUTPUTS[1].pin;
  const auto before = highWrites[pin];
  const auto target = argc == 3 ? "founder-devices/plan-used" : "founder-devices/plan-ledger";
  testNvs::afterWrite = [target](const std::string& key) {
    if (key == target) testNvs::data.at(key).pop_back();
  };
  founderApp::loop();
  testNvs::afterWrite = {};
  assert(restMode_isEnabled() && !founderEquipment::settingsReady());
  assert(highWrites[pin] == before && founderOutputs::applied(1) == 0);
}

static void checkPlanJournalFaults(const char* config) {
  minuteOfDay = 450;
  assert(run(config));
  nowMs = 600000;
  minuteOfDay = 480;
  testNvs::afterWrite = [](const std::string& key) {
    if (key == "founder-devices/plan-ledger") {
      testNvs::failKey = key;
    }
  };
  founderApp::loop();
  testNvs::afterWrite = {};
  assert(restMode_isEnabled() && founderOutputs::applied(1) == 0 &&
         !founderEquipment::settingsReady());
  auto state = statusJson();
  assert(state["equipment"][1]["last_run"]["state"].as<std::string>() == "RESERVED");
  assert(!state["equipment"][1]["last_run"]["durable"].as<bool>());
  testNvs::failKey = "";
  founderEquipment::begin();
  assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() ==
         "INTERRUPTED_UNKNOWN");
  assert(founderApp::setRest(false));
  minuteOfDay = 481;
  founderApp::loop();
  assert(founderOutputs::applied(1) == 100);
  nowMs += 500;
  testTimer::fire();
  testNvs::failKey = "founder-devices/plan-ledger";
  founderApp::loop();
  assert(restMode_isEnabled() && founderOutputs::applied(1) == 0);
  assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() == "STARTED");
}

static void checkPlanHistoryStop(const char* config) {
  minuteOfDay = 450;
  assert(run(config));
  nowMs = 600000;
  minuteOfDay = 480;
  founderApp::loop();
  nowMs += 100;
  assert(founderApp::setRest(true));
  auto state = statusJson();
  auto r = state["equipment"][1]["last_run"];
  assert(r["state"].as<std::string>() == "INTERRUPTED" &&
         r["command_elapsed_ms"].as<unsigned>() == 100);
  assert(founderApp::setRest(false));
  founderApp::loop();
  assert(founderOutputs::applied(1) == 0);
}

static void checkPlanJournalMigration(const char* config) {
  minuteOfDay = 450;
  assert(run(config));
  const uint32_t old[] = {1, 0, 2917441920U, 0, 0, 0, 1861994284U};
  const auto* raw = reinterpret_cast<const uint8_t*>(old);
  testNvs::data["founder-devices/plan-ledger"] = std::vector<uint8_t>(raw, raw + sizeof(old));
  founderEquipment::begin();
  assert(testNvs::data.at("founder-devices/plan-ledger").front() == 2);
  founderEquipment::begin();  // Read the migrated record through the current validator.
  assert(founderEquipment::settingsReady());
  nowMs = 600000;
  minuteOfDay = 480;
  founderApp::loop();
  assert(founderOutputs::applied(1) == 0);
  assert(statusJson()["equipment"][1]["last_run"]["state"].as<std::string>() ==
         "LEGACY_UNKNOWN");
}
