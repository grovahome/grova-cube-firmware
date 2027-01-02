#pragma once

#include "controller/history_checkpoint.h"

static void checkWeeklyTemperatureReference() {
  founderHistory::begin();
  constexpr uint32_t epoch = 1800000017, start = UINT32_MAX - 45000;
  const char* source = "reference-probe";
  const auto read = [&]() {
    String bytes;
    assert(founderHistory::weeklyJson(source, "climate.temperature_c", bytes) == 200);
    JsonDocument report;
    assert(!deserializeJson(report, bytes));
    return report;
  };
  for (unsigned day = 0; day <= 7; ++day) {
    for (unsigned n = 0; n < 60; ++n) {
      const unsigned seconds = day * 86400 + n * 30;
      nowMs = uint32_t(start + seconds * 1000U);
      testEpoch = epoch + seconds + (day == 3 ? 120 : 0);
      const bool valid = n < (day == 1 ? 48U : day == 2 ? 47U : 60U);
      signalRegistry_publish(SIGNAL_CLIMATE_TEMPERATURE_C, valid ? float((day + 1) * 10) : NAN, source);
      founderHistory::loop();
      if (n) continue;
      auto report = read();
      const auto ref = report["temperature_reference"];
      assert(ref["days_expected"] == 6 && ref["days_required"] == 3 && ref["samples_required_per_day"] == 48);
      assert(ref["interval_start_epoch_s"] == testEpoch);
      if (day == 4) assert(ref["reason"] == "insufficient_days" && ref["qualified_days"] == 2 && ref["reference_c"].isNull());
      if (day == 5) assert(ref["reason"] == "available" && ref["qualified_days"] == 3 && ref["coverage_score"] == .5 &&
                           fabs(ref["reference_c"].as<double>() - 80.0 / 3) < .00001);
      if (day == 7) assert(ref["qualified_days"] == 4 && ref["reference_c"] == 50);
    }
  }
  clockReady = false;
  assert(read()["temperature_reference"]["reason"] == "clock_unavailable");
  clockReady = true;
  testEpoch += 300;
  assert(read()["temperature_reference"]["reference_c"].isNull());
  founderHistory::begin();
  String bytes;
  assert(founderHistory::weeklyJson(source, "climate.temperature_c", bytes) == 404);
  std::cout << "Weekly temperature reference: coverage threshold, clock jumps, source reset, ring eviction and uptime wrap passed\n";
}

static void checkHistoryFragmentation() {
  // Each allocation is limited by the largest contiguous block. Failure
  // of a larger tier must not prevent a later small allocation.
  testExternalMaxBlock = 256 * 1024;
  founderHistory::begin();
  JsonDocument storage;
  founderHistory::appendStorageFootprint(storage.to<JsonObject>());
  assert(storage["daily_bytes"].as<unsigned>() && storage["sample_ages_bytes"].as<unsigned>());
  assert(storage["weekly_bytes"] == 0 && storage["monthly_bytes"] == 0);
  assert(testExternalBlocks == 2 && testExternalAttempts == 4);
  const auto daily = storage["daily_bytes"].as<unsigned>();
  const auto ages = storage["sample_ages_bytes"].as<unsigned>();
  String json;
  assert(founderHistory::liveJson(json) == 200);
  assert(founderHistory::dailyJson("", "", json) == 200);
  assert(founderHistory::weeklyJson("absent", "climate.temperature_c", json) == 503);
  assert(founderHistory::monthlyJson("absent", "climate.temperature_c", json) == 503);
  testExternalMaxBlock = 320 * 1024;
  founderHistory::begin();
  founderHistory::appendStorageFootprint(storage.to<JsonObject>());
  assert(storage["weekly_bytes"].as<unsigned>() && storage["monthly_bytes"] == 0);
  assert(testExternalBlocks == 3 && testExternalAttempts == 6);
  testExternalMaxBlock = 600 * 1024;
  founderHistory::begin();
  founderHistory::appendStorageFootprint(storage.to<JsonObject>());
  assert(storage["monthly_bytes"].as<unsigned>() && storage["daily_bytes"] == daily &&
         storage["sample_ages_bytes"] == ages);
  assert(testExternalBlocks == 4 && testExternalAttempts == 7);
  founderHistory::begin();
  assert(testExternalBlocks == 4 && testExternalAttempts == 7);
  std::cout << "History contiguous limits: 256, 320 and 600 KiB, tier isolation and reinitialization passed\n";
}

static void checkHistoryAllocationFailures() {
  for (unsigned limit = 0; limit <= 4; ++limit) {
    testExternalBlockLimit = limit;
    founderHistory::begin();
    JsonDocument report;
    founderHistory::appendStorageFootprint(report.to<JsonObject>());
    unsigned expectedCount = 0;
    for (const char* key : {"daily_bytes", "weekly_bytes", "monthly_bytes", "sample_ages_bytes"}) {
      assert((report[key].as<unsigned>() > 0) == (expectedCount < limit));
      ++expectedCount;
    }
    assert(testExternalBlocks == limit);
    String body;
    assert(founderHistory::liveJson(body) == 200);
    unsigned tierIndex = 0;
    for (auto json : {founderHistory::dailyJson, founderHistory::weeklyJson, founderHistory::monthlyJson}) {
      const bool available = limit > tierIndex++;
      assert(json("", "", body) == 200);
      JsonDocument catalog;
      assert(!deserializeJson(catalog, body) && catalog["available"] == available);
      assert(json("missing", "climate.temperature_c", body) == (available ? 404 : 503));
    }
    founderHistory::begin();
    assert(testExternalBlocks == limit);
  }
  std::cout << "History allocation: live RAM and each available tier survive simulated PSRAM exhaustion\n";
}

static void checkHistoryCheckpoint(const char* snapshot, bool load) {
  using founderHistory::checkpoint::hasWriteReserve;
  using founderHistory::checkpoint::PartitionCheck;
  PartitionCheck layout;
  layout.inspect("app1", 0, 0x11, 0x650000, 0x640000, false);
  layout.inspect("coredump", 1, 3, 0xff0000, 0x10000, false);
  assert(!layout.ready());
  layout.inspect("spiffs", 1, 0x82, 0xc90000, 0x360000, false);
  assert(layout.ready());
  for (int fault = 0; fault < 5; ++fault) {
    PartitionCheck invalid;
    invalid.inspect("spiffs", fault == 0 ? 0 : 1, fault == 1 ? 0x81 : 0x82,
                    fault == 2 ? 0xca0000 : 0xc90000, fault == 3 ? 0x350000 : 0x360000, fault == 4);
    assert(!invalid.ready());
  }
  auto duplicate = layout;
  duplicate.inspect("spiffs", 1, 0x82, 0xc90000, 0x360000, false);
  assert(!duplicate.ready());
  for (uint32_t start : {0xc8ffffU, 0xc90000U, 0xfeffffU}) {
    auto overlap = layout;
    overlap.inspect("other", 1, 0x82, start, UINT32_MAX, false);
    assert(!overlap.ready());
  }
  assert(hasWriteReserve(131072, 65536));
  assert(!hasWriteReserve(131072, 65537) && !hasWriteReserve(65535, 0) && !hasWriteReserve(1, SIZE_MAX));
  struct Volume {
    const char* path;
    bool mounted = true;
    unsigned calls = 0;
    const char* open(char slot, bool) {
      assert(slot == '1');
      ++calls;
      return mounted ? path : nullptr;
    }
  } volume{snapshot};
  String output;
  const auto execute = [&](const char* input) {
    return founderHistory::checkpoint::command(input, output, volume);
  };
  const char* save = "save 1 SHT4x@ch1/0x44 climate.temperature_c";
  assert(founderApp::setRest(false));
  assert(execute(save) && execute("read 1") && !volume.calls);
  assert(founderApp::setRest(true));
  const auto attempts = testNvs::writeAttempts;
  founderHistory::begin();
  if (load) {
    assert(!execute("read 1"));
    JsonDocument doc;
    assert(!deserializeJson(doc, output));
    assert(doc["capture"]["cube_id"] == founderApp::deviceId());
    assert(doc["samples"].size() == 120 && doc["series"].size() == 1);
    auto row = doc["series"][0];
    assert(row["source"] == "SHT4x@ch1/0x44" && row["signal"] == "climate.temperature_c");
    assert(row["values"].size() == 120 && row["values"][119] == 20);
    assert(row["sample_age_ms"][119] == 1200);
    assert(row["values"][64].isNull() && row["sample_age_ms"][64].isNull());
    std::cout << output.c_str() << '\n';
    assert(founderHistory::sensorSeriesJson("SHT4x@ch1/0x44", "climate.temperature_c", "x", "y", output) == 404);
    std::ifstream file(snapshot, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(file)), {});
    file.close();
    assert(bytes.length() > 5000 && bytes.length() <= 12288 + 12);
    auto reject = [&](const std::string& bad) {
      const auto path = std::string(snapshot) + ".broken-" + std::to_string(volume.calls);
      volume.path = path.c_str();
      FILE* file = fopen(volume.path, "wbx");
      assert(file && fwrite(bad.data(), 1, bad.size(), file) == bad.size() && fclose(file) == 0);
      assert(execute("read 1") && !output.length());
      volume.path = snapshot;
    };
    for (size_t i : {size_t(0), size_t(4), size_t(8), size_t(100), bytes.size() - 1}) {
      auto corrupt = bytes;
      corrupt[i] ^= 1;
      reject(corrupt);
    }
    reject(bytes.substr(0, 5));
    reject(bytes.substr(0, bytes.length() - 1));
    reject(bytes + "x");
    auto foreign = bytes;
    const size_t id = foreign.find(founderApp::deviceId());
    assert(id != std::string::npos);
    foreign[id] ^= 1;
    const uint32_t updated = founderStorage::bytesChecksum(foreign.data() + 12, foreign.size() - 12);
    memcpy(&foreign[8], &updated, sizeof(updated));
    reject(foreign);
    assert(!execute("read 1"));  // The original survives every damaged copy.
    assert(testNvs::writeAttempts == attempts);
    std::cerr << "Cold checkpoint read retained 120 captures, ages and gaps in " << bytes.size() << " bytes\n";
    return;
  }
  assert(execute(save) && !volume.calls);
  for (int i = 0; i < 125; ++i) {
    founderDevices::replaySensorSkew = i == 69 ? -1 : 1200;
    testEpoch += 30;
    nowMs += 30000;
    founderHistory::loop();
  }
  for (const char* bad : {"", "save", "save 1", "save 0 x y", "save 9 x y", "read 0", "read 1 more",
                          "read 10", "save 1 FAN1 actuation.percent", "save 1 x y z", "save 1 x y"}) {
    assert(execute(bad) && !output.length());
  }
  assert(!volume.calls);
  volume.mounted = false;
  assert(execute(save) && volume.calls == 1);
  volume.mounted = true;
  assert(!strcmp(execute(save), "History saved and verified"));
  assert(!execute("read 1"));
  const std::string original = output.c_str();
  testString::reserveLimit = 64;
  assert(execute("read 1") && !output.length());
  assert(execute(save));
  testString::reserveLimit = testString::NoLimit;
  nowMs += 30000;
  founderHistory::loop();
  assert(!strcmp(execute(save), "History slot occupied or write unverified"));
  assert(!execute("read 1") && output.c_str() == original);
  assert(testNvs::writeAttempts == attempts);
  std::cout << "USB history checkpoint: strict slots, Pause, storage and allocation refusal, no NVS writes\n";
}

static void checkHistoryRetention(const char* snapshot, bool load) {
  const char* key = "founder-app/history-limit";
  const auto check = [&](const char* limit, unsigned active) {
    const auto report = statusJson();
    const auto setting = report["history_retention"];
    assert(setting["limit"] == limit && setting["settings_ok"] == (strcmp(limit, "unverified") != 0));
    assert(setting["daily"] == (active >= 1) && setting["weekly"] == (active >= 2) &&
           setting["monthly"] == (active >= 3));
    assert(testExternalBlocks == 1 + active);
    unsigned index = 0;
    for (auto json : {founderHistory::dailyJson, founderHistory::weeklyJson, founderHistory::monthlyJson}) {
      String body;
      JsonDocument catalog;
      assert(json("", "", body) == 200 && !deserializeJson(catalog, body));
      assert(catalog["available"] == (++index <= active));
      if (index > active) assert(json("FAN1", "actuation.percent", body) == 503);
    }
  };
  if (load) {
    check("weekly", 2);
    assert(testExternalAttempts == 3);
    const auto writes = testNvs::writeAttempts;
    for (unsigned i = 0; i < 125; ++i) {
      nowMs += 30000;
      founderHistory::loop();
    }
    assert(testNvs::writeAttempts == writes);
    check("weekly", 2);
    std::cout << "Weekly cap survived cold start. 125 captures made no settings writes\n";
    return;
  }
  assert(!testNvs::data.count(key));
  check("monthly", 3);
  JsonDocument command;
  command["cmd"] = "set_history_retention";
  command["boot_session_id"] = founderApp::bootSession();
  command["confirm"] = true;
  const auto save = [&](const char* expected, const char* limit, bool remote = false) {
    command["expected_limit"] = expected;
    command["limit"] = limit;
    String body;
    serializeJson(command, body);
    return run(body.c_str(), remote);
  };
  assert(founderApp::setRest(false));
  assert(!save("monthly", "daily"));
  assert(founderApp::setRest(true));
  const auto writes = testNvs::writeAttempts;
  assert(!save("monthly", "daily", true));
  assert(!save("weekly", "live"));
  assert(!save("monthly", "yearly"));
  command["confirm"] = 1;
  assert(!save("monthly", "live"));
  command["confirm"] = true;
  command["extra"] = true;
  assert(!save("monthly", "live"));
  command.remove("extra");
  command.remove("boot_session_id");
  assert(!save("monthly", "live"));
  command["boot_session_id"] = founderApp::bootSession();
  assert(save("monthly", "monthly") && testNvs::writeAttempts == writes);
  nowMs += 30000;
  founderHistory::loop();
  String live, after, day, retained;
  assert(founderHistory::liveJson(live) == 200);
  assert(founderHistory::dailyJson("FAN1", "actuation.percent", day) == 200);
  assert(save("monthly", "daily"));
  check("daily", 1);
  assert(founderHistory::dailyJson("FAN1", "actuation.percent", retained) == 200);
  assert(!strcmp(retained.c_str(), day.c_str()));
  assert(save("daily", "live"));
  check("live", 0);
  assert(founderHistory::liveJson(after) == 200 && !strcmp(live.c_str(), after.c_str()));
  testExternalBlockLimit = 2;
  assert(save("live", "monthly"));
  check("monthly", 1);
  testExternalBlockLimit = 4;
  assert(save("monthly", "weekly"));
  check("weekly", 2);
  saveNvs(snapshot);
  testNvs::failKey = key;
  assert(!save("weekly", "live"));
  check("weekly", 2);
  testNvs::failKey.clear();
  testNvs::failCommitKey = key;
  assert(!save("weekly", "daily"));
  check("unverified", 0);
  testNvs::failCommitKey.clear();
  assert(save("unverified", "weekly"));
  Preferences store;
  assert(store.begin("founder-app", false));
  const auto valid = testNvs::data.at(key);
  const auto reload = [&] {
    const auto attempts = testNvs::writeAttempts;
    founderHistory::loadRetention(store, true);
    founderHistory::begin();
    check("unverified", 0);
    assert(testNvs::writeAttempts == attempts);
  };
  for (unsigned i = 0; i < valid.size(); ++i) {
    testNvs::data[key] = valid;
    testNvs::data[key][i] ^= 1;
    reload();
  }
  testNvs::data[key] = {1, 0xfe, 4, 0xfb};
  reload();
  testNvs::data[key].pop_back();
  reload();
  testNvs::data[key] = valid;
  testNvs::missKeyOnce = key;
  reload();
  testNvs::failReadKey = key;
  reload();
  testNvs::failReadKey.clear();
  assert(!save("monthly", "live") && save("unverified", "daily"));
  check("daily", 1);
  std::cout << "History caps, live continuity, allocation loss, storage faults and repair passed\n";
}

static void checkHistoryCaptureTiming() {
  founderHistory::begin();
  assert(statusJson()["history_capture_timing"].isUnbound());
  simulatedTimerOffsetUs = int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  founderDevices::historyCapacityFixture = true;
  founderDevices::historyCaptureCostUs = 240;
  founderHistory::loop();
  auto status = statusJson();
  assert(status["history_capture_timing"]["capture_count"] == 1);
  assert(status["history_capture_timing"]["last_capture_us"] == 240);
  assert(status["history_capture_timing"]["last_omitted_samples"] == 1 &&
         status["history_capture_timing"]["omitted_samples_total"] == 1);
  founderDevices::historyCapacityFixture = false;
  assert(status["history_capture_timing"]["max_capture_us"] == 240);
  ++nowMs;
  founderDevices::historyCaptureCostUs = 120;
  founderHistory::loop();
  assert(statusJson()["history_capture_timing"]["capture_count"] == 1);
  nowMs += 30000;
  founderHistory::loop();
  status = statusJson();
  assert(status["history_capture_timing"]["capture_count"] == 2);
  assert(status["history_capture_timing"]["last_capture_us"] == 120);
  assert(status["history_capture_timing"]["last_omitted_samples"] == 0 &&
         status["history_capture_timing"]["omitted_samples_total"] == 1);
  assert(status["history_capture_timing"]["max_capture_us"] == 240);
  founderHistory::begin();
  assert(statusJson()["history_capture_timing"].isUnbound());
  std::cout << "Founder history timing records captures independently of HTTP and resets on boot\n";
}
