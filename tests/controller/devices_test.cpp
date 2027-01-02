#include "controller/devices.h"

#include <Wire.h>
#include <ArduinoJson.h>

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#include "controller/i2c_bus.h"
#include "controller/module_eeprom.h"
#include "controller/mqtt_inputs.h"
#include "controller/sensor_binding.h"
#include "controller/sensor_catalog.h"
#include "controller/sensor_offsets.h"
#include "controller/virtual_climate.h"
#include "fdc1004_cases.h"
#include "modules/signal_registry.h"
static unsigned long nowMs = 100, millisStep = 0;
unsigned long millis() {
  const auto now = nowMs;
  nowMs += millisStep;
  return now;
}
void delay(unsigned long ms) {
  nowMs += ms;
}
static void advance(unsigned ms) {
  unsigned long end = nowMs + ms;
  while (nowMs < end) {
    const auto before = nowMs;
    const auto commands = Wire.shtCommands;
    const auto reads = Wire.shtReads;
    const auto vemlStart = Wire.vemlStartedAt;
    const auto vemlOperations = Wire.vemlRegisterOperations;
    const auto ahtCommands = Wire.ahtResets + Wire.ahtMeasurements;
    const auto ahtReads = Wire.ahtReads;
    const auto memoryReads = Wire.eepromReads;
    founderDevices::loop();
    assert(Wire.eepromReads - memoryReads <= 1 && !Wire.eepromPending && !Wire.eepromDataWrites);
    if (Wire.eepromReads != memoryReads) assert(Wire.mask == 0 && nowMs == before);
    if (Wire.shtCommands != commands) {
      assert(nowMs == before && Wire.shtReads == reads && Wire.mask == 0);
    }
    if (Wire.vemlStartedAt != vemlStart) assert(nowMs == before && Wire.mask == 0);
    assert(Wire.vemlRegisterOperations - vemlOperations <= 1);
    if (Wire.ahtResets + Wire.ahtMeasurements != ahtCommands) {
      assert(Wire.ahtReads == ahtReads && Wire.mask == 0);
    }
    if (Wire.aht || Wire.bosch.present) assert(nowMs == before && Wire.mask == 0);
    nowMs += 5;
  }
}
static void testSharedRuleInputs() {
  auto& inputs = founderMqttInputs::bank();
  JsonDocument bindings;
  assert(!deserializeJson(bindings, R"([{"id":"north","signal":"climate.humidity_pct"},{"id":"south","signal":"climate.humidity_pct"}])"));
  assert(inputs.parse(bindings.as<JsonVariantConst>()));
  founderAutomation::Config rules;
  rules.count = 2;
  rules.fallbackPercent = 35;
  for (unsigned i = 0; i < rules.count; ++i) {
    auto& rule = rules.rules[i];
    strcpy(rule.source, inputs.entries[i].source);
    rule.signal = SIGNAL_CLIMATE_HUMIDITY_PCT;
    rule.target = 50;
    rule.band = 10;
    rule.delaySeconds = 0;
  }
  const auto savedNow = nowMs;
  uint32_t epoch = 100000;
  const auto receive = [&](unsigned slot, uint32_t measured, unsigned value) {
    char packet[100];
    int length = snprintf(packet, sizeof(packet), R"({"v":1,"unit":"%%","epoch_s":%u,"value":%u})", measured, value);
    return inputs.accept(slot, packet, length, epoch, nowMs);
  };
  founderAutomation::State state{};
  const auto decide = [&]() {
    return founderAutomation::evaluate(rules, state, nowMs, true, [](unsigned id, const char* source) {
      return founderDevices::readSignal(static_cast<SignalId>(id), source);
    });
  };
  assert(receive(0, epoch, 80) && receive(1, epoch, 52));
  auto decision = decide();
  assert(decision.percent == 100 && decision.winner == 0);
  rules.demandPolicy = founderAutomation::DemandPolicy::Lowest;
  decision = decide();
  assert(decision.percent == 20 && decision.winner == 1);
  rules.demandPolicy = founderAutomation::DemandPolicy::Highest;
  rules.rules[1].hasMaximum = true;
  rules.rules[1].maximum = 51;
  rules.rules[1].abovePercent = 0;
  decision = decide();
  assert(decision.percent == 0 && decision.winner == 1 && !strcmp(decision.reason, "ABOVE_MAXIMUM"));
  rules.rules[1].hasMaximum = false;
  nowMs += 8000;
  epoch += 8;
  assert(receive(1, epoch, 52));
  nowMs += 1000;
  ++epoch;
  inputs.expire(epoch, nowMs);
  decision = decide();
  assert(decision.percent == 35 && decision.missingMask == 1);
  assert(!receive(0, epoch - 9, 80) && decide().percent == 35);
  assert(receive(0, epoch, 53));
  decision = decide();
  assert(decision.percent == 30 && decision.winner == 0 && decision.missingMask == 0);
  inputs = founderMqttInputs::Bank{};
  nowMs = savedNow;
}

// A zero count alone cannot distinguish missing hardware from stale samples.
static void checkCommissionedPair(const char* fault, const char* output) {
  std::ofstream evidence;
  if (output) evidence.open(output);
  const bool stalled = !strcmp(fault, "stale");
  const bool isolation = !strcmp(fault, "mux");
  assert(stalled || isolation || !strcmp(fault, "channels"));
  founderBus::begin();
  signalRegistry_begin();
  Wire.sht[3] = Wire.scd = true;
  founderDevices::begin();
  const founderDevices::SignalRef co2{"SCD41@ch2/0x62", SIGNAL_CLIMATE_CO2_PPM};
  const founderDevices::SignalRef temp{"SHT4x@ch3/0x44", SIGNAL_CLIMATE_TEMPERATURE_C};
  const auto checkRows = [&](unsigned present, bool fresh) {
    String catalog;
    assert(founderDevices::appendJson(catalog));
    JsonDocument doc;
    assert(!deserializeJson(doc, std::string("{") + catalog.c_str() + "}"));
    const auto rows = doc["devices"].as<JsonArrayConst>();
    assert(rows.size() == present);
    unsigned valid = 0;
    for (auto row : rows) {
      bool any = false;
      for (auto signal : row["signals"].as<JsonArrayConst>()) any |= signal["valid"] == true;
      valid += any;
      assert(row["ready"] == true && row["valid"] == fresh);
    }
    assert(valid == (fresh ? 2U : 0U));
    if (output) {
      const auto scan = founderDevices::rootScanStatus();
      doc["uptime_s"] = nowMs / 1000;
      doc["mux_present"] = founderBus::hasMux();
      auto root = doc["i2c_root_scan"].to<JsonObject>();
      root["mux_state"] = founderBus::muxStateName();
      root["completed_count"] = scan.completed;
      root["scope_failure_count"] = scan.scopeFailures;
      root["transport_failure_count"] = scan.transportFailures;
      root["inventory_age_ms"] = nowMs - scan.completedAtMs;
      std::string line;
      serializeJson(doc, line);
      evidence << line << '\n';
      assert(evidence.good());
    }
    for (const auto ref : {co2, temp}) {
      const auto reading = founderDevices::readInstance(ref);
      assert((reading.quality == grovaSignal::Quality::Valid) == fresh);
      assert(founderDevices::readSignal(ref.quantity, ref.source).valid == fresh);
    }
  };
  advance(15000);
  checkRows(2, true);
  const auto before = founderDevices::rootScanStatus();
  const auto started = nowMs;
  if (stalled) {
    nowMs += 27000;
    founderDevices::loop();
  } else {
    Wire.failMask = isolation;
    Wire.timedOutMask = isolation ? 0 : (1U << 2) | (1U << 3);
    advance(27000);
  }
  checkRows(stalled ? 2 : 0, false);
  const auto after = founderDevices::rootScanStatus();
  assert(after.transportFailures == before.transportFailures);
  assert(founderBus::hasMux() == !isolation);
  if (isolation) assert(after.scopeFailures > before.scopeFailures);
  else assert(after.scopeFailures == before.scopeFailures);
  if (!isolation && !stalled) assert(Wire.downstreamTimeouts && after.completed > before.completed);
  Wire.failMask = false;
  Wire.timedOutMask = 0;
  advance(15000);
  checkRows(2, true);
  assert(founderBus::hasMux() && Wire.mask == 0);
  for (const auto ref : {co2, temp}) assert(founderDevices::readInstance(ref).sampledAtMs > started + 27000);
  std::cout << "Commissioned sensor pair: " << fault << " gave zero valid sources and recovered\n";
}

static void checkDelayedSht() {
  using namespace founderDevices;
  using grovaSignal::Quality;
  const SignalRef temp{"SHT4x@ch3/0x44", SIGNAL_CLIMATE_TEMPERATURE_C};
  // Read the response at an exact time even when a scan intervenes.
  auto delayed = [&](uint32_t delayMs) {
    for (int n = 0; n < 1000 && (!Wire.shtResponsePending[3] || Wire.shtSerialRequested[3]); ++n) {
      advance(5);
    }
    assert(Wire.shtResponsePending[3] && !Wire.shtSerialRequested[3]);
    const uint32_t sent = Wire.shtCommandAt[3];
    nowMs = sent + delayMs;
    for (unsigned n = 0; n < 2 * catalog::DeviceCount && Wire.shtResponsePending[3]; ++n) loop();
    assert(!Wire.shtResponsePending[3] && !Wire.mask);
    return sent;
  };
  nowMs = UINT32_MAX - 4000;
  const auto sent = delayed(9999);
  assert(nowMs < sent);
  const auto good = readInstance(temp);
  assert(good.sampledAtMs == sent && good.ageMs == 9999 && good.quality == Quality::Valid);
  assert(signalRegistry_read(temp.quantity).updatedAtMs == sent);
  const SignalSample recentHumidity{50, uint32_t(nowMs), 0, Quality::Valid};
  assert(founderVirtualClimate::evaluate(good, recentHumidity).quality == Quality::Invalid);
  delayed(10000);
  const auto stale = readInstance(temp);
  assert(stale.sampledAtMs == sent && stale.quality == Quality::Stale);
  assert(!readSignal(temp.quantity, temp.source).valid);
  advance(3000);
  const auto recovered = readInstance(temp);
  assert(recovered.quality == Quality::Valid && recovered.ageMs >= 10);
}

static void checkSampleRollover() {
  // Start near the end of one millis() cycle, then keep both lanes offline.
  nowMs = UINT32_MAX - 18000U;
  founderBus::begin();
  signalRegistry_begin();
  Wire.sht[3] = Wire.scd = true;
  founderDevices::begin();
  advance(15000);
  const founderDevices::SignalRef temp{"SHT4x@ch3/0x44", SIGNAL_CLIMATE_TEMPERATURE_C};
  const founderDevices::SignalRef co2{"SCD41@ch2/0x62", SIGNAL_CLIMATE_CO2_PPM};
  using grovaSignal::Quality;
  Wire.failMask = true;
  nowMs = 20;
  founderDevices::loop();
  for (const auto ref : {temp, co2}) {
    const auto fresh = founderDevices::readInstance(ref);
    assert(fresh.quality == Quality::Valid && fresh.ageMs < founderAutomation::InputMaxAgeMs);
  }
  advance(27000);
  const auto savedTemp = founderDevices::readInstance(temp);
  const auto savedCo2 = founderDevices::readInstance(co2);
  assert(savedTemp.quality == Quality::Stale && savedCo2.quality == Quality::Stale);
  assert(savedTemp.sampledAtMs > UINT32_MAX - founderAutomation::InputMaxAgeMs);
  assert(savedCo2.sampledAtMs > UINT32_MAX - founderAutomation::InputMaxAgeMs);
  assert(!signalRegistry_read(temp.quantity).valid && !signalRegistry_read(co2.quantity).valid);
  // The low 32 bits now coincide with the old samples. No new read succeeded.
  nowMs = std::max(savedTemp.sampledAtMs, savedCo2.sampledAtMs);
  for (const auto ref : {temp, co2}) {
    assert(founderDevices::readInstance(ref).quality == Quality::Missing);
    assert(founderDevices::readClimate(ref.source).quality == Quality::Missing);
  }
  founderDevices::loop();
  for (const auto ref : {temp, co2}) {
    assert(founderDevices::readInstance(ref).quality == Quality::Missing);
    assert(!founderDevices::readSignal(ref.quantity, ref.source).valid);
    assert(!signalRegistry_read(ref.quantity).valid);
    assert(founderDevices::readClimate(ref.source).quality == Quality::Missing);
  }
  Wire.failMask = false;
  nowMs = 100;
  advance(15000);
  for (const auto ref : {temp, co2}) {
    assert(founderDevices::readInstance(ref).quality == Quality::Valid);
    assert(founderDevices::readClimate(ref.source).quality == Quality::Valid);
    assert(signalRegistry_read(ref.quantity).valid);
  }
  checkDelayedSht();
  std::cout << "Physical sensor cache survived rollover, stayed expired and accepted new samples\n";
}

static void checkBindingStorage() {
  using founderDevices::SensorBinding;
  const auto key = "founder-app/sensor-00";
  const uint64_t original = 0x1234ABCD, replacement = 0x80706050;
  SensorBinding first;
  assert(first.bind(0, original));
  const auto saved = testNvs::data.at(key);
  const auto attempts = testNvs::writeAttempts;
  auto unreadable = [&](unsigned position) {
    SensorBinding slot;
    assert(!slot.bind(position, replacement) && !slot.readable());
    assert(!slot.bind(position, replacement, true));
  };
  for (size_t index = 0; index < saved.size(); ++index) {
    testNvs::data[key] = saved;
    testNvs::data[key][index] ^= 1;
    unreadable(0);
    testNvs::data[key].resize(index);
    unreadable(0);
  }
  testNvs::data["founder-app/sensor-01"] = saved;
  unreadable(1);
  testNvs::data[key] = saved;
  testNvs::missKeyOnce = key;
  unreadable(0);
  testNvs::failReadKey = key;
  unreadable(0);
  testNvs::failReadKey.clear();
  assert(testNvs::writeAttempts == attempts);
  testNvs::failKey = key;
  assert(!first.bind(0, replacement, true) && !first.allows(replacement));
  testNvs::failKey.clear();
  SensorBinding afterFailure;
  assert(!afterFailure.bind(0, replacement) && afterFailure.allows(original));
  testNvs::failCommitKey = key;
  assert(!afterFailure.bind(0, replacement, true) && !afterFailure.readable());
  testNvs::failCommitKey.clear();
  assert(testNvs::data.at(key) != saved);
  testNvs::data.clear();
  std::cout << "Sensor identity records: damaged, misplaced and uncertain storage held readings\n";
}

static void checkReplacementAtBoot() {
  using namespace founderDevices;
  // Both channels now report the same serial. Only ch1 is still approved.
  assert(SensorBinding{}.bind(3, 0x00001234));
  assert(SensorBinding{}.bind(6, 0x00005678));
  const auto attempts = testNvs::writeAttempts;
  Wire.sht[0] = Wire.sht[1] = true;
  Wire.shtSerial[0] = Wire.shtSerial[1] = 0x00005678;
  founderBus::begin();
  signalRegistry_begin();
  begin();
  const SignalRef changed{"SHT4x@ch0/0x44", SIGNAL_CLIMATE_HUMIDITY_PCT};
  const SignalRef original{"SHT4x@ch1/0x44", SIGNAL_CLIMATE_HUMIDITY_PCT};
  for (unsigned length = 0; length < 6; ++length) {
    Wire.shtSerialLength = length;
    advance(3500);
    assert(!readSignal(changed.quantity, changed.source).valid);
    assert(!confirmReplacement(changed.source, "00001234", "00005678", 0));
  }
  Wire.shtSerialLength = 6;
  Wire.badCrc = true;
  advance(3500);
  assert(!confirmReplacement(changed.source, "00001234", "00005678", 0));
  Wire.badCrc = false;
  advance(5500);
  assert(readSignal(original.quantity, original.source).valid);
  assert(!readSignal(changed.quantity, changed.source).valid);
  assert(!strcmp(signalRegistry_read(changed.quantity).source, original.source));
  founderAutomation::Config rules;
  rules.count = 1;
  rules.fallbackPercent = 35;
  auto& rule = rules.rules[0];
  strcpy(rule.source, changed.source);
  rule.signal = changed.quantity;
  rule.target = 45;
  rule.band = 10;
  founderAutomation::State state{};
  const auto decide = [&]() {
    return founderAutomation::evaluate(rules, state, nowMs, true, [](unsigned id, const char* source) {
      return readSignal(static_cast<SignalId>(id), source);
    });
  };
  const auto held = decide();
  assert(held.missingMask && held.percent == 35);
  assert(testNvs::writeAttempts == attempts);
  assert(confirmReplacement(changed.source, "00001234", "00005678", 0));
  assert(decide().missingMask);
  advance(3000);
  assert(!decide().missingMask && readSignal(original.quantity, original.source).valid);
  assert(testNvs::writeAttempts == attempts + 1);
  std::cout << "Changed SHT at startup: truncated reads, CRC, duplicate serial and rule fallback passed\n";
}

static void checkLtr390() {
  using grovaSignal::Quality;
  const founderDevices::SignalRef uv{"LTR390@ch3/0x53", SIGNAL_LIGHT_UV_INDEX};
  const auto current = [&]() { return founderDevices::readInstance(uv); };
  auto& sensor = Wire.ltr;
  sensor.present = true;
  sensor.id = 0xA2;
  advance(3000);
  assert(!sensor.resets && current().quality == Quality::Missing);

  sensor.id = 0xB2;
  sensor.resetStuck = true;
  advance(3500);
  assert(sensor.resets && !sensor.enabled);
  sensor.resetStuck = false;
  sensor.wrongMode = true;
  // Finish a failed enable before injecting the reset NACK. A fixed delay
  // can land between a successful reset and the following enable attempt.
  for (unsigned ms = 0; ms < 5000 && sensor.control != 0x02; ms += 5) advance(5);
  assert(sensor.enabled && sensor.control == 0x02 && !sensor.polls && current().quality == Quality::Missing);

  // The reset itself can cause a NACK. The next probe must verify standby.
  const unsigned resets = sensor.resets;
  sensor.wrongMode = false;
  sensor.resetNack = true;
  sensor.raw = 4600;
  advance(4000);
  const auto good = current();
  assert(sensor.resets > resets && good.quality == Quality::Valid && good.value == 2.0f);
  assert(signalRegistry_read(uv.quantity).value == 2.0f);
  sensor.resetNack = false;

  // An absent ready bit, failed status transfer or invalid status must not
  // consume data or make the previous measurement appear fresh.
  const unsigned polls = sensor.polls, reads = sensor.reads;
  sensor.status = 0;
  advance(3000);
  assert(sensor.polls > polls && current().sampledAtMs == good.sampledAtMs);
  sensor.status = 0xFF;
  advance(3500);
  sensor.status = 0x08;
  const unsigned beforeShortStatus = sensor.polls;
  sensor.shortRegister = 0x07;
  advance(3500);
  assert(sensor.polls > beforeShortStatus);
  sensor.shortRegister = -1;
  sensor.nackRegister = 0x07;
  advance(3500);
  assert(sensor.nacks && sensor.reads == reads && current().sampledAtMs == good.sampledAtMs);
  assert(current().quality == Quality::Stale && !signalRegistry_read(uv.quantity).valid);

  sensor.nackRegister = -1;
  sensor.shortRegister = 0x10;
  advance(3500);
  assert(sensor.reads > reads && current().sampledAtMs == good.sampledAtMs);
  sensor.shortRegister = -1;
  const unsigned nacks = sensor.nacks;
  sensor.nackRegister = 0x10;
  advance(3500);
  assert(sensor.nacks > nacks && current().sampledAtMs == good.sampledAtMs);
  sensor.nackRegister = -1;
  for (const auto raw : {0xFFFFFFU, 0x100000U}) {
    sensor.raw = raw;
    const unsigned before = sensor.reads;
    advance(3500);
    assert(sensor.reads > before && current().sampledAtMs == good.sampledAtMs);
    assert(!signalRegistry_read(uv.quantity).valid);
  }
  sensor.raw = 0;
  advance(3500);
  assert(current().quality == Quality::Valid && current().value == 0.0f);
  sensor.raw = 0xFFFFF;
  advance(3000);
  assert(current().quality == Quality::Valid && current().value == 0xFFFFF / 2300.0f);

  // Lose UV mode while still ACKing every probe. Both standby without
  // data and ALS with data ready require a restart before the next read.
  for (const uint8_t control : {0x00, 0x02}) {
    const unsigned priorResets = sensor.resets, priorReads = sensor.reads;
    const auto priorSample = current().sampledAtMs;
    sensor.control = control;
    sensor.status = control ? 0x08 : 0;
    for (unsigned ms = 0; ms < 4000 && sensor.resets == priorResets; ms += 50) advance(50);
    assert(sensor.resets > priorResets && sensor.reads == priorReads);
    assert(current().sampledAtMs == priorSample);
    sensor.status = 0x08;
    sensor.raw = 2300;
    advance(2500);
    assert(sensor.control == 0x0A && current().sampledAtMs != priorSample);
    assert(current().quality == Quality::Valid && current().value == 1.0f);
  }
  assert(signalRegistry_read(uv.quantity).valid && Wire.mask == 0);
  std::cout << "Founder LTR390 reset, control readback, short transfers, 20-bit range and recovery passed\n";
}

static void checkSensorCatalog() {
  using namespace founderDevices;
  static_assert(!catalog::validModelName("Bad@name") && !catalog::validModelName("") &&
                !catalog::validModelName("ABCDEFGHIJKLMNOPQRSTUVWXYZ123"));
  static_assert(!catalog::sensorAddress(0x70) && !catalog::sensorAddress(0x51) &&
                !catalog::sensorAddress(0x3C) && !catalog::sensorAddress(0x3D));
  bool addresses[128] = {};
  for (const auto& candidate : catalog::Candidates) {
    assert(candidate.address < 128 && !addresses[candidate.address]);
    addresses[candidate.address] = true;
    assert((candidate.type == SINGLE) == bool(candidate.onLane));
    assert(candidate.model.name && *candidate.model.name);
    // These physical identities are already saved in deployed controllers.
    const auto slot = candidate.address == 0x44 ? 0 : candidate.address == 0x45 ? 1 :
                      candidate.address == 0x62 ? 2 : catalog::NoBinding;
    assert(candidate.bindingSlot == slot);
  }
  for (const auto* lane : {"root0", "ch7"}) {
    const auto probe = [lane](const char* type, const char* address, SignalId signal) {
      const auto source = std::string(type) + "@" + lane + "/" + address;
      return supportsReference({source.c_str(), signal});
    };
    for (const auto* address : {"0x76", "0x77"}) {
      for (const auto* type : {"BME280", "BMP280"}) {
        assert(probe(type, address, SIGNAL_CLIMATE_TEMPERATURE_C));
        assert(probe(type, address, SIGNAL_CLIMATE_PRESSURE_HPA));
        assert(probe(type, address, SIGNAL_CLIMATE_HUMIDITY_PCT) == !strcmp(type, "BME280"));
      }
    }
    assert(probe("SHT4x", "0x45", SIGNAL_CLIMATE_HUMIDITY_PCT));
    assert(probe("LTR390", "0x53", SIGNAL_LIGHT_UV_INDEX));
    assert(probe("VL53L0X", "0x29", SIGNAL_DISTANCE_MM));
    assert(!probe("VL53L0X", "0x29", SIGNAL_LIGHT_LUX));
    assert(!probe("VL53L0X", "0x53", SIGNAL_DISTANCE_MM));
    assert(probe("VEML7700", "0x10", SIGNAL_LIGHT_LUX));
    assert(!probe("VEML7700", "0x10extra", SIGNAL_LIGHT_LUX));
    assert(!probe("VEML7700", "0x53", SIGNAL_LIGHT_LUX));
    assert(!probe("SHT4x", "0x44", SIGNAL_COUNT));
  }
  assert(supportsReference({"mqtt/room", SIGNAL_DISTANCE_MM}));
  assert(supportsReference({"mqtt/room", SIGNAL_LIGHT_UV_INDEX}));
  assert(!supportsReference({"mqtt/room", SIGNAL_COUNT}));
}

static void checkDriverList(JsonArrayConst drivers) {
  using namespace founderDevices;
  unsigned expected = 0;
  for (const auto& candidate : catalog::Candidates) {
    const auto check = [&](const catalog::Model& model) {
      const auto driver = drivers[expected++];
      assert(driver["address"] == candidate.address && driver["model"] == model.name);
      char source[SourceIdBytes];
      snprintf(source, sizeof(source), "%s@ch7/0x%02X", model.name, candidate.address);
      bool offered[SIGNAL_COUNT] = {};
      for (auto signal : driver["signals"].as<JsonArrayConst>()) {
        SignalId id;
        assert(signalRegistry_idFromName(signal.as<const char*>(), id) && !offered[id]);
        offered[id] = true;
      }
      for (unsigned id = 0; id < SIGNAL_COUNT; ++id)
        assert(offered[id] == supportsReference({source, static_cast<SignalId>(id)}));
    };
    check(candidate.model);
    if (candidate.type == BOSCH) check(catalog::Bmp280);
  }
  assert(drivers.size() == expected);
}

static void checkDistance() {
  using namespace founderDevices;
  using grovaSignal::Quality;
  const SignalRef first{"VL53L0X@ch6/0x29", SIGNAL_DISTANCE_MM};
  const SignalRef second{"VL53L0X@ch7/0x29", SIGNAL_DISTANCE_MM};
  const SignalRef direct{"VL53L0X@root0/0x29", SIGNAL_DISTANCE_MM};
  founderBus::begin();
  signalRegistry_begin();
  begin();
  Wire.vl6 = Wire.vl7 = Wire.sht[1] = true;
  Wire.vl.model = 0xAB;
  Wire.vl2.range = 648;
  advance(5000);
  assert(Wire.mask == 0 && !Wire.vl.writes && !knowsInstance(first));
  const auto checkInventory = [&](bool identified, const char* issue = nullptr) {
    String inventory;
    assert(appendJson(inventory));
    JsonDocument status;
    assert(!deserializeJson(status, std::string("{") + inventory.c_str() + "}"));
    const auto devices = status["devices"].as<JsonArrayConst>();
    assert(devices.size() == (identified ? 3U : 2U));
    const auto other = devices[devices.size() - 1];
    assert(other["source"] == second.source && other["signals"][0]["id"] == "distance.mm");
    assert(other["signals"][0]["unit"] == "mm" && other["signals"][0]["value"] == 648);
    assert(devices[0]["reading_issue"].isUnbound() && other["reading_issue"].isUnbound());
    if (!identified) return;
    const auto target = devices[1];
    assert(target["source"] == first.source && target["ready"] == true);
    if (!issue) {
      assert(target["valid"] == true && target["reading_issue"].isUnbound());
      return;
    }
    const auto signal = target["signals"][0];
    assert(target["valid"] == false && target["age_ms"].isNull() && target["reading_issue"] == issue);
    assert(signal["quality"] == "MISSING" && signal["valid"] == false && signal["value"].isNull());
    assert(signal["sampled_at_ms"].isNull() && signal["age_ms"].isNull());
  };
  checkInventory(false);
  assert(readInstance(second).value == 648 && Wire.vl2.reads && Wire.shtReads);
  assert(!strcmp(signalRegistry_read(first.quantity).source, second.source));
  Wire.vl.model = 0xEE;
  Wire.vl.range = 514;
  advance(4000);
  const auto good = readInstance(first);
  assert(good.quality == Quality::Valid && good.value == 514 && good.ageMs > 0);
  assert(signalRegistry_read(first.quantity).updatedAtMs == good.sampledAtMs);
  assert(!strcmp(signalRegistry_read(first.quantity).source, first.source));
  assert(readInstance(second).value == 648);
  checkInventory(true);

  // Completed shots outside the distance limits differ from rejected shots.
  // Neither exposes the last value, its timestamp or a fabricated zero.
  Wire.vl.range = 2001;
  advance(3000);
  assert(readInstance(first).quality == Quality::Missing);
  assert(!strcmp(signalRegistry_read(first.quantity).source, second.source));
  checkInventory(true, "out_of_range");
  Wire.vl.status = 4;
  advance(3000);
  checkInventory(true, "invalid_range");
  Wire.vl.status = 11;
  Wire.vl.range = 555;
  advance(3000);
  assert(readInstance(first).value == 555);
  checkInventory(true);
  Wire.vl.status = 4;
  advance(3000);
  checkInventory(true, "invalid_range");
  const auto reads = Wire.shtReads;
  Wire.vl.stuck = true;
  advance(5000);
  assert(readInstance(first).quality != Quality::Valid && Wire.shtReads > reads);
  assert(readInstance(second).quality == Quality::Valid && Wire.mask == 0);
  Wire.vl6 = false;
  advance(12000);
  assert(readInstance(first).quality != Quality::Valid);
  checkInventory(false);
  Wire.vl6 = true;
  Wire.vl.stuck = false;
  Wire.vl.status = 11;
  Wire.vl.range = 501;
  advance(5000);
  assert(readInstance(first).value == 501 && readInstance(second).value == 648);
  checkInventory(true);
  assert(Wire.mask == 0);

  // Direct-bus ownership masks the same address downstream on the next scan.
  Wire.vl6 = false;
  Wire.vlRoot = true;
  Wire.vl.range = 725;
  advance(23000);
  assert(readInstance(direct).value == 725 && readInstance(direct).quality == Quality::Valid);
  assert(readInstance(first).quality != Quality::Valid && readInstance(second).quality != Quality::Valid);
  assert(!strcmp(signalRegistry_read(first.quantity).source, direct.source));
  assert(Wire.mask == 0);
  std::cout << "Founder VL53L0X: identification, two ports, quality, retries and direct bus passed\n";
}

static void checkBosch() {
  using namespace founderDevices;
  using grovaSignal::Quality;
  const SignalRef pressure{"BME280@ch5/0x76", SIGNAL_CLIMATE_PRESSURE_HPA};
  const SignalRef temperature{pressure.source, SIGNAL_CLIMATE_TEMPERATURE_C};
  const SignalRef humidity{pressure.source, SIGNAL_CLIMATE_HUMIDITY_PCT};
  auto& chip = Wire.bosch;
  chip.present = true;
  chip.id = 0x61;
  advance(3000);
  assert(!chip.resets && readInstance(pressure).quality == Quality::Missing);
  chip.id = 0x60;
  chip.stuck = true;
  const auto readsBefore = Wire.shtReads;
  advance(3500);
  assert(chip.resets >= 2 && chip.samples == 0 && Wire.shtReads > readsBefore);
  assert(readInstance(pressure).quality == Quality::Missing);
  chip.stuck = false;
  chip.shortRegister = 0xE1;
  advance(2500);
  assert(chip.shortReads && !chip.configuredAt && !chip.samples);
  chip.shortRegister = -1;
  chip.badSettings = true;
  for (unsigned i = 0; i < 700 && !chip.configuredAt; ++i) advance(5);
  assert(chip.configuredAt && !chip.samples);
  chip.badSettings = false;
  // Force a regular 1 s presence probe 10 ms into the 120 ms warm-up.
  const auto priorResets = chip.resets;
  for (unsigned i = 0; i < 500 && chip.resets == priorResets; ++i) advance(5);
  assert(chip.resets == priorResets + 1);
  nowMs = chip.resetAt + 990;
  for (unsigned n = 0; n < 4 * catalog::DeviceCount && !chip.configuredAt; ++n) loop();
  assert(chip.configuredAt == nowMs);
  nowMs += 10;
  for (unsigned n = 0; n < 2 * catalog::DeviceCount; ++n) loop();
  assert(chip.resets == priorResets + 1 && !chip.samples && Wire.mask == 0);
  advance(4000);
  const auto good = readInstance(pressure);
  assert(chip.samples && good.quality == Quality::Valid && fabsf(good.value - 1006.53f) < 0.01f);
  assert(fabsf(readInstance(temperature).value - 25.08f) < 0.01f);
  assert(fabsf(readInstance(humidity).value - 50.81f) < 0.01f);

  // The last humidity byte is missing, so none of the three values may be renewed.
  const auto beforeShort = chip.shortReads;
  chip.shortRegister = 0xF7;
  chip.rawHumidity = 0xFFFF;
  advance(4000);
  assert(chip.shortReads > beforeShort);
  for (const auto ref : {pressure, temperature, humidity}) {
    const auto held = readInstance(ref);
    assert(held.quality == Quality::Valid && held.sampledAtMs == good.sampledAtMs);
  }
  assert(readInstance(humidity).value < 51);
  chip.shortRegister = -1;
  chip.nackRegister = 0xF7;
  advance(10000);
  assert(chip.nacks && !signalRegistry_read(pressure.quantity).valid);
  for (const auto ref : {pressure, temperature, humidity}) {
    const auto stale = readInstance(ref);
    assert(stale.quality == Quality::Stale && stale.sampledAtMs == good.sampledAtMs);
  }
  chip.nackRegister = -1;
  advance(5000);
  assert(readInstance(humidity).quality == Quality::Valid && readInstance(humidity).value == 100);
  chip.rawHumidity = 0;
  advance(3000);
  assert(readInstance(humidity).value == 0);

  // The BMP shares the address but must never request the BME humidity registers.
  const SignalRef bmp{"BMP280@ch5/0x76", SIGNAL_CLIMATE_PRESSURE_HPA};
  chip.id = 0x58;
  advance(6000);
  const auto bmpGood = readInstance(bmp);
  assert(bmpGood.quality == Quality::Valid && bmpGood.value == good.value);
  assert(!knowsInstance({bmp.source, humidity.quantity}) && !knowsInstance(pressure));
  assert(readInstance(humidity).quality == Quality::Missing);
  chip.shortRegister = 0xF7;
  advance(4000);
  assert(readInstance(bmp).sampledAtMs == bmpGood.sampledAtMs);
  chip.shortRegister = -1;
  chip.id = 0x60;
  chip.signedHumidity = true;
  chip.rawHumidity = 500;
  advance(6000);
  assert(readInstance(bmp).quality == Quality::Missing);
  assert(readInstance(pressure).quality == Quality::Valid);
  assert(fabsf(readInstance(humidity).value - 79.085f) < 0.01f);
}

static void checkClimatePriority() {
  // Keep the installed light, pressure and climate probes, then add a
  // higher-priority source at the last mux channel without a restart.
  Wire.sht[0] = Wire.sht[1] = Wire.sht[3] = false;
  Wire.shtSerial[7] = 0xA1234567;
  Wire.sht[7] = Wire.scd = true;
  const auto selected = [](SignalId id, const char* source) {
    const auto alias = signalRegistry_read(id);
    const auto exact = founderDevices::readInstance({source, id});
    assert(alias.valid && !strcmp(alias.source, source));
    assert(exact.quality == grovaSignal::Quality::Valid && alias.value == exact.value &&
           alias.updatedAtMs == exact.sampledAtMs);
  };
  const auto climate = [&](const char* source) {
    advance(15000);
    selected(SIGNAL_CLIMATE_TEMPERATURE_C, source);
    selected(SIGNAL_CLIMATE_HUMIDITY_PCT, source);
    selected(SIGNAL_CLIMATE_PRESSURE_HPA, "BME280@ch5/0x76");
    selected(SIGNAL_LIGHT_LUX, "VEML7700@ch0/0x10");
    selected(SIGNAL_LIGHT_UV_INDEX, "LTR390@ch3/0x53");
  };
  climate("SHT4x@ch7/0x44");
  assert(testNvs::data.count("founder-app/sensor-24"));
  assert(founderDevices::SensorBinding{}.bind(24, Wire.shtSerial[7]));
  const auto writes = testNvs::writeAttempts;
  selected(SIGNAL_CLIMATE_CO2_PPM, "SCD41@ch2/0x62");
  Wire.sht[7] = false;
  climate("AHT20@ch4/0x38");
  Wire.aht = false;
  climate("SCD41@ch2/0x62");
  Wire.scd = Wire.scdDataReady = false;  // Prevent a final simulated read while waiting for the address probe.
  climate("BME280@ch5/0x76");
  assert(!signalRegistry_read(SIGNAL_CLIMATE_CO2_PPM).valid);
  Wire.sht[7] = true;
  climate("SHT4x@ch7/0x44");
  assert(testNvs::writeAttempts == writes);
  std::cout << "Founder sensor catalog: last channel, reconnect, alias priority and independent readings passed\n";
}

// These are synthetic codec vectors. Only the test fixture creates EEPROM bytes.
static void checkSoilMemory(JsonDocument (*snapshot)(uint32_t)) {
  using namespace founderModules;
  auto& memory = Wire.eeprom[1];
  Wire.soilMask = Wire.eepromMask = 1 << 1;
  advance(4000);
  const unsigned nvsWrites = testNvs::writeAttempts;
  ModuleRecord module{};
  module.type = ModuleType::Soil;
  module.hardware = 2;
  module.serial = 0x1234567890ABCDEFULL;
  module.generation = 1;
  module.hasProfile = true;
  module.profile = {"Fixture \"A\" \\ Test", 7, 15, true, {1, 2, 3, 4}, {9, 8, 7, 6}, {0, 0, 0, 1}};
  auto identify = [&]() {
    assert(encodeIdPage(memory.id.data(), memory.id.size(), module));
  };
  auto slot = [&](unsigned index) {
    assert(encodeSlot(memory.data.data() + index * SlotBytes, SlotBytes, module));
  };
  // Poll for a completed asynchronous refresh. Sampling must remain possible
  // on the same port even if only the memory transport has failed.
  auto waitFor = [&](const char* state, unsigned revision = 0) {
    for (unsigned i = 0; i < 200; ++i) {
      advance(100);
      auto d = snapshot(nowMs);
      auto entry = d["soil"][0];
      auto e = entry["eeprom"];
      if (entry["channel"] != 1 || entry["status"] != "ok" || e["state"] != state) continue;
      if (revision && e["profile"]["revision"] != revision) continue;
      if (!revision) assert(e["profile"].isNull());
      assert(entry["instance"].as<uint32_t>() && !entry["sample_ms"].isNull());
      return d;
    }
    std::cerr << "No Soil EEPROM state " << state << " revision " << revision << '\n';
    std::abort();
  };
  const auto blank = waitFor("blank");
  const auto blankEpoch = blank["soil"][0]["instance"].as<uint32_t>();
  identify();
  auto identified = waitFor("empty");
  auto info = identified["soil"][0]["eeprom"];
  assert(info["serial"] == "1234567890ABCDEF" && info["hardware"] == 2 && info["id"] == "valid");
  assert(identified["soil"][0]["instance"] != blankEpoch);
  slot(0);
  auto good = waitFor("valid", 7);
  auto profile = good["soil"][0]["eeprom"]["profile"];
  assert(profile["substrate"] == module.profile.substrate && profile["factory"] == true && profile["mask"] == 15);
  for (unsigned i = 0; i < 4; ++i) {
    assert(profile["dry"][i] == module.profile.dry[i] && profile["wet"][i] == module.profile.wet[i]);
    assert(profile["capdac"][i] == module.profile.capdac[i]);
  }
  ++module.generation;
  ++module.profile.revision;
  slot(1);
  waitFor("valid", 8);
  memory.data[SlotBytes + 32] ^= 1;
  auto fallback = waitFor("valid", 7);
  assert(fallback["soil"][0]["eeprom"]["b"] == "crc_error" &&
         fallback["soil"][0]["eeprom"]["recovered"] == true);
  memory.data[32] ^= 1;
  auto corrupt = waitFor("invalid");
  assert(corrupt["soil"][0]["eeprom"]["a"] == "crc_error");
  memory.data[32] ^= 1;
  memory.data[SlotBytes + 32] ^= 1;
  waitFor("valid", 8);
  memory.id[28] ^= 1;
  auto badIdentity = waitFor("invalid");
  assert(badIdentity["soil"][0]["eeprom"]["id"] == "crc_error");
  memory.id.fill(0xff);
  waitFor("conflict");  // Both profiles exist but lack an authoritative identity.
  identify();
  waitFor("valid", 8);
  module.type = ModuleType::Climate;
  identify();
  auto wrongType = waitFor("conflict");
  assert(wrongType["soil"][0]["eeprom"]["id"] == "valid");
  module.type = ModuleType::Soil;
  identify();
  waitFor("valid", 8);
  for (const auto badAddress : {0x54, 0x5C}) {
    auto beforeError = waitFor("valid", 8);
    memory.shortAddress = badAddress;
    auto error = waitFor("io_error");
    assert(error["soil"][0]["instance"] != beforeError["soil"][0]["instance"]);
    memory.shortAddress = -1;
    waitFor("valid", 8);
  }
  // A different, valid ID on the same channel must not inherit either slot.
  const auto old = waitFor("valid", 8);
  ++module.serial;
  identify();
  auto mismatch = waitFor("conflict");
  assert(mismatch["soil"][0]["instance"] != old["soil"][0]["instance"]);
  --module.serial;
  identify();
  waitFor("valid", 8);
  Wire.eeprom[4] = memory;
  Wire.eepromMask = Wire.soilMask = (1 << 1) | (1 << 4);
  auto duplicate = waitFor("conflict");
  assert(duplicate["soil"].size() == 2 && duplicate["soil"][1]["eeprom"]["state"] == "conflict");
  assert(duplicate["soil"][1]["eeprom"]["profile"].isNull());
  // Losing read access to the duplicate's ID does not resolve the conflict.
  Wire.eeprom[4].shortAddress = 0x5C;
  advance(4000);
  auto unreadable = snapshot(nowMs);
  assert(unreadable["soil"][1]["eeprom"]["state"] == "io_error");
  assert(unreadable["soil"][0]["eeprom"]["state"] == "conflict");
  assert(unreadable["soil"][0]["eeprom"]["profile"].isNull());
  Wire.eepromMask = Wire.soilMask = 1 << 1;
  auto beforeLoss = waitFor("valid", 8);
  Wire.eepromMask = 0;
  advance(4000);
  assert(snapshot(nowMs)["soil"].isNull());
  Wire.eepromMask = 1 << 1;
  auto restored = waitFor("valid", 8);
  assert(restored["soil"][0]["instance"] != beforeLoss["soil"][0]["instance"]);
  // More than one non-factory profile cannot be selected implicitly.
  ++module.generation;
  module.profile.factory = false;
  auto extra = module.profile;
  ++extra.revision;
  assert(encodeSlot(memory.data.data(), SlotBytes, module, nullptr, 0, &extra, 1));
  waitFor("multiple");
  module.profile.factory = true;
  assert(encodeSlot(memory.data.data(), SlotBytes, module, nullptr, 0, &extra, 1));
  auto preferred = waitFor("valid", 8);
  assert(preferred["soil"][0]["eeprom"]["profile"]["factory"] == true);
  assert(memory.payloadReads && !Wire.eepromDataWrites && testNvs::writeAttempts == nvsWrites);
  std::cout << "Soil EEPROM: random reads, blank ID, two slots, CRC, short reads, exchange, duplicate and loss passed\n";
}

static void checkClimateMemory(JsonDocument (*snapshot)(uint32_t)) {
  using namespace founderModules;
  // Keep the Soil on port 1 active throughout the Climate diagnostics.
  constexpr unsigned lane = 7;
  auto& memory = Wire.eeprom[lane];
  const auto writes = testNvs::writeAttempts;
  const auto samples = Wire.shtReads;
  auto inspect = [&](uint32_t at) {
    auto status = snapshot(at);
    JsonDocument result;
    for (JsonObjectConst d : status["devices"].as<JsonArrayConst>()) {
      if (d["source"] != "SHT4x@ch7/0x44") continue;
      assert(d["ready"] == true && d["signals"].size() == 2);
      if (at == nowMs) for (JsonObjectConst signal : d["signals"].as<JsonArrayConst>())
        assert(signal["valid"] == true);
      result.set(d);
      break;
    }
    assert(!result.isNull());
    return result;
  };
  auto waitFor = [&](const char* id) {
    for (unsigned i = 0; i < 180; ++i) {
      advance(100);
      auto d = inspect(nowMs);
      if (d["eeprom"]["id"] == id) return d;
    }
    std::cerr << "No Climate EEPROM ID status " << id << '\n';
    std::abort();
  };
  assert(Wire.sht[lane] && !(Wire.eepromMask & (1 << lane)));
  assert(inspect(nowMs)["eeprom"].isNull());
  const auto idReads = memory.idReads;
  Wire.eepromMask |= 1 << lane;
  auto blank = waitFor("blank");
  assert(blank["eeprom"]["a_header"] == "blank" && blank["eeprom"]["b_header"] == "blank");
  assert(memory.idReads >= idReads + 2 && memory.headerReads[0] && memory.headerReads[1]);
  assert(inspect(nowMs + 15000)["eeprom"].isNull());

  ModuleRecord module{};
  module.type = ModuleType::Climate;
  module.hardware = 2;
  module.serial = 0x0112233445566778ULL;
  module.hasChip = true;
  module.chip = Wire.shtSerial[lane];
  auto identify = [&]() {
    assert(encodeIdPage(memory.id.data(), memory.id.size(), module));
  };
  identify();
  memory.data[SlotBytes + 31] = 0;  // Nonempty header alone cannot validate a profile.
  auto valid = waitFor("valid");
  assert(valid["eeprom"]["a_header"] == "blank" && valid["eeprom"]["b_header"] == "present");
  for (const int address : {0x54, 0x5C}) {
    memory.shortAddress = address;
    auto error = waitFor("io_error");
    assert(error["eeprom"]["a_header"].isNull() && error["eeprom"]["b_header"].isNull());
    memory.shortAddress = -1;
    waitFor("valid");
  }
  ++module.chip;
  identify();
  waitFor("conflict");
  --module.chip;
  identify();
  waitFor("valid");
  module.hasChip = false;
  module.type = ModuleType::Soil;
  identify();
  waitFor("conflict");
  memory.id[28] ^= 1;
  waitFor("crc_error");
  assert(!memory.payloadReads);
  Wire.eepromMask &= ~(1 << lane);
  advance(14000);
  assert(inspect(nowMs)["eeprom"].isNull());
  assert(Wire.shtReads > samples && !Wire.eepromDataWrites && testNvs::writeAttempts == writes);
  std::cout << "Climate EEPROM: absence, blank headers, chip serial, wrong type, CRC, short reads and recovery passed\n";
}

static void checkSoilPorts() {
  const auto snapshot = [](uint32_t at) {
    String out("{");
    assert(founderDevices::appendJson(out, at));
    out += '}';
    JsonDocument doc;
    assert(!deserializeJson(doc, out.c_str()));
    assert(Wire.mask == 0 && !Wire.eepromDataWrites);
    return doc;
  };
  // Neither a lone generic FDC1004 nor the two Climate EEPROM addresses
  // alone are enough to initiate conversions.
  Wire.soilMask = 1 << 1;
  Wire.eepromMask = 1 << 2;
  advance(3000);
  assert(snapshot(nowMs)["soil"].isNull() && !Wire.soilWrites);
  Wire.eepromMask |= Wire.soilMask;
  Wire.soilVendor = 0;
  advance(3000);
  assert(snapshot(nowMs)["soil"].isNull() && !Wire.soilWrites);
  Wire.soilVendor = 0x5449;
  Wire.soilDevice = 0x1005;
  advance(3000);
  assert(snapshot(nowMs)["soil"].isNull() && !Wire.soilWrites && !Wire.eepromReads);
  Wire.soilDevice = 0x1004;
  Wire.eepromMask |= 1 << 4;
  Wire.soilMask |= 1 << 4;
  const auto previousReads = Wire.shtReads;
  advance(5000);
  auto doc = snapshot(nowMs);
  assert(Wire.shtReads > previousReads && Wire.soilWrites && doc["soil"].size() == 2);
  for (unsigned i = 0; i < 2; ++i) {
    const unsigned port = i ? 4 : 1;
    const auto entry = doc["soil"][i];
    assert(entry["channel"] == port && entry["status"] == "ok" && entry["zones"].size() == 4);
    assert(entry["instance"].as<uint32_t>() > 0 && entry["sample_ms"].is<uint32_t>());
    for (unsigned z = 0; z < 4; ++z) {
      const auto reading = entry["zones"][z];
      assert(reading["zone"] == z + 1 && reading["pf"] == port + 4 - z);
      assert(reading["capdac"] == 0);
      assert(reading["age_ms"].as<unsigned>() < 4000);
    }
  }
  auto stale = snapshot(nowMs + 10000);
  assert(stale["soil"][0]["status"] == "stale" && stale["soil"][0]["zones"][0]["pf"].isNull());
  Wire.soilMask = 1 << 1;
  advance(3000);
  assert(snapshot(nowMs)["soil"].size() == 1);
  Wire.soilStuck = true;
  advance(4000);
  assert(snapshot(nowMs)["soil"][0]["status"] != "ok");
  Wire.soilStuck = false;
  advance(4000);
  assert(snapshot(nowMs)["soil"][0]["status"] == "ok");
  // A new ACK on the root, or an unverified root after a timeout, must
  // stop downstream work even while a previous conversion was pending.
  for (const int conflict : {0x50, 0x54, 0x5C}) {
    Wire.soilRoot = conflict == 0x50;
    Wire.rootTimeoutAddress = Wire.soilRoot ? -1 : conflict;
    const auto writes = Wire.soilWrites;
    const auto reads = Wire.eepromReads;
    nowMs += 10000;
    advance(3000);
    assert(snapshot(nowMs)["soil"].isNull() && Wire.soilWrites == writes);
    assert(Wire.eepromReads == reads);
    Wire.soilRoot = false;
    Wire.rootTimeoutAddress = -1;
    nowMs += 10000;
    advance(4000);
    assert(snapshot(nowMs)["soil"][0]["status"] == "ok");
  }
  Wire.soilMask = Wire.eepromMask = 0xff;
  advance(18000);
  const auto full = snapshot(nowMs);
  assert(full["soil"].size() == 8);
  // With 0x50 present on every port, the Climate probe cannot claim an EEPROM.
  for (JsonObjectConst d : full["devices"].as<JsonArrayConst>()) assert(d["eeprom"].isNull());
  for (unsigned port = 0; port < 8; ++port) {
    assert(full["soil"][port]["status"] == "ok");
    assert(full["soil"][port]["zones"][0]["pf"] == port + 4);
    const auto& m = Wire.eeprom[port];
    assert(m.idReads && m.headerReads[0] && m.headerReads[1] && !m.payloadReads);
  }
  std::cout << "Soil candidates: eight isolated ports, ID checks, raw zones, loss, stale data and recovery passed\n";
  checkSoilMemory(snapshot);
  checkClimateMemory(snapshot);
}
int main(int argc, char** argv) {
  if (argc == 2 && !strcmp(argv[1], "distance")) {
    checkDistance();
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "replacement")) {
    checkReplacementAtBoot();
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "rollover")) {
    checkSampleRollover();
    return 0;
  }
  if (argc == 2 || argc == 3) {
    checkCommissionedPair(argv[1], argc == 3 ? argv[2] : nullptr);
    return 0;
  }
  checkSensorCatalog();
  checkBindingStorage();
  testSharedRuleInputs();
  auto& inputs = founderMqttInputs::bank();
  JsonDocument settings;
  assert(!deserializeJson(settings, R"([{"id":"room","signal":"climate.humidity_pct"}])"));
  assert(inputs.parse(settings.as<JsonVariantConst>()));
  const founderDevices::SignalRef external{"mqtt/room", SIGNAL_CLIMATE_HUMIDITY_PCT};
  assert(founderDevices::supportsReference(external) && founderDevices::knowsInstance(external));
  String externalInventory;
  assert(founderDevices::descriptorJson(externalInventory, "core", "boot"));
  JsonDocument descriptor;
  assert(!deserializeJson(descriptor, externalInventory.c_str()));
  checkDriverList(descriptor["i2c_drivers"].as<JsonArrayConst>());
  // An incomplete catalogue must fail the whole snapshot.
  String truncated;
  testString::appendLimit = externalInventory.indexOf("VL53L0X") + 2;
  assert(!founderDevices::descriptorJson(truncated, "core", "boot"));
  testString::appendLimit = testString::NoLimit;
  auto remote = descriptor["mqtt_inputs"][0].as<JsonObjectConst>();
  assert(remote["source"] == "mqtt/room" && remote["minimum"] == 0 && remote["maximum"] == 100 &&
         remote["timestamp_resolution_ms"] == 1000 && remote["serial_hex"].isUnbound());
  assert(!founderDevices::knowsInstance({"mqtt/room", SIGNAL_CLIMATE_TEMPERATURE_C}));
  founderAutomation::Config rules;
  rules.count = 1;
  rules.fallbackPercent = 35;
  auto& rule = rules.rules[0];
  strcpy(rule.source, external.source);
  rule.signal = external.quantity;
  rule.target = 50;
  rule.band = 10;
  founderAutomation::State ruleState{};
  const auto decision = [&]() {
    return founderAutomation::evaluate(rules, ruleState, nowMs, true, [](unsigned id, const char* source) {
      return founderDevices::readSignal(static_cast<SignalId>(id), source);
    });
  };
  assert(decision().percent == 35 && decision().missingMask);
  constexpr char payload[] = R"({"v":1,"unit":"%","epoch_s":100000,"value":50})";
  assert(inputs.accept(0, payload, sizeof(payload)-1, 100000, nowMs));
  assert(!founderDevices::readSignal(external.quantity, external.source).sampleTimeKnown);
  const founderDevices::SignalSample localTemperature{21, uint32_t(nowMs), 0, grovaSignal::Quality::Valid};
  const auto externalHumidity = founderDevices::readInstance(external, nowMs);
  assert(externalHumidity.quality == grovaSignal::Quality::Valid && externalHumidity.value == 50);
  assert(founderVirtualClimate::evaluate(localTemperature, externalHumidity).quality == grovaSignal::Quality::Missing);
  auto preciselyTimed = externalHumidity;
  preciselyTimed.sampleTimeKnown = true;
  assert(founderVirtualClimate::evaluate(localTemperature, preciselyTimed).quality == grovaSignal::Quality::Valid);
  assert(founderVirtualClimate::pairTiming(founderDevices::readInstance(external), founderDevices::readInstance(external)).quality ==
         grovaSignal::Quality::Missing);
  assert(!decision().missingMask && decision().percent == 0);
  inputs.expire(0, nowMs);
  assert(decision().missingMask && decision().percent == 35);
  inputs = founderMqttInputs::Bank{};
  using founderDevices::supportsReference;
  assert(supportsReference({"SHT4x@ch7/0x44", SIGNAL_CLIMATE_HUMIDITY_PCT}));
  assert(supportsReference({"BME280@root0/0x76", SIGNAL_CLIMATE_HUMIDITY_PCT}));
  assert(supportsReference({"BMP280@root0/0x77", SIGNAL_CLIMATE_PRESSURE_HPA}));
  assert(!supportsReference({"BMP280@root0/0x77", SIGNAL_CLIMATE_HUMIDITY_PCT}));
  assert(!supportsReference({"SHT4x@ch8/0x44", SIGNAL_CLIMATE_TEMPERATURE_C}));
  assert(!supportsReference({"SHT4x@ch7/0x46", SIGNAL_CLIMATE_TEMPERATURE_C}));
  assert(!supportsReference({"SHT4x@ch7/0x44", SIGNAL_CLIMATE_CO2_PPM}));
  assert(!supportsReference({nullptr, SIGNAL_CLIMATE_TEMPERATURE_C}));
  founderBus::begin();
  signalRegistry_begin();
  Wire.sht[0] = Wire.sht[1] = Wire.sht[3] = true;
  Wire.veml = Wire.scd = true;
  Wire.wrongVemlConfig = true;
  Wire.shtTemperatureOffset[1] = 2048;
  Wire.shtSerial[0] = 0x1234ABCD;
  founderDevices::begin();
  assert(founderDevices::rootScanStatus().completed == 0);
  Wire.rootTimeoutAddress = 0x45;
  advance(2000);
  assert(founderDevices::rootScanStatus().transportFailures == 1);
  assert(founderDevices::rootScanStatus().completed == 0);
  assert(Wire.shtCommands == 0 && Wire.vemlStartedAt == 0 && Wire.scdStops == 0);
  Wire.rootTimeoutAddress = -1;
  nowMs += 10000;
  const unsigned initialRootProbes = Wire.rootProbes;
  founderDevices::loop();
  assert(Wire.rootProbes == initialRootProbes);
  for (unsigned i = 1; i <= founderDevices::catalog::CandidateCount; ++i) {
    founderDevices::loop();
    assert(Wire.rootProbes == initialRootProbes + i);
    assert(Wire.mask == 0);
  }
  const auto initialScan = founderDevices::rootScanStatus();
  assert(initialScan.completed == 1 && initialScan.completedAtMs == nowMs);
  assert(initialScan.scopeFailures == 0 && initialScan.transportFailures == 1);
  advance(4000);
  assert(Wire.shtCommands >= 6 && Wire.shtReads >= 6);
  const auto rejectedLux = founderDevices::readInstance({"VEML7700@ch0/0x10", SIGNAL_LIGHT_LUX});
  assert(rejectedLux.quality != grovaSignal::Quality::Valid);
  Wire.wrongVemlConfig = false;
  advance(4000);
  const auto lux = founderDevices::readInstance({"VEML7700@ch0/0x10", SIGNAL_LIGHT_LUX});
  assert(lux.quality == grovaSignal::Quality::Valid && fabsf(lux.value - 12.4416f) < 0.0001f);
  assert(Wire.vemlStartedAt && Wire.vemlFirstReadAt - Wire.vemlStartedAt >= 200);
  assert(Wire.shtReadsAtVemlFirstRead >= Wire.shtReadsAtVemlStart);
  const auto co2 = founderDevices::readInstance({"SCD41@ch2/0x62", SIGNAL_CLIMATE_CO2_PPM});
  assert(co2.quality == grovaSignal::Quality::Valid && co2.value == 525);
  assert(Wire.scdStops == 1 && Wire.scdStarts == 1);
  const founderDevices::SignalRef co2Ref{"SCD41@ch2/0x62", SIGNAL_CLIMATE_CO2_PPM};
  Wire.scdDataReady = false;
  const auto firstPollCount = Wire.scdPolls;
  const auto shtReadsBeforeScd = Wire.shtReads;
  advance(3200);
  assert(Wire.scdPolls - firstPollCount >= 2 && Wire.scdPolls - firstPollCount <= 4);
  assert(Wire.shtReads > shtReadsBeforeScd);
  assert(founderDevices::readInstance(co2Ref).sampledAtMs == co2.sampledAtMs);

  Wire.scdFailPoll = true;
  for (int n = 0; n < 4 && !Wire.scdPollFailures; ++n) advance(500);
  assert(Wire.scdPollFailures == 1);
  Wire.scdFailPoll = false;
  Wire.scdDataReady = true;
  assert(founderDevices::readInstance(co2Ref).sampledAtMs == co2.sampledAtMs);
  advance(4500);
  assert(Wire.scdStops == 2 && Wire.scdStarts == 2);
  assert(founderDevices::readInstance(co2Ref).sampledAtMs > co2.sampledAtMs);
  String identified;
  const unsigned reads = Wire.shtReads, polls = Wire.scdPolls;
  assert(founderDevices::descriptorJson(identified, "cube", "boot"));
  assert(identified.indexOf("1234ABCD") >= 0 && identified.indexOf("00000000007B") >= 0);
  assert(identified.indexOf("00000000\",\"replacements_since_boot\":0") >= 0);
  assert(identified.indexOf("\"cube_id\":\"cube\",\"boot_session_id\":\"boot\"") >= 0);
  assert(identified.indexOf("\"reference_readings\":[{\"signal\":\"climate.temperature_c\",\"quality\":\"OK\"") >= 0);
  assert(identified.indexOf("\"signal\":\"climate.co2_ppm\",\"quality\":\"OK\",\"raw_value\":525") >= 0);
  JsonDocument descriptors;
  assert(!deserializeJson(descriptors, identified.c_str()));
  unsigned scdRows = 0;
  for (auto device : descriptors["items"].as<JsonArrayConst>()) {
    if (device["serial_hex"] != "00000000007B") continue;
    assert(device["source"] == co2Ref.source);
    const auto readings = device["reference_readings"].as<JsonArrayConst>();
    assert(readings.size() == 3);
    for (auto id : {SIGNAL_CLIMATE_CO2_PPM, SIGNAL_CLIMATE_TEMPERATURE_C, SIGNAL_CLIMATE_HUMIDITY_PCT}) {
      auto sample = founderDevices::readInstance({co2Ref.source, id});
      unsigned matches = 0;
      for (auto reading : readings) {
        if (reading["signal"] != signalRegistry_name(id)) continue;
        assert(reading["quality"] == "OK" && reading["raw_value"] == sample.value);
        assert(reading["sampled_at_ms"] == sample.sampledAtMs && reading["age_ms"] == sample.ageMs);
        ++matches;
      }
      assert(matches == 1);
    }
    ++scdRows;
  }
  assert(scdRows == 1 && Wire.shtReads == reads && Wire.scdPolls == polls);
  assert(founderDevices::matchesSerial(co2Ref.source, "00000000007B") &&
         !founderDevices::matchesSerial(co2Ref.source, "00000000007C"));
  auto& offset = founderOffsets::registry().table.entries[0];
  strcpy(offset.source, co2Ref.source);
  strcpy(offset.serial, "00000000007B");
  offset.channel = founderOffsets::Channel::Temperature;
  offset.milli = -1250;
  identified = "";
  assert(founderDevices::descriptorJson(identified, "cube", "boot"));
  assert(!deserializeJson(descriptors, identified.c_str()));
  unsigned corrected = 0;
  for (auto device : descriptors["items"].as<JsonArrayConst>()) {
    for (auto reading : device["reference_readings"].as<JsonArrayConst>()) {
      if (device["source"] != co2Ref.source || reading["signal"] != "climate.temperature_c") {
        assert(reading["corrected_value"].isUnbound());
        continue;
      }
      const auto raw = founderDevices::readInstance({co2Ref.source, SIGNAL_CLIMATE_TEMPERATURE_C});
      assert(reading["raw_value"] == raw.value && reading["offset_milli"] == -1250);
      assert(reading["corrected_value"] == raw.value - 1.25f);
      ++corrected;
    }
  }
  assert(corrected == 1 && Wire.shtReads == reads && Wire.scdPolls == polls);
  Wire.scdFailPoll = true;
  for (unsigned i = 0; i < 6 && Wire.scdPollFailures < 2; ++i) advance(500);
  assert(Wire.scdPollFailures == 2);
  identified = "";
  assert(founderDevices::descriptorJson(identified, "cube", "boot"));
  assert(identified.indexOf("corrected_value") < 0 && !founderDevices::matchesSerial(co2Ref.source, "00000000007B"));
  assert(!deserializeJson(descriptors, identified.c_str()));
  for (auto device : descriptors["items"].as<JsonArrayConst>()) assert(device["serial_hex"] != "00000000007B");
  Wire.scdFailPoll = false;
  Wire.scdDataReady = false;
  Wire.scdSerial = 0x0123456789AB;
  for (unsigned i = 0; i < 8 && Wire.scdStarts < 3; ++i) advance(500);
  assert(Wire.scdStarts == 3);
  identified = "";
  assert(founderDevices::descriptorJson(identified, "cube", "boot"));
  assert(identified.indexOf("0123456789AB\",\"replacements_since_boot\":1") >= 0);
  assert(!founderDevices::matchesSerial(co2Ref.source, "00000000007B") &&
         !founderDevices::matchesSerial(co2Ref.source, "0123456789AB"));
  assert(identified.indexOf("\"previous_serial_hex\":\"00000000007B\"") >= 0);
  assert(identified.indexOf("corrected_value") < 0);
  assert(identified.indexOf("\"signal\":\"climate.co2_ppm\",\"quality\":\"MISSING\",\"raw_value\":null") >= 0);
  assert(founderDevices::readInstance(co2Ref).quality == grovaSignal::Quality::Missing);
  Wire.scdDataReady = true;
  advance(2500);
  assert(founderDevices::readInstance(co2Ref).quality == grovaSignal::Quality::Missing);
  assert(!signalRegistry_read(SIGNAL_CLIMATE_CO2_PPM).valid);
  assert(!founderDevices::readSignal(SIGNAL_CLIMATE_CO2_PPM, co2Ref.source).valid);
  assert(founderDevices::readClimate(co2Ref.source).quality == grovaSignal::Quality::Missing);
  const auto writes = testNvs::writeAttempts;
  using founderDevices::confirmReplacement;
  assert(!confirmReplacement(co2Ref.source, "00000000007B", "0123456789AB", 0));
  assert(!confirmReplacement(co2Ref.source, "00000000007C", "0123456789AB", 1));
  assert(!confirmReplacement(co2Ref.source, "00000000007B", "0123456789AC", 1));
  assert(!confirmReplacement("SCD41@ch1/0x62", "00000000007B", "0123456789AB", 1));
  assert(testNvs::writeAttempts == writes);
  founderDevices::SensorBinding restarted;
  assert(!restarted.bind(11, Wire.scdSerial) && restarted.accepted() == 123);
  assert(confirmReplacement(co2Ref.source, "00000000007B", "0123456789AB", 1));
  assert(!confirmReplacement(co2Ref.source, "00000000007B", "0123456789AB", 1));
  assert(founderDevices::matchesSerial(co2Ref.source, "0123456789AB"));
  assert(founderDevices::readInstance(co2Ref).quality == grovaSignal::Quality::Missing);
  advance(2500);
  assert(founderDevices::readInstance(co2Ref).quality == grovaSignal::Quality::Valid);
  assert(signalRegistry_read(SIGNAL_CLIMATE_CO2_PPM).valid);
  assert(founderDevices::SensorBinding{}.bind(11, Wire.scdSerial));
  assert(testNvs::writeAttempts == writes + 1);
  identified = "";
  assert(founderDevices::descriptorJson(identified, "cube", "boot") && identified.indexOf("corrected_value") < 0);
  offset = {};
  Wire.scd = false;  // Isolate the existing SHT4x-only fault tests below.
  String inventory;
  assert(founderDevices::appendJson(inventory));
  for (size_t limit = 0; limit < inventory.length(); ++limit) {
    String partial;
    testString::appendLimit = limit;
    assert(!founderDevices::appendJson(partial));
  }
  testString::appendLimit = testString::NoLimit;
  std::string text = inventory.c_str();
  assert(text.find("\"channel\":0") != std::string::npos &&
         text.find("\"channel\":1") != std::string::npos);
  auto first = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  assert(first.valid && std::string(first.source).find("ch0") != std::string::npos);
  assert(first.value > 24 && first.value < 26);
  assert(founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, first.source).valid);
  using founderDevices::readInstance;
  using grovaSignal::Quality;
  const std::string source = first.source;
  const founderDevices::SignalRef firstTemp{source.c_str(), SIGNAL_CLIMATE_TEMPERATURE_C};
  const founderDevices::SignalRef secondTemp{"SHT4x@ch1/0x44", SIGNAL_CLIMATE_TEMPERATURE_C};
  const auto left = readInstance(firstTemp);
  const auto right = readInstance(secondTemp);
  assert(left.quality == Quality::Valid && right.quality == Quality::Valid);
  assert(left.value == first.value && right.value > 30 && right.value < 31);
  assert(left.sampledAtMs == first.updatedAtMs && left.ageMs == nowMs - left.sampledAtMs);
  assert(right.ageMs == nowMs - right.sampledAtMs);
  const auto firstClimate = founderDevices::readClimate(firstTemp.source);
  const auto secondClimate = founderDevices::readClimate(secondTemp.source);
  assert(firstClimate.quality == Quality::Valid && secondClimate.quality == Quality::Valid);
  assert(firstClimate.values.vpdKpa < secondClimate.values.vpdKpa);
  assert(firstClimate.sampledAtMs == left.sampledAtMs);
  const auto same = founderDevices::readClimatePair(firstTemp.source, firstTemp.source, nowMs);
  assert(same.quality == Quality::Valid && same.sampledAtMs == left.sampledAtMs &&
         same.values.vpdKpa == firstClimate.values.vpdKpa);
  const auto mixed = founderDevices::readClimatePair(firstTemp.source, secondTemp.source, nowMs);
  const auto humidity = readInstance({secondTemp.source, SIGNAL_CLIMATE_HUMIDITY_PCT});
  const auto expected = founderVirtualClimate::evaluate(left, humidity);
  assert(mixed.quality == Quality::Valid && mixed.values.vpdKpa == expected.values.vpdKpa &&
         mixed.sampledAtMs == expected.sampledAtMs);
  using Choices = std::vector<std::pair<std::string, std::string>>;
  const auto collect = [](void* context, const char* source, const char* quality) {
    static_cast<Choices*>(context)->emplace_back(source, quality);
    return true;
  };
  const auto choiceFor = [](const Choices& choices, const std::string& source) -> std::string {
    for (const auto& choice : choices) {
      if (choice.first == source) return choice.second;
    }
    return {};
  };
  Choices choices;
  assert(founderDevices::visitSourceQuality("climate.temperature_c", nowMs, collect, &choices));
  assert(choiceFor(choices, firstTemp.source) == "OK" && choiceFor(choices, secondTemp.source) == "OK");
  assert(choiceFor(choices, "VEML7700@ch0/0x10").empty());
  choices.clear();
  const auto staleAt = left.sampledAtMs + founderAutomation::InputMaxAgeMs;
  assert(founderDevices::visitSourceQuality("climate.temperature_c", staleAt, collect, &choices));
  assert(choiceFor(choices, firstTemp.source) == "STALE");
  choices.clear();
  assert(founderDevices::visitSourceQuality("climate.air_vpd_kpa", staleAt, collect, &choices));
  assert(choiceFor(choices, firstTemp.source) == "UNAVAILABLE");
  assert(!founderDevices::visitSourceQuality("climate.air_vpd_kpa", nowMs,
      [](void*, const char*, const char* quality) {
        assert(!strcmp(quality, "OK"));
        return false;
      }, nullptr));
  assert(text.find("\"air_vpd_kpa\":") != std::string::npos);
  assert(readInstance({secondTemp.source, SIGNAL_CLIMATE_HUMIDITY_PCT}).quality == Quality::Valid);
  const auto unsupported = readInstance({secondTemp.source, SIGNAL_CLIMATE_CO2_PPM});
  assert(unsupported.quality == Quality::Missing && unsupported.ageMs == UINT32_MAX &&
         isnan(unsupported.value));
  assert(readInstance({"SHT4x@ch2/0x44", firstTemp.quantity}).quality == Quality::Missing);
  assert(readInstance({nullptr, firstTemp.quantity}).quality == Quality::Missing);
  assert(text.find("\"quality\":\"OK\"") != std::string::npos &&
         text.find("\"sampled_at_ms\":") != std::string::npos);
  assert(text.find("\"signals\":") != std::string::npos);
  const auto originalNow = nowMs;
  const uint32_t capturedAt = left.sampledAtMs + founderAutomation::InputMaxAgeMs - 1;
  nowMs = capturedAt;
  millisStep = 1;
  String boundary;
  assert(founderDevices::appendJson(boundary));
  millisStep = 0;
  assert(nowMs == capturedAt + 1);
  const std::string boundaryJson = boundary.c_str();
  const auto sourceOffset = boundaryJson.find("\"source\":\"" + source + "\"");
  const auto start = boundaryJson.rfind("{\"type\"", sourceOffset);
  const auto end = boundaryJson.find("{\"type\"", sourceOffset);
  assert(sourceOffset != std::string::npos && start != std::string::npos);
  const auto row = boundaryJson.substr(start, end - start);
  assert(row.find("\"valid\":true") != std::string::npos &&
         row.find("\"age_ms\":9999") != std::string::npos &&
         row.find("\"quality\":\"STALE\"") == std::string::npos);
  const auto checkHistory = [](uint32_t captured, unsigned expected) {
    static unsigned raw, vpd;
    raw = vpd = 0;
    founderDevices::forEachSignal(captured, [](const char* source, SignalId, const founderDevices::SignalSample& s) {
      if (!strcmp(source, "SHT4x@ch0/0x44") && s.quality == Quality::Valid) {
        assert(s.ageMs == 9999);
        ++raw;
      }
    });
    founderDevices::forEachAirVpd(captured, [](const char* source, float, uint32_t age) {
      if (!strcmp(source, "SHT4x@ch0/0x44")) {
        assert(age == 9999);
        ++vpd;
      }
    });
    assert(raw == 2 * expected && vpd == expected);
  };
  checkHistory(capturedAt, 1);
  nowMs = originalNow;

  // Brief CRC failures retain the exact source and original sample timestamp.
  Wire.badCrc = true;
  advance(3000);
  auto held = founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str());
  assert(held.valid && held.ageMs >= 3000 && held.ageMs < 10000);
  Wire.badCrc = false;
  advance(3000);
  assert(founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str()).valid);
  // Loss does not immediately erase the sample or switch an exact-source rule.
  Wire.sht[0] = false;
  advance(3000);
  held = founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str());
  assert(held.valid);
  // The history capture uses the same cache as the rule and VPD, independent of discovery.
  String afterUnplug;
  assert(founderDevices::appendJson(afterUnplug) && afterUnplug.indexOf(firstTemp.source) < 0);
  // Boundary is measured from last success, not from detecting the failure.
  nowMs += 9999 - held.ageMs;
  assert(founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str()).valid);
  const auto heldSample = readInstance(firstTemp);
  assert(heldSample.quality == Quality::Valid && heldSample.ageMs == 9999);
  checkHistory(nowMs, 1);
  ++nowMs;
  checkHistory(nowMs, 0);
  const auto stale = readInstance(firstTemp);
  assert(stale.quality == Quality::Stale && stale.ageMs == 10000 &&
         stale.sampledAtMs == heldSample.sampledAtMs);
  assert(!founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str()).valid);
  advance(1000);
  assert(!founderDevices::readSignal(SIGNAL_CLIMATE_TEMPERATURE_C, source.c_str()).valid);
  auto fallback = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  assert(fallback.valid && std::string(fallback.source).find("ch1") != std::string::npos);
  assert(readInstance(secondTemp).value == fallback.value);
  assert(readInstance(firstTemp).quality == Quality::Stale);
  assert(founderDevices::readClimate(firstTemp.source).quality == Quality::Stale);
  assert(founderDevices::readClimate(secondTemp.source).quality == Quality::Valid);
  assert(founderDevices::readClimatePair(firstTemp.source, secondTemp.source, nowMs).quality == Quality::Stale);
  Wire.badCrc = true;
  advance(14000);
  assert(!signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).valid);
  Wire.badCrc = false;
  Wire.sht[0] = true;
  Wire.shtSerial[0] = 0x9ABCDEF0;
  advance(14000);
  assert(readInstance(firstTemp).quality == Quality::Missing);
  assert(readInstance(secondTemp).quality == Quality::Valid);
  assert(founderDevices::readClimatePair(firstTemp.source, secondTemp.source, nowMs).quality == Quality::Missing);
  assert(!strcmp(signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).source, secondTemp.source));
  assert(confirmReplacement(firstTemp.source, "1234ABCD", "9ABCDEF0", 1));
  assert(readInstance(firstTemp).quality == Quality::Missing);
  advance(14000);
  auto recovered = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  assert(recovered.valid && std::string(recovered.source).find("ch0") != std::string::npos);
  const auto fresh = readInstance(firstTemp);
  assert(fresh.quality == Quality::Valid && fresh.value == left.value &&
         fresh.sampledAtMs > stale.sampledAtMs);
  std::swap(Wire.shtTemperatureOffset[0], Wire.shtTemperatureOffset[1]);
  advance(3000);
  assert(readInstance(firstTemp).value == right.value);
  assert(readInstance(secondTemp).value == left.value);
  const auto selected = signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C);
  assert(selected.valid && !strcmp(selected.source, firstTemp.source) && selected.value == right.value);
  const auto healthyBefore = readInstance(secondTemp);
  Wire.timedOutMask = 1;  // All sensor transfers on mux channel zero fail.
  advance(15000);
  const auto failed = readInstance(firstTemp);
  const auto isolated = readInstance(secondTemp);
  assert(Wire.downstreamTimeouts > 0 && Wire.mask == 0);
  assert(failed.quality == Quality::Stale && failed.sampledAtMs == selected.updatedAtMs);
  assert(isolated.quality == Quality::Valid && isolated.sampledAtMs > healthyBefore.sampledAtMs);
  assert(!strcmp(signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).source, secondTemp.source));
  Wire.timedOutMask = 0;
  advance(15000);
  const auto repaired = readInstance(firstTemp);
  assert(repaired.quality == Quality::Valid && repaired.sampledAtMs > isolated.sampledAtMs);
  assert(!strcmp(signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).source, firstTemp.source));
  std::swap(Wire.shtTemperatureOffset[0], Wire.shtTemperatureOffset[1]);
  assert(Wire.mask == 0);
  const auto beforeScopeFailure = founderDevices::rootScanStatus();
  nowMs += 10000;
  founderDevices::loop();  // Start a new scan.
  assert(!signalRegistry_read(SIGNAL_CLIMATE_TEMPERATURE_C).valid);
  assert(readInstance(firstTemp).quality == Quality::Stale);
  Wire.shtRoot = true;
  founderDevices::loop();  // Stage a root ACK at the first address.
  {
    founderBus::Scope busyBus;
    assert(busyBus);
    founderDevices::loop();  // The second address cannot be isolated.
  }
  const auto scopeFailure = founderDevices::rootScanStatus();
  assert(scopeFailure.scopeFailures == beforeScopeFailure.scopeFailures + 1);
  assert(scopeFailure.completedAtMs == beforeScopeFailure.completedAtMs);
  Wire.shtRoot = false;
  advance(1000);
  assert(readInstance(firstTemp).quality == Quality::Valid);
  assert(readInstance(secondTemp).quality == Quality::Valid);
  nowMs += 10000;
  founderDevices::loop();  // Start a fresh scan with the previously committed inventory.
  const auto probes = Wire.rootProbes;
  Wire.shtRoot = true;
  Wire.rootTimeoutAddress = 0x45;
  founderDevices::loop();  // Stage a root ACK.
  founderDevices::loop();  // Abort on the next address's transport timeout.
  assert(Wire.rootProbes == probes + 2);
  const auto transportFailure = founderDevices::rootScanStatus();
  assert(transportFailure.transportFailures == scopeFailure.transportFailures + 1);
  assert(transportFailure.completedAtMs == scopeFailure.completedAtMs);
  Wire.shtRoot = false;
  Wire.rootTimeoutAddress = -1;
  const auto sampledBeforeTimeout = readInstance(firstTemp).sampledAtMs;
  advance(3000);
  assert(readInstance(firstTemp).quality == Quality::Valid);
  assert(readInstance(firstTemp).sampledAtMs > sampledBeforeTimeout);
  assert(readInstance(secondTemp).quality == Quality::Valid);
  advance(8000);
  assert(readInstance(firstTemp).quality == Quality::Valid);
  const auto recovery = founderDevices::rootScanStatus();
  assert(recovery.completed == transportFailure.completed + 1);
  assert(recovery.completedAtMs > transportFailure.completedAtMs);

  const founderDevices::SignalRef ahtTemp{"AHT20@ch4/0x38", SIGNAL_CLIMATE_TEMPERATURE_C};
  const founderDevices::SignalRef ahtHumidity{ahtTemp.source, SIGNAL_CLIMATE_HUMIDITY_PCT};
  Wire.aht = true;
  advance(4000);
  const auto goodAht = readInstance(ahtTemp);
  assert(goodAht.quality == Quality::Valid && goodAht.value == 25.0f);
  assert(readInstance(ahtHumidity).value == 50.0f);
  assert(Wire.ahtReads > 0 && Wire.ahtResets == 1);

  Wire.ahtStuckBusy = true;
  const unsigned readsBeforeBusy = Wire.shtReads;
  advance(3500);
  assert(Wire.ahtResets > 1 && Wire.shtReads > readsBeforeBusy && Wire.mask == 0);
  assert(readInstance(ahtTemp).sampledAtMs == goodAht.sampledAtMs);
  advance(10000);
  assert(readInstance(ahtTemp).quality == Quality::Stale);
  assert(readInstance(secondTemp).quality == Quality::Valid);

  Wire.ahtStuckBusy = false;
  Wire.ahtShortRead = true;
  advance(4000);
  assert(readInstance(ahtTemp).sampledAtMs == goodAht.sampledAtMs);
  assert(readInstance(secondTemp).quality == Quality::Valid);
  Wire.ahtShortRead = false;
  advance(4000);
  assert(readInstance(ahtTemp).quality == Quality::Valid);
  assert(readInstance(ahtTemp).sampledAtMs > goodAht.sampledAtMs);

  checkBosch();
  checkLtr390();
  checkClimatePriority();
  fdcCases::run();
  checkSoilPorts();
  std::cout << "Founder same-address sensors on separate channels, removal, CRC failure and "
               "root scan timeout recovery passed\n";
  std::cout << "Founder AHT20 reset, calibration, conversion, busy timeout and short-read recovery passed\n";
  std::cout << "Founder Bosch 280 identification, trim, warm-up, atomic samples and recovery passed\n";
  std::cout << "Founder SCD41 data-ready pacing and stop/restart on a failed poll passed\n";
  std::cout << "Founder VEML7700 register pacing, configuration readback and integration wait passed\n";
}
