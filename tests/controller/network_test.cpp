#include <Preferences.h>
#include <PubSubClient.h>
#include <esp_timer.h>
#include <driver/timer.h>
#include "boards/grova_core_s3.h"
#include "controller/timed_digital.h"
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <lwip/tcpip.h>
#include <algorithm>
#include <cassert>
#include <cerrno>
#include <fstream>
#include <iostream>

#include "controller/app.h"
#include "controller/output_test.h"
#include "controller/network.h"
#include "controller/mqtt_inputs.h"
#include "controller/mqtt_tls.h"
#include "controller/virtual_sensors.h"

static uint32_t uptime = 0;
static std::vector<uint32_t> serviceChecks;
void founderOutputTest::loop() { serviceChecks.push_back(uptime); }
static unsigned long fixtureEpoch = 1796731200;
unsigned long getEpochSeconds() { return fixtureEpoch; }
namespace founderNetwork {
// Mock only the TLS boundary. Certificate checks use the production TLS
// implementation against a separate broker.
struct BrokerTls::Session { int socket; };
BrokerTls::BrokerTls() = default;
BrokerTls::~BrokerTls() = default;
bool BrokerTls::validAuthority(const char* ca) { return !strcmp(ca, "fixture authority"); }
#ifdef GROVA_PAIRED_ACCESS
static bool trustBroker = false;
TlsResult BrokerTls::connect(int socket, const char* hostname, const char* ca, uint32_t epoch) {
  assert(socket == 1 && !strcmp(hostname, "broker.lan") && validAuthority(ca) && epoch == fixtureEpoch);
  if (!trustBroker) return TlsResult::Trust;
  session = std::make_unique<Session>();
  session->socket = socket;
  return TlsResult::Ok;
}
int BrokerTls::read(uint8_t* bytes, size_t count) {
  return lwip_recv(session->socket, bytes, count, MSG_DONTWAIT);
}
int BrokerTls::write(const uint8_t* bytes, size_t count) {
  return lwip_send(session->socket, bytes, count, MSG_DONTWAIT);
}
#else
TlsResult BrokerTls::connect(int, const char*, const char*, uint32_t) {
  uptime += 81;
  return TlsResult::Trust;
}
int BrokerTls::read(uint8_t*, size_t) { assert(false); return -1; }
int BrokerTls::write(const uint8_t*, size_t) { assert(false); return -1; }
#endif
}
static bool wifiConnected = true;
static bool snapshotReady = true;
static std::string snapshotBody = R"({"version":1,"items":[]})";
static uint32_t snapshotBuildDelayUs = 0;
static bool statusReady = true, statusCompact = false;
static std::string statusBody = R"({"status":"ok"})";
static uint32_t statusBuildDelayUs = 0;
static bool commandDetailReady = true, commandAccepted = false;
static const char* commandReceiptId = nullptr;
static std::vector<std::string> receivedCommands;
unsigned long millis() { return uptime; }
void delay(unsigned long duration) { uptime += uint32_t(duration); }
bool wifiOTA_isConnected() { return wifiConnected; }
bool wifiOTA_requiresSetup() { return false; }
bool wifiOTA_isTesting() { return false; }

namespace founderApp {
#ifdef GROVA_PAIRED_ACCESS
const char* deviceId() { return "grova-core-563412000000"; }
const char* bootSession() { return "0001020304050607"; }
static founderAccess::Role receivedRole = founderAccess::Role::None;

// Keep dispatch observable without driving equipment. check_paired_access.py
// covers the real dispatcher and application effects separately.
bool authorizedCommand(const String& body, String& response, bool remote, CommandReceipt* receipt,
                       uint32_t generation, founderAccess::Role role, bool& forbidden) {
  assert(remote && receipt && !generation);
  receivedRole = role;
  receivedCommands.emplace_back(body.c_str(), body.length());
  JsonDocument command;
  assert(!deserializeJson(command, body.c_str()) && command["boot_session_id"] == bootSession());
  forbidden = !founderAccess::mayCommand(role, command["cmd"].as<const char*>(), remote);
  if (forbidden) {
    response = R"({"error":"ACCESS_ROLE"})";
    return false;
  }
  const auto* id = command["cmd_id"].as<const char*>();
  assert(id && strlen(id) <= CommandIdMaxBytes);
  strcpy(receipt->id, id);
  receipt->hasId = true;
  return true;
}
#else
const char* deviceId() { return "grova-core-test"; }
#endif
String status(StatusView view, StatusBudget* budget) {
  assert(view == StatusView::Mqtt && budget && budget->maxBytes < testMqtt::bufferBytes);
  budget->compact = statusCompact;
  simulatedTimerOffsetUs += statusBuildDelayUs;
  return statusReady ? statusBody.c_str() : "";
}
bool command(const String& body, String& response, bool remote, CommandReceipt* receipt) {
  assert(remote && receipt);
  receivedCommands.emplace_back(body.c_str(), body.length());
  if (commandReceiptId) {
    assert(strlen(commandReceiptId) <= CommandIdMaxBytes);
    strcpy(receipt->id, commandReceiptId);
    receipt->hasId = true;
  }
  if (commandDetailReady) {
    response = R"({"ok":false,"message":"Test command","error":"FIXTURE","cmd_id":"local-only","network":{"user":"synthetic-local-detail"}})";
  }
  return commandAccepted;
}
}

namespace founderVirtualSensors {
bool telemetry(String& output) {
  simulatedTimerOffsetUs += snapshotBuildDelayUs;
  output = snapshotBody.c_str();
  return snapshotReady;
}
}

static JsonDocument networkStatus(bool includeBrokerDetails = true) {
  JsonDocument mqtt;
  founderNetwork::appendStatus(mqtt.to<JsonObject>(), includeBrokerDetails);
  return mqtt;
}

static void testConfigurationText(JsonDocument& config) {
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(founderNetwork::connected());
  const auto local = networkStatus();
  assert(local["host"] == config["host"] && local["port"] == config["port"] &&
         local["user"] == config["user"] && local["password"].isUnbound());
  const auto telemetry = networkStatus(false);
  for (const char* field : {"host", "port", "user", "password"}) {
    assert(telemetry[field].isUnbound());
  }
  assert(telemetry["connected"] == true && telemetry["configured"] == true);
  const auto stored = testNvs::data.at("founder-mqtt/config");
  const auto packets = testMqtt::published.size();
  JsonDocument fixture;
  assert(!deserializeJson(fixture, R"({"value":"before\u0000after"})"));
  for (const char* field : {"host", "user", "password"}) {
    JsonDocument invalid = config;
    invalid[field] = fixture["value"];
    assert(invalid[field].as<JsonString>().size() == 12);
    assert(!founderNetwork::configure(invalid.as<JsonObjectConst>()));
    invalid[field] = std::string(!strcmp(field, "user") ? 65 : 129, 'a');
    assert(!founderNetwork::configure(invalid.as<JsonObjectConst>()));
    invalid[field] = "line\nfeed";
    assert(!founderNetwork::configure(invalid.as<JsonObjectConst>()));
  }
  assert(testNvs::data.at("founder-mqtt/config") == stored);
  assert(founderNetwork::connected() && testMqtt::published.size() == packets);
  assert(networkStatus()["host"] == "broker" && networkStatus()["password"].isUnbound());
  testNvs::afterWrite = [&](const std::string& key) {
    if (key == "founder-mqtt/config") testNvs::data.at(key) = stored;
  };
  config["host"] = "replacement";
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  testNvs::afterWrite = {};
  assert(networkStatus()["settings_ok"] == false && networkStatus()["host"] == "broker");
  assert(founderNetwork::connected() && testMqtt::published.size() == packets);
  config["host"] = std::string(128, 'h');
  config["user"] = std::string(64, 'u');
  config["password"] = std::string(128, 'p');
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(networkStatus()["settings_ok"] == true);
  assert(networkStatus()["host"].as<JsonString>().size() == 128);
  assert(networkStatus()["user"].as<JsonString>().size() == 64);
  assert(networkStatus()["password"].isUnbound());
  assert(testMqtt::cleanDisconnects == 1);
  assert(testMqtt::published.back().payload == "offline" && testMqtt::published.back().retained);
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::willRetained && testMqtt::willPayload == "offline");
  const auto stops = testMqtt::transportStops;
  testMqtt::publishSucceeds = false;
  config["host"] = "replacement";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(!founderNetwork::connected() && testMqtt::cleanDisconnects == 1);
  assert(testMqtt::transportStops > stops && networkStatus()["host"] == "replacement");
  testMqtt::publishSucceeds = true;
  const auto beforeReconnect = testMqtt::published.size();
  founderNetwork::loop();
  assert(founderNetwork::connected());
  assert(std::any_of(testMqtt::published.begin() + beforeReconnect, testMqtt::published.end(),
                     [](const auto& packet) { return packet.payload == "online" && packet.retained; }));
  std::cout << "Founder MQTT settings validate full decoded strings before writes or disconnect\n";
}

static void testBrokerLookup(JsonDocument& config) {
  uptime = UINT32_MAX - 1000;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testDns::deferPost = testDns::deferLookup = true;
  founderNetwork::loop();
  assert(testDns::pending && testDns::queries == 0 && testMqtt::connectCalls == 0);
  assert(testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  assert(networkStatus()["broker_lookup_pending"] == true);
  testDns::runQueued();
  assert(testDns::host == "broker" && testDns::queries == 1);
  uptime += 31000;
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0 && testDns::queries == 1 && !testDns::pending);
  testDns::answer(nullptr);
  founderNetwork::loop();
  assert(networkStatus()["broker_lookup_pending"] == false);
  assert(networkStatus()["last_broker_lookup_ms"] == 31000);
  assert(networkStatus()["broker_lookup_failures"] == 1);
  assert(networkStatus()["last_connect_ms"].isUnbound());
  uptime += 29999;
  founderNetwork::loop();
  assert(!testDns::pending);
  ++uptime;
  founderNetwork::loop();
  assert(testDns::pending);

  config["host"] = "new-broker";
  config["port"] = 2883;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testDns::runQueued();
  assert(testDns::host == "broker");
  testDns::answer(&testDns::resolved);
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0);
  founderNetwork::loop();
  assert(testDns::pending);
  testDns::runQueued();
  assert(testDns::host == "new-broker");

  wifiConnected = false;
  founderNetwork::loop();
  assert(networkStatus()["broker_lookup_pending"] == false);
  testDns::answer(&testDns::resolved);
  wifiConnected = true;
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0);
  uptime += 30000;
  testDns::rejectPost = true;
  founderNetwork::loop();
  assert(!testDns::pending && testMqtt::connectCalls == 0);
  assert(networkStatus()["broker_lookup_failures"] == 2);
  testDns::rejectPost = false;
  uptime += 30000;
  founderNetwork::loop();
  assert(testDns::pending);
  testDns::runQueued();

  const ip_addr_t newAddress{0x0301a8c0};
  testDns::answer(&newAddress);
  testMqtt::onConnect = [] { uptime += 20; };
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::connectCalls == 1);
  assert(testMqtt::serverAddress == newAddress.address && testMqtt::serverPort == 2883);
  assert(networkStatus()["last_broker_lookup_ms"] == 0 && networkStatus()["max_broker_lookup_ms"] == 31000);
  assert(networkStatus()["last_connect_ms"] == 20);
  std::cout << "Founder MQTT asynchronous broker lookup, stale result rejection and retry passed\n";
}

static std::vector<byte> publishFrame(const std::string& payload, byte header = 0x30,
                                      const std::string& topic = "grova/v1/cubes/grova-core-test/command") {
  std::vector<byte> frame{header};
  size_t remaining = 2 + topic.size() + payload.size();
  do {
    const byte digit = remaining & 127;
    remaining >>= 7;
    frame.push_back(digit | (remaining ? 128 : 0));
  } while (remaining);
  frame.push_back(topic.size() >> 8);
  frame.push_back(topic.size());
  frame.insert(frame.end(), topic.begin(), topic.end());
  frame.insert(frame.end(), payload.begin(), payload.end());
  return frame;
}

static void testExternalInputs(JsonDocument& config) {
  struct Case { const char* signal; const char* unit; int low, high; };
  const Case cases[] = {{"climate.temperature_c", "C", -80, 150}, {"climate.humidity_pct", "%", 0, 100},
                        {"climate.pressure_hpa", "hPa", 100, 1300}, {"climate.co2_ppm", "ppm", 0, 1000000},
                        {"light.lux", "lx", 0, 200000}, {"light.uv_index", "index", 0, 100},
                        {"distance.mm", "mm", 0, 100000}};
  for (const auto& c : cases) {
    founderMqttInputs::Bank bank;
    JsonDocument bindings, packet;
    auto row = bindings.to<JsonArray>().add<JsonObject>();
    row["id"] = "check";
    row["signal"] = c.signal;
    assert(bank.parse(bindings.as<JsonVariantConst>()));
    packet["v"] = 1;
    packet["unit"] = c.unit;
    uint32_t epoch = 1000;
    const auto receive = [&](int value) {
      packet["epoch_s"] = ++epoch;
      packet["value"] = value;
      std::string wire;
      serializeJson(packet, wire);
      return bank.accept(0, wire.c_str(), wire.size(), epoch, 120);
    };
    assert(receive(c.low) && receive(c.high) && !receive(c.low - 1) && !receive(c.high + 1));
    packet["unit"] = "other";
    assert(!receive(c.low));
    JsonDocument reading;
    founderMqttInputs::appendReading(reading.to<JsonObject>(), bank.entries[0], 120);
    assert(reading["source"] == "mqtt/check" && reading["signal"] == c.signal && reading["unit"] == c.unit);
    assert(reading["value"] == c.high && reading["quality"] == "OK" && reading["sample_epoch_s"] == 1002);
    bank.expire(epoch, 9120);
    founderMqttInputs::appendReading(reading.to<JsonObject>(), bank.entries[0], 9120);
    assert(reading["quality"] == "STALE" && reading["value"].isNull());
  }
  JsonDocument full;
  auto slots = full.to<JsonArray>();
  const struct { const char* id; const char* signal; } assignments[] = {
    {"north", "climate.humidity_pct"}, {"south", "climate.humidity_pct"},
    {"east", "light.uv_index"}, {"west", "distance.mm"}
  };
  for (const auto& assignment : assignments) {
    auto row = slots.add<JsonObject>();
    row["id"] = assignment.id;
    row["signal"] = assignment.signal;
  }
  assert(founderNetwork::configureInputs(full.as<JsonVariantConst>()));
  auto& storedBindings = testNvs::data.at("founder-mqtt/inputs");
  const auto intact = storedBindings;
  testNvs::missKeyOnce = "founder-mqtt/inputs";
  founderNetwork::begin();
  assert(networkStatus()["inputs_ok"] == false && networkStatus()["settings_ok"] == false);
  assert(founderMqttInputs::bank().count == 0 && storedBindings == intact);
  founderNetwork::begin();
  assert(networkStatus()["inputs_ok"] == true && founderMqttInputs::bank().count == 4);
  assert(networkStatus()["inputs"][1]["id"] == "south" && storedBindings == intact);
  std::string document(storedBindings.begin(), storedBindings.end());
  JsonDocument envelope;
  assert(!deserializeJson(envelope, document) && envelope["v"] == 2);
  // "mouth" is still a valid binding ID. Structural validation alone accepts it.
  document[document.find("south")] = 'm';
  storedBindings.assign(document.begin(), document.end());
  founderNetwork::begin();
  assert(networkStatus()["inputs_ok"] == false && founderMqttInputs::bank().count == 0);
  const std::string legacy = R"({"v":1,"inputs":[{"id":"old","signal":"light.lux"}]})";
  storedBindings.assign(legacy.begin(), legacy.end());
  const auto beforeBoot = testNvs::data;
  founderNetwork::begin();
  assert(networkStatus()["inputs_ok"] == true && networkStatus()["inputs"][0]["id"] == "old");
  assert(testNvs::data == beforeBoot);
  assert(founderNetwork::configureInputs(full.as<JsonVariantConst>()));
  assert(storedBindings == intact);
  auto overflow = slots.add<JsonObject>();
  overflow["id"] = "center";
  overflow["signal"] = "light.lux";
  const auto savedInputs = testNvs::data;
  assert(!founderNetwork::configureInputs(full.as<JsonVariantConst>()));
  assert(testNvs::data == savedInputs);
  founderNetwork::begin();
  const auto restored = networkStatus();
  assert(restored["inputs"].size() == 4 && restored["inputs"][3]["id"] == "west");
  assert(restored["inputs"][2]["signal"] == "light.uv_index" && restored["inputs"][2]["unit"] == "index");
  assert(restored["inputs"][3]["signal"] == "distance.mm" && restored["inputs"][3]["unit"] == "mm");
  JsonDocument list;
  assert(!deserializeJson(list, R"([{"id":"room","signal":"climate.humidity_pct"}])"));
  assert(founderNetwork::configureInputs(list.as<JsonVariantConst>()));
  JsonDocument bindings = list, empty;
  empty.to<JsonArray>();
  assert(!founderNetwork::configureInputs(empty.as<JsonVariantConst>(), empty.as<JsonVariantConst>()));
  auto& inputs = founderMqttInputs::bank();
  assert(inputs.count == 1);
  const auto& entry = inputs.entries[0];
  assert(!strcmp(entry.source, "mqtt/room"));
  assert(!deserializeJson(list, R"([{"id":"room","signal":"climate.humidity_pct"},{"id":"room","signal":"light.lux"}])"));
  assert(!founderNetwork::configureInputs(list.as<JsonVariantConst>()) && inputs.count == 1);
  assert(!deserializeJson(list, "[]"));
  testNvs::failWrites = true;
  assert(!founderNetwork::configureInputs(list.as<JsonVariantConst>()) && inputs.count == 1);
  testNvs::failWrites = false;
  testNvs::failReadKey = "founder-mqtt/inputs";
  assert(!founderNetwork::configureInputs(list.as<JsonVariantConst>()) && inputs.count == 1);
  assert(networkStatus()["inputs_ok"] == false);
  testNvs::failReadKey.clear();
  assert(founderNetwork::configureInputs(bindings.as<JsonVariantConst>()));
  assert(networkStatus()["inputs_ok"] == true);
  founderNetwork::begin();
  assert(networkStatus()["inputs"][0]["id"] == "room");
  uptime = UINT32_MAX - 2000;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  founderNetwork::loop();
  const std::string topic = "grova/v1/cubes/grova-core-test/input/room";
  assert(!testMqtt::subscriptions.empty() && testMqtt::subscriptions.back() == topic);
  const auto send = [&](const std::string& payload, uint8_t header = 0x30, std::string destination = "") {
    const auto frame = publishFrame(payload, header, destination.empty() ? topic : destination);
    testMqtt::inbound.insert(testMqtt::inbound.end(), frame.begin(), frame.end());
    for (unsigned i = 0; i < 12 && !testMqtt::inbound.empty(); ++i) founderNetwork::loop();
    assert(testMqtt::inbound.empty());
  };
  const auto payload = [](uint32_t when, const char* value) {
    return std::string("{\"v\":1,\"unit\":\"%\",\"epoch_s\":") + std::to_string(when) + ",\"value\":" + value + "}";
  };
  auto body = payload(fixtureEpoch, "0");
  send(body, 0x31);
  send(body, 0x30, topic + "2");
  send(payload(fixtureEpoch + 1, "50"));
  send(payload(fixtureEpoch - 9, "50"));
  send(payload(fixtureEpoch, "101"));
  send(payload(fixtureEpoch, "false"));
  send(body + std::string(257, ' '));
  send(body.substr(0, body.size()-1) + ",\"v\":1}");
  assert(entry.quality == grovaSignal::Quality::Missing && networkStatus()["input_drops"] == 8);
  send(body);
  assert(entry.quality == grovaSignal::Quality::Valid && entry.value == 0 && inputs.sample(entry, uptime).ageMs == 1000);
  const auto stops = testMqtt::transportStops;
  assert(founderNetwork::configureInputs(bindings.as<JsonVariantConst>(), bindings.as<JsonVariantConst>()));
  assert(entry.quality == grovaSignal::Quality::Valid && testMqtt::transportStops == stops);
  send(payload(fixtureEpoch, "99"));
  assert(entry.value == 0 && networkStatus()["input_drops"] == 9);
  uptime += 8999;
  founderNetwork::loop();
  assert(inputs.sample(entry, uptime).quality == grovaSignal::Quality::Valid);
  ++uptime;
  founderNetwork::loop();
  assert(entry.quality == grovaSignal::Quality::Stale);
  ++fixtureEpoch;
  send(payload(fixtureEpoch, "45"));
  assert(entry.quality == grovaSignal::Quality::Valid);
  wifiConnected = false;
  founderNetwork::loop();
  assert(entry.quality == grovaSignal::Quality::Missing && !founderNetwork::connected() && receivedCommands.empty());
  assert(networkStatus(false)["inputs"].isUnbound());
  assert(founderNetwork::configureInputs(list.as<JsonVariantConst>()) && inputs.count == 0);
  testNvs::data["founder-mqtt/inputs"] = {'{'};
  founderNetwork::begin();
  assert(networkStatus()["inputs_ok"] == false && networkStatus()["settings_ok"] == false && inputs.count == 0);
  assert(founderNetwork::configureInputs(empty.as<JsonVariantConst>()));
  assert(networkStatus()["settings_ok"] == true);
}

static void testReceiveBudget(JsonDocument& config) {
  uptime = UINT32_MAX - 500;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  const auto incomplete = publishFrame("partial");
  testMqtt::inbound.push_back(incomplete[0]);
  founderNetwork::loop();
  uptime += 999;
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::transportStops == 0);
  assert(receivedCommands.empty());
  const auto lastBeforeTimeout = uptime;
  ++uptime;
  founderNetwork::loop();
  assert(uptime == lastBeforeTimeout + 1);
  assert(!founderNetwork::connected());
  assert(networkStatus()["receive_budget_disconnects"] == 1);

  uptime += 29000;
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::transportStops == 1);
  assert(networkStatus()["receive_budget_disconnects"] == 1);
  std::string complete = R"({"cmd":"unknown"})";
  complete.resize(1536, ' ');
  const auto frame = publishFrame(complete);
  testMqtt::inbound.insert(testMqtt::inbound.end(), frame.begin(), frame.begin() + 19);
  founderNetwork::loop();
  assert(receivedCommands.empty() && testMqtt::inbound.empty());
  testMqtt::inbound.insert(testMqtt::inbound.end(), frame.begin() + 19, frame.end());
  size_t available = testMqtt::inbound.size();
  while (available > 512) {
    founderNetwork::loop();
    assert(receivedCommands.empty() && available - testMqtt::inbound.size() == 512);
    available = testMqtt::inbound.size();
  }
  founderNetwork::loop();
  assert(receivedCommands.size() == 1 && receivedCommands.front() == complete);
  const std::string first = R"({"cmd":"unknown","cmd_id":"first"})";
  const std::string second = R"({"cmd":"unknown","cmd_id":"second"})";
  const auto firstFrame = publishFrame(first);
  const auto secondFrame = publishFrame(second);
  testMqtt::inbound.insert(testMqtt::inbound.end(), firstFrame.begin(), firstFrame.end());
  testMqtt::inbound.insert(testMqtt::inbound.end(), secondFrame.begin(), secondFrame.end());
  founderNetwork::loop();
  assert(receivedCommands.size() == 2 && receivedCommands.back() == first);
  assert(testMqtt::inbound.size() == secondFrame.size());
  founderNetwork::loop();
  assert(receivedCommands.size() == 3 && receivedCommands.back() == second);
  assert(networkStatus()["receive_frame_disconnects"] == 0);
  const auto unsupportedTopic = publishFrame(first, 0x30, std::string(129, 'a'));
  testMqtt::inbound.insert(testMqtt::inbound.end(), unsupportedTopic.begin(), unsupportedTopic.end());
  founderNetwork::loop();
  assert(!founderNetwork::connected() && receivedCommands.size() == 3);
  assert(networkStatus()["receive_frame_disconnects"] == 1);
  assert(networkStatus()["receive_budget_disconnects"] == 1);
  std::cout << "Founder MQTT fragmented receive, per-pass budget, deadline wrap and recovery passed\n";
}

static bool simulatedOutput = false;
void digitalWrite(int pin, int value) {
  assert(pin == founder::OUT12_1);
  simulatedOutput = value;
}

static void testStalledCutoff(JsonDocument& config) {
  assert(founderDigital::begin());
  uptime = UINT32_MAX - 100;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testDns::deferLookup = true;
  testTasks::defer = true;
  founderNetwork::loop();
  assert(testDns::queries == 1);
  const auto exercise = [](uint32_t passes, unsigned expectedCutoffs) {
    assert(founderDigital::pulse(0, 125));
    for (uint32_t tick = 1; tick <= passes; ++tick) {
      if (!++uptime) simulatedTimerOffsetUs += (int64_t(1) << 32) * 1000;
      const auto before = uptime;
      const auto sends = testSocket::attempts;
      founderNetwork::loop();
      assert(uptime == before && testSocket::attempts - sends <= 1);
      testTimer::fire();
      assert(simulatedOutput == (tick < 125));
      assert(founderDigital::on(0) == simulatedOutput);
    }
    const auto cutoff = founderDigital::cutoffTiming();
    assert(cutoff.deadlineCount == expectedCutoffs && cutoff.maxLagUs == 0);
  };
  // Let multiple telemetry periods pass without accumulating work.
  exercise(31000, 1);
  assert(testDns::queries == 1 && testTasks::starts == 0 && testMqtt::published.empty());
  testDns::answer(&testDns::resolved);
  founderNetwork::loop();
  assert(testTasks::pending);
  exercise(31000, 2);
  assert(testTasks::starts == 1 && testMqtt::published.empty());
  statusBody = "fresh-after-dial";
  testTasks::runPending();
  founderNetwork::loop();
  assert(testMqtt::published.size() == 2 && testMqtt::published.back().payload == statusBody);
  founderNetwork::loop();
  testMqtt::exerciseSocket = true;
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  uptime += 10000;
  founderNetwork::loop();
  const auto attempts = testSocket::attempts;
  exercise(1000, 3);
  assert(testSocket::attempts == attempts + 999 && !founderNetwork::connected());
  assert(networkStatus()["transport_write_failures"] == 1);
  assert(testSocket::sent.empty());
  std::cout << "Founder MQTT: DNS, worker and snapshot stalls with three simulated timer cutoffs passed\n";
}

static void testBrokerTcpDial(JsonDocument& config) {
  uptime = UINT32_MAX - 200;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testTasks::defer = true;
  founderNetwork::loop();
  assert(testTasks::pending && testTasks::starts == 1 && testMqtt::tcpConnectCalls == 0);
  assert(networkStatus()["tcp_connect_pending"] == true);
  founderNetwork::loop();
  assert(testTasks::starts == 1 && testMqtt::connectCalls == 0);
  testMqtt::onTcpConnect = [] { uptime += 750; };
  testMqtt::onConnect = [] {
    assert(!founderNetwork::connected());
    assert(networkStatus()["connected"] == false);
    assert(networkStatus()["tcp_connect_pending"] == false);
    assert(networkStatus()["broker_handshake_pending"] == true);
    assert(testMqtt::transport->available() == 0);
    testMqtt::inbound.push_back(0x20);
    assert(testMqtt::transport->available() == 0);
    uptime += 250;
    testMqtt::inbound.insert(testMqtt::inbound.end(), {2, 0, 0});
    assert(testMqtt::transport->available() == 4);
    for (const int expected : {0x20, 2, 0, 0}) {
      assert(testMqtt::transport->read() == expected);
    }
    assert(testMqtt::transport->available() == 0);
  };
  testTasks::runPending();
  assert(testTasks::deletes == 1 && testMqtt::connectCalls == 1);
  assert(!founderNetwork::connected() && testMqtt::published.empty());
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::connectCalls == 1 && testMqtt::tcpConnectCalls == 1);
  assert(networkStatus()["last_tcp_connect_ms"] == 750 && networkStatus()["last_connect_ms"] == 250);
  assert(networkStatus()["minimum_free_mqtt_connect_stack"] == fakeStackHighWaterMark);
  assert(networkStatus()["tcp_connect_failures"] == 0 && networkStatus()["tcp_connect_pending"] == false);
  testMqtt::onConnect = nullptr;

  config["port"] = 1884;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(testTasks::pending);
  config["port"] = 1885;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  const size_t afterDisable = testMqtt::published.size();
  testTasks::runPending();
  assert(testMqtt::tcpPort == 1884);
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::connectCalls == 2);
  assert(testMqtt::published.size() == afterDisable);
  founderNetwork::loop();
  assert(testTasks::pending);
  wifiConnected = false;
  founderNetwork::loop();
  testTasks::runPending();
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::connectCalls == 3);
  assert(testMqtt::published.size() == afterDisable);
  wifiConnected = true;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testTasks::reject = true;
  founderNetwork::loop();
  assert(!testTasks::pending && networkStatus()["tcp_connect_failures"] == 1);

  testTasks::reject = false;
  uptime += 30000;
  founderNetwork::loop();
  assert(testTasks::pending);
  testMqtt::tcpConnectSucceeds = false;
  testTasks::runPending();
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::connectCalls == 3);
  assert(networkStatus()["tcp_connect_failures"] == 2);
  uptime += 59999;
  founderNetwork::loop();
  assert(!testTasks::pending);
  ++uptime;
  founderNetwork::loop();
  assert(testTasks::pending);
  testMqtt::tcpConnectSucceeds = true;
  testTasks::runPending();
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::connectCalls == 4);
  assert(testMqtt::tcpPort == 1885 && networkStatus()["max_tcp_connect_ms"] == 750);
  std::cout << "Founder TCP and MQTT handshake off-loop, stale session discard and retry passed\n";
}

static void testBrokerRecords(JsonDocument& config) {
  const char* key = "founder-mqtt/config";
  for (bool secure : {false, true}) {
    config["host"] = "broker.lan";
    config["tls"] = secure;
    if (secure) config["tls_ca"] = "fixture authority";
    assert(founderNetwork::configure(config.as<JsonObjectConst>()));
    const auto checked = testNvs::data.at(key);
    assert(checked.front() == (secure ? 4 : 3));
    testNvs::missKeyOnce = key;
    founderNetwork::begin();
    assert(networkStatus()["settings_ok"] == false && networkStatus()["configured"] == false);
    assert(testNvs::data.at(key) == checked);
    founderNetwork::begin();
    assert(networkStatus()["settings_ok"] == true && networkStatus()["configured"] == true);
    for (size_t offset = 0; offset < checked.size(); ++offset) {
      auto bad = checked;
      bad[offset] ^= 1;
      testNvs::data[key] = bad;
      founderNetwork::begin();
      auto report = networkStatus();
      assert(report["settings_ok"] == false && report["configured"] == false);
      assert(testNvs::data.at(key) == bad);
      founderNetwork::loop();
      assert(!testMqtt::connectCalls);
    }
    auto legacy = checked;
    legacy.resize(legacy.size() - sizeof(uint32_t));
    testNvs::data[key] = legacy;
    founderNetwork::begin();
    assert(networkStatus()["settings_ok"] == false);
    legacy[0] = secure ? 2 : 1;
    testNvs::data[key] = legacy;
    founderNetwork::begin();
    auto status = networkStatus();
    assert(status["settings_ok"] == true && status["configured"] == true && status["tls"] == secure);
    assert(testNvs::data.at(key) == legacy);
    testNvs::failKey = key;
    assert(!founderNetwork::configure(config.as<JsonObjectConst>()) && testNvs::data.at(key) == legacy);
    testNvs::failKey.clear();
    assert(founderNetwork::configure(config.as<JsonObjectConst>()) && testNvs::data.at(key) == checked);
    std::cout << "MQTT settings: " << checked.size() << " individual byte corruptions blocked for "
              << (secure ? "TLS" : "plaintext") << " and legacy migration passed\n";
  }
}

static void testTlsConfig(JsonDocument& config) {
  config["tls"] = true;
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  config["tls_ca"] = "fixture authority";
  for (const char* invalidHost : {"127.0.0.1", "-broker.lan", "broker..lan", "broker.lan.", "mqtts://broker"}) {
    config["host"] = invalidHost;
    assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  }
  config["host"] = "broker.lan";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  const auto saved = testNvs::data.at("founder-mqtt/config");
  assert(networkStatus()["tls"] == true && networkStatus()["tls_ca"].isUnbound());
  assert(networkStatus(false)["tls"].isUnbound());
  config.remove("tls_ca");
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(saved == testNvs::data.at("founder-mqtt/config"));
  testNvs::afterWrite = [](const std::string& key) {
    if (key == "founder-mqtt/config") testNvs::data.at(key).pop_back();
  };
  config["host"] = "";
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  testNvs::afterWrite = {};
  assert(networkStatus()["settings_ok"] == false && networkStatus()["host"] == "broker.lan");
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(networkStatus()["settings_ok"] == true);
  assert(networkStatus()["tls"] == true && networkStatus()["configured"] == false);
  config["host"] = "broker.lan";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  config.remove("tls");
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));  // Legacy form cannot downgrade TLS.
  config["tls"] = true;
  config["tls_ca"] = "not a CA";
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(saved == testNvs::data.at("founder-mqtt/config"));
  fixtureEpoch = 0;
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0 && networkStatus()["tls_clock_ready"] == false);
  assert(testDns::queries == 0 && networkStatus()["retry_remaining_ms"].isUnbound());
  fixtureEpoch = 1796731200;
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0 && networkStatus()["tls_failures"] == 1);
  assert(networkStatus()["tls_last_error"] == "CERTIFICATE_TRUST");
  assert(networkStatus()["last_tls_handshake_ms"] == 81 && networkStatus()["max_tls_handshake_ms"] == 81);
  assert(networkStatus()["last_connect_ms"].isUnbound());
  config["tls"] = false;
  config.remove("tls_ca");
  testNvs::failWrites = true;
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(networkStatus()["tls"] == true);
  testNvs::failWrites = false;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(networkStatus()["tls"] == false);
  testNvs::data["founder-mqtt/config"] = saved;
  founderNetwork::begin();
  assert(networkStatus()["tls"] == true && networkStatus()["settings_ok"] == true);
  testNvs::data["founder-mqtt/config"].pop_back();
  founderNetwork::begin();
  assert(networkStatus()["settings_ok"] == false && networkStatus()["configured"] == false);
  founderNetwork::loop();
  assert(testMqtt::connectCalls == 0);
}

static void testReconnectBackoff(JsonDocument& config) {
  uptime = UINT32_MAX - 15000;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testMqtt::connectSucceeds = false;
  founderNetwork::loop();
  auto waitForAttempt = [](uint32_t delay) {
    const auto before = testMqtt::connectCalls;
    uptime += delay - 1;
    founderNetwork::loop();
    assert(testMqtt::connectCalls == before);
    ++uptime;
    founderNetwork::loop();
    assert(testMqtt::connectCalls == before + 1);
  };
  for (uint32_t delay : {30000, 60000, 120000, 240000, 300000}) {
    assert(networkStatus()["retry_remaining_ms"] == delay);
    assert(networkStatus(false)["retry_remaining_ms"].isUnbound());
    waitForAttempt(delay);
  }
  assert(testMqtt::published.empty());
  testMqtt::connectSucceeds = true;
  testMqtt::subscribeSucceeds = false;
  waitForAttempt(300000);
  assert(!founderNetwork::connected());
  testMqtt::subscribeSucceeds = true;
  statusBody = R"({"sequence":42})";
  snapshotBody = R"({"sample":99})";
  waitForAttempt(300000);
  assert(founderNetwork::connected());
  assert(networkStatus()["retry_remaining_ms"].isUnbound());
  founderNetwork::loop();
  founderNetwork::loop();
  const auto& packets = testMqtt::published;
  assert(packets.size() == 3 && packets[0].payload == "online" && packets[0].retained);
  assert(packets[1].payload == statusBody && !packets[1].retained);
  assert(packets[2].payload == snapshotBody && !packets[2].retained);

  testMqtt::connected = false;
  testMqtt::connectSucceeds = false;
  waitForAttempt(30000);
  waitForAttempt(30000);  // First failure after a fully established session.
  config["host"] = "replacement";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  const auto before = testMqtt::connectCalls;
  founderNetwork::loop();
  assert(testMqtt::connectCalls == before + 1);
  waitForAttempt(30000);
}

static void testWriteBudget(JsonDocument& config) {
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(founderNetwork::connected());
  const uint8_t packet[] = {'a', 'b', 'c', 'd'};
  testSocket::onSend = [](size_t remaining) {
    if (testSocket::attempts == 1) {
      errno = EAGAIN;
      return -1;
    }
    return remaining == 4 ? 2 : int(remaining);
  };
  assert(testMqtt::transport->write(packet, sizeof(packet)) == sizeof(packet));
  assert(testSocket::sent == "abcd" && testSocket::attempts == 3 && uptime == 1);
  assert(networkStatus()["transport_write_failures"] == 0 && testMqtt::transportStops == 0);

  uptime = UINT32_MAX - 50;
  testSocket::onSend = [](size_t remaining) {
    if (remaining == 4) {
      uptime += 40;
      return 2;
    }
    errno = EAGAIN;
    return -1;
  };
  const uint32_t started = uptime;
  assert(testMqtt::transport->write(packet, sizeof(packet)) == 2);
  assert(uptime - started == 100 && testSocket::sent == "abcdab");
  assert(!founderNetwork::connected() && testMqtt::transportStops == 1);
  assert(networkStatus()["transport_write_failures"] == 1);
  assert(testMqtt::transport->write(packet, sizeof(packet)) == 0);
  assert(networkStatus()["transport_write_failures"] == 1);

  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(founderNetwork::connected());
  testSocket::onSend = [](size_t) { errno = ECONNRESET; return -1; };
  const uint32_t failedAt = uptime;
  assert(testMqtt::transport->write(uint8_t('e')) == 0);
  assert(uptime == failedAt && !founderNetwork::connected());
  assert(networkStatus()["transport_write_failures"] == 2);
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testSocket::onSend = nullptr;
  founderNetwork::loop();
  assert(founderNetwork::connected());
  uptime = UINT32_MAX - 50;
  testSocket::onSend = [](size_t length) {
    if (length == 1) {
      uptime += 75;
      return 1;
    }
    errno = EAGAIN;
    return -1;
  };
  testMqtt::onService = [] {
    const uint8_t two[] = {1, 2};
    assert(testMqtt::transport->write(uint8_t(1)) == 1);
    assert(testMqtt::transport->write(two, sizeof(two)) == 0);
  };
  // Out-of-pass writes (including handshake work) must not call a
  // main-loop driver. Then exercise every retry across clock rollover.
  assert(serviceChecks.empty());
  const uint32_t passStarted = uptime;
  founderNetwork::loop();
  for (unsigned tick = 75; tick <= 100; ++tick) {
    assert(std::find(serviceChecks.begin(), serviceChecks.end(), uint32_t(passStarted + tick)) != serviceChecks.end());
  }
  assert(uptime - passStarted == 100 && !founderNetwork::connected());
  assert(networkStatus()["transport_write_failures"] == 3);
  testMqtt::onService = nullptr;
  // The subscription consumes 75 ms. The retained online message gets the remaining 25 ms.
  testSocket::onSend = nullptr;
  uptime = UINT32_MAX - 40;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testMqtt::exerciseSubscribeSocket = testMqtt::exerciseSocket = true;
  testSocket::onSend = [](size_t length) {
    if (length == 1) { uptime += 75; return 1; }
    errno = EAGAIN;
    return -1;
  };
  const uint32_t setupStarted = uptime;
  founderNetwork::loop();
  assert(uptime - setupStarted == 100 && !founderNetwork::connected());
  assert(networkStatus()["transport_write_failures"] == 4 && networkStatus()["session_setup_failures"] == 1);
  testSocket::onSend = nullptr;
  testMqtt::exerciseSubscribeSocket = testMqtt::exerciseSocket = false;
  uptime += 30000;
  founderNetwork::loop();
  assert(founderNetwork::connected());
  // Reconfiguration shares the retry allowance between retained offline and DISCONNECT.
  testMqtt::exerciseSocket = true;
  uptime = UINT32_MAX - 40;
  testSocket::onSend = [](size_t length) {
    if (length == strlen("offline")) { uptime += 75; return int(length); }
    errno = EAGAIN;
    return -1;
  };
  const auto changeStarted = uptime;
  const auto disconnects = testMqtt::disconnectCalls;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(uptime - changeStarted == 100 && !founderNetwork::connected());
  assert(testMqtt::disconnectCalls == disconnects + 1 && networkStatus()["transport_write_failures"] == 5);
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(testMqtt::disconnectCalls == disconnects + 1);
  std::cout << "Founder MQTT socket writes: partial writes, backpressure budget and recovery passed\n";
}

static void testVirtualTelemetry(JsonDocument& config) {
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::loop();
  assert(founderNetwork::connected());
  auto report = networkStatus();
  assert(report["virtual_telemetry_timing"].isUnbound());
  assert(report["telemetry_published_count"] == 1);
  assert(report["virtual_telemetry_published_count"] == 0);
  snapshotBuildDelayUs = 100;
  testMqtt::onPublish = [](const char* topic) {
    if (!strcmp(topic, "grova/v1/cubes/grova-core-test/virtual-signals")) simulatedTimerOffsetUs += 50;
  };
  founderNetwork::loop();
  report = networkStatus();
  assert(report["virtual_telemetry_published_count"] == 1);
  assert(report["virtual_telemetry_timing"]["last_build_us"] == 100);
  assert(report["virtual_telemetry_timing"]["last_send_us"] == 50);
  assert(report["virtual_telemetry_timing"]["last_bytes"] == snapshotBody.size());
  const auto initialPackets = testMqtt::published.size();

  uptime += 10000;
  founderNetwork::loop();
  snapshotReady = false;
  founderNetwork::loop();
  report = networkStatus();
  assert(report["virtual_telemetry_timing"]["build_failures"] == 1);
  assert(report["virtual_telemetry_timing"]["last_send_us"].isUnbound());
  assert(report["virtual_telemetry_timing"]["max_send_us"] == 50);
  assert(testMqtt::published.size() == initialPackets + 1);

  uptime += 10000;
  founderNetwork::loop();
  snapshotReady = true;
  const auto regularBody = snapshotBody;
  snapshotBody.resize(testMqtt::bufferBytes, ' ');
  founderNetwork::loop();
  assert(networkStatus()["virtual_telemetry_timing"]["oversize_skips"] == 1);
  assert(testMqtt::published.size() == initialPackets + 2);

  uptime += 10000;
  founderNetwork::loop();
  snapshotBody = regularBody;
  testMqtt::publishSucceeds = false;
  founderNetwork::loop();
  testMqtt::publishSucceeds = true;
  report = networkStatus();
  assert(report["virtual_telemetry_timing"]["publish_failures"] == 1);
  assert(report["telemetry_published_count"] == 4);
  assert(report["virtual_telemetry_published_count"] == 1);
  assert(report["virtual_telemetry_timing"]["last_send_us"] == 50);
  assert(report["telemetry_build_failures"] == 0 && report["telemetry_oversize_skips"] == 0 &&
         report["telemetry_publish_failures"] == 0);
  assert(testMqtt::published.size() == initialPackets + 3 && founderNetwork::connected());
  uptime += 10000;
  statusCompact = true;
  founderNetwork::loop();
  founderNetwork::loop();
  report = networkStatus();
  assert(report["telemetry_compact_published_count"] == 1);
  assert(report["telemetry_published_count"] == 5);
  assert(report["virtual_telemetry_published_count"] == 2);
  assert(testMqtt::published.size() == initialPackets + 5);
  assert(testMqtt::published.back().topic == "grova/v1/cubes/grova-core-test/virtual-signals" &&
         testMqtt::published.back().payload == snapshotBody && !testMqtt::published.back().retained);
  std::cout << "Founder virtual MQTT metrics report independent timing and failures\n";
}

#ifdef GROVA_PAIRED_ACCESS
static void testPairedNetwork(JsonDocument& config, const char* operatorKey, const char* adminKey,
                              const std::string& directory) {
  using founderAccess::Role;
  assert(founderAccess::begin(founderApp::deviceId()));
  assert(founderAccess::pairMqtt(4, Role::Operator, operatorKey));
  assert(founderAccess::pairMqtt(8, Role::Administrator, adminKey));

  // Inherit a v1 plaintext broker and a valid external input binding.
  auto& broker = testNvs::data["founder-mqtt/config"];
  broker = {1, 0, 0, 0, 0x5b, 0x07};  // version 1, port 1883
  broker.resize(332);
  memcpy(broker.data() + 6, "broker.lan", 10);
  const std::string inputs = R"({"v":1,"inputs":[{"id":"room","signal":"light.lux"}]})";
  testNvs::data["founder-mqtt/inputs"].assign(inputs.begin(), inputs.end());
  const auto saved = testNvs::data;
  founderNetwork::begin();
  assert(networkStatus()["settings_ok"] == true && networkStatus()["host"] == "broker.lan");
  assert(networkStatus()["tls"] == false && founderMqttInputs::bank().count == 1);
  uptime += 30000;
  founderNetwork::loop();
  assert(!testDns::queries && !testMqtt::tcpConnectCalls && !testMqtt::connectCalls);
  JsonDocument bindings;
  assert(!deserializeJson(bindings, inputs));
  assert(!founderNetwork::configureInputs(bindings["inputs"]));
  config["host"] = "broker.lan";
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  config["tls"] = false;
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  config["tls"] = true;
  config["port"] = 8883;
  config["tls_ca"] = "unknown";
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()) && testNvs::data == saved);
  config["tls_ca"] = "fixture authority";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  founderNetwork::begin();
  assert(networkStatus()["tls"] == true && networkStatus()["settings_ok"] == true);
  fixtureEpoch = 0;
  founderNetwork::loop();
  assert(!testDns::queries && !testMqtt::tcpConnectCalls);
  fixtureEpoch = 1796731200;
  founderNetwork::loop();
  assert(networkStatus()["tls_last_error"] == "CERTIFICATE_TRUST" && !testMqtt::connectCalls);
  founderNetwork::trustBroker = true;
  testMqtt::exerciseSocket = testMqtt::exerciseSubscribeSocket = true;
  uptime += 30000;
  founderNetwork::loop();
  founderNetwork::loop();  // Finish the initial telemetry and virtual signal publications.
  const auto base = std::string("grova/v1/cubes/") + founderApp::deviceId();
  const auto topic = base + "/command";
  assert(founderNetwork::connected() && testMqtt::serverPort == 8883);
  assert(testMqtt::subscriptions == std::vector<std::string>{topic});
  const auto current = testNvs::data;
  config["tls"] = false;
  config.remove("tls_ca");
  assert(!founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(testNvs::data == current && founderNetwork::connected());

  const auto load = [&](const char* name) {
    std::ifstream input(directory + "/" + name, std::ios::binary);
    assert(input);
    return std::string(std::istreambuf_iterator<char>(input), {});
  };
  const auto deliver = [](const std::string& destination, const std::string& payload, byte header = 0x30) {
    auto& socket = testSocket::input[1];
    assert(socket.empty());
    const auto frame = publishFrame(payload, header, destination);
    socket.assign(frame.begin(), frame.end());
    testSocket::sent.clear();
    for (unsigned pass = 0; pass < 10 && !socket.empty(); ++pass) founderNetwork::loop();
    assert(socket.empty() && founderNetwork::connected());
  };
  const auto& packets = testMqtt::published;
  const auto drop = [&](const std::string& destination, const std::string& payload, byte header = 0x30) {
    const auto before = packets.size(), commands = receivedCommands.size();
    deliver(destination, payload, header);
    assert(packets.size() == before && receivedCommands.size() == commands && testSocket::sent.empty());
  };
  const auto dispatch = [&](const std::string& frame, Role role, const char* expectedId) {
    const auto before = packets.size(), commands = receivedCommands.size();
    founderApp::receivedRole = Role::None;
    deliver(topic, frame);
    assert(founderApp::receivedRole == role && receivedCommands.size() == commands + 1);
    assert(receivedCommands.back() == frame.substr(frame.find('\n', 129) + 1));
    assert(packets.size() == before + 1 && packets.back().topic == base + "/ack" && !packets.back().retained);
    assert(testSocket::sent == packets.back().payload);
    JsonDocument ack;
    assert(!deserializeJson(ack, testSocket::sent));
    if (expectedId) assert(ack["ok"] == true && ack["cmd_id"] == expectedId);
    else assert(ack["ok"] == false && ack["error"] == "ACCESS_ROLE" && ack["cmd_id"].isUnbound());
  };

  drop(base + "/input/room", R"({"v":1,"value":14,"unit":"lx","epoch_s":1796731200})");
  assert(networkStatus()["input_drops"] == 1 && !founderMqttInputs::bank().entries[0].epoch);
  const auto stop = load("stop"), denied = load("denied");
  assert(stop.size() == 4096);
  drop(topic, stop.substr(stop.find('\n', 129) + 1));  // Unsigned body.
  drop(topic, stop, 0x31);  // Retained delivery.
  drop(base + "/ack", stop);
  drop(topic, load("old-boot"));
  drop(topic, load("other-key"));
  assert(networkStatus()["command_frame_drops"] == 5);
  dispatch(stop, Role::Operator, "stop");
  drop(topic, stop);
  dispatch(denied, Role::Operator, nullptr);
  drop(topic, denied);  // A role denial also consumes the authenticated counter.
  dispatch(load("targets"), Role::Administrator, "targets");
  assert(testNvs::data == current && founderAccess::revoke(8));
  drop(topic, load("revoked"));
  assert(networkStatus()["command_frame_drops"] == 8);
  bindings["inputs"].to<JsonArray>();
  assert(founderNetwork::configureInputs(bindings["inputs"]));
  assert(!founderNetwork::connected() && !founderMqttInputs::bank().count);
  std::cout << "Paired MQTT TLS gating, disabled inputs, signed delivery, roles, replay and revocation passed\n";
}
#endif

int main(int argc, char** argv) {
  const std::string scenario = argc > 1 ? argv[1] : "";
  if (scenario == "corrupt") {
    testNvs::data["founder-mqtt/config"] = {1};
  } else if (scenario == "unavailable") {
    testNvs::failBegin = "founder-mqtt";
  }
  founderNetwork::begin();
  const auto status = [] { return networkStatus(); };
  assert(status()["settings_ok"].is<bool>());
  assert(status()["settings_ok"].as<bool>() == (scenario != "corrupt" && scenario != "unavailable"));
  assert(status()["configured"] == false);
  assert(status()["last_connect_ms"].isUnbound() && status()["max_connect_ms"].isUnbound());
  assert(status()["last_service_us"].isUnbound() && status()["max_service_us"].isUnbound());
  assert(status()["telemetry_timing"].isUnbound());
  assert(testMqtt::transportTimeoutSeconds == 1);
  assert(testMqtt::protocolTimeoutSeconds == 1);
  founderNetwork::loop();
  assert(testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  assert(testMqtt::published.empty());
  JsonDocument config;
  config["host"] = "broker";
  config["port"] = 1883;
  config["user"] = "";
  config["password"] = "";
#ifdef GROVA_PAIRED_ACCESS
  assert(scenario == "paired" && argc == 5);
  testPairedNetwork(config, argv[2], argv[3], argv[4]);
  return 0;
#endif
  if (scenario == "stalled-cutoff") {
    testStalledCutoff(config);
    return 0;
  }
  if (scenario == "broker-records") {
    testBrokerRecords(config);
    return 0;
  }
  if (scenario == "snapshot-backpressure" || scenario == "snapshot-wifi-loss" ||
      scenario == "snapshot-broker-change") {
    assert(founderNetwork::configure(config.as<JsonObjectConst>()));
    founderNetwork::loop();
    founderNetwork::loop();
    statusBody = std::string(5760, 'a') + std::string(15740, 'b');
    testMqtt::exerciseSocket = true;
    testSocket::onSend = [](size_t) { return 5760; };
    uptime += 10000;
    founderNetwork::loop();
    assert(testSocket::sent.size() == 5760);
    testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    uptime += 150;
    founderNetwork::loop();
    assert(founderNetwork::connected() && status()["telemetry_published_count"] == 1);
    if (scenario != "snapshot-backpressure") {
      if (scenario == "snapshot-wifi-loss") {
        wifiConnected = false;
        founderNetwork::loop();
        wifiConnected = true;
      } else {
        config["port"] = 1884;
        assert(founderNetwork::configure(config.as<JsonObjectConst>()));
      }
      assert(!founderNetwork::connected());
      assert(status()["telemetry_publish_failures"] == 1);
      assert(status()["telemetry_published_count"] == 1);
      assert(testSocket::sent == statusBody.substr(0, 5760));
      testSocket::sent.clear();
      testSocket::onSend = nullptr;
      statusBody = R"({"status":"after-reconnect"})";
      uptime += 31000;
      founderNetwork::loop();
      assert(founderNetwork::connected() && status()["session_count"] == 2);
      assert(testSocket::sent == "online" + statusBody);
      assert(status()["telemetry_published_count"] == 2);
      return 0;
    }
    testSocket::onSend = nullptr;
    founderNetwork::loop();
    assert(testSocket::sent == statusBody && status()["telemetry_published_count"] == 2);
    founderNetwork::loop();
    testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
    uptime += 10000;
    founderNetwork::loop();
    uptime += 1001;
    founderNetwork::loop();
    assert(!founderNetwork::connected() && status()["transport_write_failures"] == 1);
    return 0;
  }
  if (scenario == "reconnect-backoff") {
    testReconnectBackoff(config);
    return 0;
  }
  if (scenario == "tls-config") {
    testTlsConfig(config);
    return 0;
  }
  if (scenario == "external-inputs") {
    testExternalInputs(config);
    return 0;
  }
  if (scenario == "configuration-text") {
    testConfigurationText(config);
    return 0;
  }
  if (scenario == "virtual-telemetry") {
    testVirtualTelemetry(config);
    return 0;
  }
  if (scenario == "dns" || scenario == "tcp-dial" || scenario == "receive-budget" || scenario == "write-budget") {
    if (scenario == "dns") testBrokerLookup(config);
    else if (scenario == "tcp-dial") testBrokerTcpDial(config);
    else if (scenario == "receive-budget") testReceiveBudget(config);
    else testWriteBudget(config);
    return 0;
  }
  if (!scenario.empty()) {
    const bool recovered = scenario == "corrupt";
    assert(founderNetwork::configure(config.as<JsonObjectConst>()) == recovered);
    assert(status()["settings_ok"] == recovered);
    assert(status()["configured"] == recovered);
    return 0;
  }
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  simulatedTimerOffsetUs = UINT32_MAX - 20;
  testMqtt::onService = [] { simulatedTimerOffsetUs += 52; };
  founderNetwork::loop();
  assert(status()["last_service_us"] == 52 && status()["max_service_us"] == 52);
  testMqtt::onService = nullptr;
  assert(testMqtt::bufferBytes == 32768);
  const auto& packets = testMqtt::published;
  assert(packets.size() == 2);
  founderNetwork::loop();
  assert(packets.size() == 3);
  assert(packets[0].topic == "grova/v1/cubes/grova-core-test/availability" && packets[0].retained);
  assert(testMqtt::willTopic == packets[0].topic && testMqtt::willPayload == "offline");
  assert(testMqtt::willQos == 1 && testMqtt::willRetained && testMqtt::subscriptionQos == 0);
  assert(packets[1].topic == "grova/v1/cubes/grova-core-test/telemetry" && !packets[1].retained);
  assert(packets[2].topic == "grova/v1/cubes/grova-core-test/virtual-signals" && !packets[2].retained);
  assert(packets[2].payload == R"({"version":1,"items":[]})");
  uptime = 9999;
  founderNetwork::loop();
  assert(status()["last_service_us"] == 0 && status()["max_service_us"] == 52);
  assert(packets.size() == 3);
  uptime = 10000;
  snapshotReady = false;
  founderNetwork::loop();
  assert(packets.size() == 4 && packets.back().topic == packets[1].topic);
  founderNetwork::loop();
  assert(packets.size() == 4);
  uptime = 20000;
  const auto beforeWifiLoss = testMqtt::transportStops;
  snapshotReady = true;
  wifiConnected = false;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && packets.size() == 4);
  assert(testMqtt::transportStops == beforeWifiLoss + 1);
  wifiConnected = true;
  uptime = 30000;
  founderNetwork::loop();
  assert(packets.size() == 6 && packets.back().topic == packets[1].topic);
  founderNetwork::loop();
  assert(packets.size() == 7 && packets.back().topic == packets[2].topic);

  config["host"] = "";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  assert(!founderNetwork::connected());
  assert(testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  const size_t packetsAfterDisable = packets.size();

  config["host"] = "broker";
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testMqtt::denyBufferGrowth = true;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::bufferBytes == MQTT_MAX_PACKET_SIZE);
  assert(packets.size() == packetsAfterDisable);
  testMqtt::denyBufferGrowth = false;
  uptime = 59999;
  founderNetwork::loop();
  assert(!founderNetwork::connected());
  uptime = 60000;
  testMqtt::onConnect = [] { uptime += 17; };
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::bufferBytes == 32768);
  assert(status()["last_connect_ms"] == 17 && status()["max_connect_ms"] == 17);

  wifiConnected = false;
  founderNetwork::loop();
  wifiConnected = true;
  uptime = 90000;
  testMqtt::connectSucceeds = false;
  testMqtt::onConnect = [] { uptime += 125; };
  founderNetwork::loop();
  assert(!founderNetwork::connected());
  assert(status()["last_connect_ms"] == 125 && status()["max_connect_ms"] == 125);
  assert(status()["last_service_us"] == 0 && status()["max_service_us"] == 52);

  uptime = 120125;
  testMqtt::connectSucceeds = true;
  testMqtt::onConnect = [] { uptime += 25; };
  testMqtt::onService = [] { simulatedTimerOffsetUs += 75; };
  founderNetwork::loop();
  testMqtt::onService = nullptr;
  assert(founderNetwork::connected());
  assert(status()["last_connect_ms"] == 25 && status()["max_connect_ms"] == 125);
  assert(status()["last_service_us"] == 75 && status()["max_service_us"] == 75);
  founderNetwork::loop();
  const auto afterReconnect = packets.size();
  statusReady = false;
  uptime += 10000;
  founderNetwork::loop();
  assert(packets.size() == afterReconnect);
  founderNetwork::loop();
  assert(packets.size() == afterReconnect + 1 && packets.back().topic == packets[2].topic);
  assert(status()["telemetry_build_failures"] == 1);
  statusReady = true;
  uptime += 10000;
  founderNetwork::loop();
  assert(packets.size() == afterReconnect + 2 && packets.back().topic == packets[1].topic);
  founderNetwork::loop();
  assert(packets.size() == afterReconnect + 3 && packets[afterReconnect + 1].topic == packets[1].topic);

  wifiConnected = false;
  founderNetwork::loop();
  wifiConnected = true;
  const auto beforeSetupFailures = packets.size();
  const auto stopsBeforeSetup = testMqtt::transportStops;
  const auto beforeSessionCount = status()["session_count"].as<uint32_t>();
  assert(beforeSessionCount > 0);
  testMqtt::onConnect = nullptr;
  testMqtt::onService = [] { assert(false); };
  testMqtt::subscribeSucceeds = false;
  uptime = 150125;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 1);
  assert(status()["session_setup_failures"] == 1 && status()["session_count"] == beforeSessionCount &&
         packets.size() == beforeSetupFailures);
  testMqtt::subscribeSucceeds = true;
  testMqtt::publishSucceeds = false;
  uptime = 180124;
  founderNetwork::loop();
  assert(testMqtt::transportStops == stopsBeforeSetup + 1 && packets.size() == beforeSetupFailures);
  uptime = 180125;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 2);
  assert(status()["session_setup_failures"] == 2 && status()["session_count"] == beforeSessionCount &&
         packets.size() == beforeSetupFailures);
  testMqtt::publishSucceeds = true;
  testMqtt::onService = nullptr;
  uptime = 240125;
  founderNetwork::loop();
  assert(founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 2);
  assert(packets.size() == beforeSetupFailures + 2);
  founderNetwork::loop();
  assert(status()["session_setup_failures"] == 2 && status()["session_count"] == beforeSessionCount + 1 &&
         packets.size() == beforeSetupFailures + 3);

  const auto deliver = [](const std::string& payload, int header = 0x30,
                          const char* receiptId = "fixture",
                          const char* destination = "grova/v1/cubes/grova-core-test/command") {
    assert(testMqtt::onMessage);
    commandReceiptId = receiptId;
    if (header < 0) {
      testMqtt::onService = [] {
        char topic[] = "grova/v1/cubes/grova-core-test/command";
        testMqtt::onMessage(topic, nullptr, 0);
      };
      founderNetwork::loop();
      testMqtt::onService = nullptr;
    } else {
      const auto frame = publishFrame(payload, byte(header), destination);
      testMqtt::inbound.insert(testMqtt::inbound.end(), frame.begin(), frame.end());
      for (size_t i = 0; i < 10 && !testMqtt::inbound.empty(); ++i) founderNetwork::loop();
      assert(testMqtt::inbound.empty());
    }
    commandReceiptId = nullptr;
  };
  const std::string command = R"({"cmd":"unknown","cmd_id":"fixture"})";
  const auto beforeCommands = packets.size();
  deliver(command, 0x31);
  deliver(command, -1);
  assert(receivedCommands.empty() && packets.size() == beforeCommands);
  assert(status()["command_frame_drops"] == 2);
  deliver(command, 0x30, "fixture", "grova/v1/cubes/grova-core-other/command");
  deliver(command, 0x30, "fixture", "grova/v1/cubes/grova-core-test/ack");
  assert(receivedCommands.empty() && packets.size() == beforeCommands);
  testString::appendLimit = command.size() - 1;
  deliver(command);
  testString::appendLimit = testString::NoLimit;
  deliver(command + std::string(1, '\0') + " ");
  auto limit = command;
  limit.resize(4096, ' ');
  deliver(limit + " ");
  assert(receivedCommands.empty() && packets.size() == beforeCommands);
  deliver(limit);
  assert(receivedCommands.size() == 1 && receivedCommands[0] == limit);
  assert(status()["command_frame_drops"] == 4);
  assert(packets.size() == beforeCommands + 1 && !packets.back().retained);
  assert(packets.back().topic == "grova/v1/cubes/grova-core-test/ack");
  JsonDocument ack;
  assert(!deserializeJson(ack, packets.back().payload.c_str()) && ack["cmd_id"] == "fixture");
  assert(ack["ok"] == false && status()["command_ack_failures"] == 0);
  assert(ack.size() == 4 && ack["message"] == "Test command" && ack["error"] == "FIXTURE");
  assert(packets.back().payload.find("synthetic-local-detail") == std::string::npos);
  deliver(R"({"cmd":"unknown"})", 0x30, nullptr);
  assert(!deserializeJson(ack, packets.back().payload.c_str()) && ack["cmd_id"].isUnbound());
  deliver(R"({"cmd":"unknown","cmd_id":""})", 0x30, "");
  assert(!deserializeJson(ack, packets.back().payload.c_str()) && ack["cmd_id"] == "");

  commandDetailReady = false;
  commandAccepted = true;
  deliver(command);
  assert(!deserializeJson(ack, packets.back().payload.c_str()));
  assert(ack["cmd_id"] == "fixture" && ack["ok"] == true && ack["message"] == "Command accepted");
  commandAccepted = false;
  deliver(command);
  assert(!deserializeJson(ack, packets.back().payload.c_str()));
  assert(ack["cmd_id"] == "fixture" && ack["ok"] == false && ack["message"] == "Command rejected");
  assert(ack["error"] == "COMMAND_REJECTED");
  const auto beforeAckFailures = packets.size();
  testString::rejectConcat = [](const char* data, size_t length) {
    constexpr char prefix[] = "{\"ok\":";
    return length >= sizeof(prefix) - 1 && !memcmp(data, prefix, sizeof(prefix) - 1);
  };
  deliver(command);
  testString::rejectConcat = nullptr;
  assert(packets.size() == beforeAckFailures && status()["command_ack_failures"] == 1);
  assert(founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 2);
  testMqtt::publishSucceeds = false;
  deliver(command);
  assert(packets.size() == beforeAckFailures && status()["command_ack_failures"] == 2);
  assert(!founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 3);
  testMqtt::publishSucceeds = true;
  const auto statusPacketLimit = testMqtt::bufferBytes - MQTT_MAX_HEADER_SIZE - 2 - packets[1].topic.size();
  statusBody.resize(statusPacketLimit, ' ');
  uptime += 30000;
  const auto beforeBoundary = packets.size();
  simulatedTimerOffsetUs += int64_t(UINT32_MAX) - esp_timer_get_time() - 10;
  statusBuildDelayUs = 80;
  testMqtt::onPublish = [](const char* topic) {
    if (!strcmp(topic, "grova/v1/cubes/grova-core-test/telemetry")) simulatedTimerOffsetUs += 30;
  };
  founderNetwork::loop();
  assert(packets.size() == beforeBoundary + 2 && packets.back().topic == packets[1].topic);
  founderNetwork::loop();
  const auto afterBoundary = packets.size();
  assert(afterBoundary == beforeBoundary + 3);
  assert(packets[afterBoundary - 2].topic == packets[1].topic);
  assert(packets[afterBoundary - 2].payload == statusBody);
  assert(status()["telemetry_oversize_skips"] == 0);
  const auto boundaryReport = status();
  const auto boundaryTiming = boundaryReport["telemetry_timing"];
  assert(boundaryTiming["last_build_us"] == 80 && boundaryTiming["max_build_us"] == 80);
  assert(boundaryTiming["last_send_us"] == 30 && boundaryTiming["max_send_us"] == 30);
  assert(boundaryTiming["last_bytes"] == statusPacketLimit);
  assert(boundaryReport["last_service_us"] == 0);

  statusBody += ' ';
  statusBuildDelayUs = 25;
  uptime += 10000;
  founderNetwork::loop();
  assert(packets.size() == afterBoundary);
  founderNetwork::loop();
  assert(packets.size() == afterBoundary + 1 && packets.back().topic == packets[2].topic);
  assert(founderNetwork::connected() && status()["telemetry_oversize_skips"] == 1);
  const auto oversizeReport = status();
  const auto oversizeTiming = oversizeReport["telemetry_timing"];
  assert(oversizeTiming["last_build_us"] == 25 && oversizeTiming["max_build_us"] == 80);
  assert(oversizeTiming["last_send_us"].isUnbound() && oversizeTiming["max_send_us"] == 30);
  assert(oversizeTiming["last_bytes"] == statusPacketLimit + 1);

  statusBody.resize(statusPacketLimit);
  testMqtt::onPublish = [](const char* topic) {
    if (!strcmp(topic, "grova/v1/cubes/grova-core-test/telemetry")) simulatedTimerOffsetUs += 70;
  };
  testMqtt::publishSucceeds = false;
  uptime += 10000;
  founderNetwork::loop();
  assert(!founderNetwork::connected() && testMqtt::transportStops == stopsBeforeSetup + 4);
  assert(packets.size() == afterBoundary + 1 && status()["telemetry_publish_failures"] == 1);
  assert(status()["telemetry_build_failures"] == 1 && status()["telemetry_oversize_skips"] == 1);
  const auto failedReport = status();
  const auto failedTiming = failedReport["telemetry_timing"];
  assert(failedTiming["last_send_us"] == 70 && failedTiming["max_send_us"] == 70);
  assert(failedTiming["max_bytes"] == statusPacketLimit + 1);
  testMqtt::onPublish = nullptr;
  testMqtt::publishSucceeds = true;
  uptime += 10000;
  founderNetwork::loop();
  assert(packets.size() == afterBoundary + 3 && packets.back().topic == packets[1].topic);
  founderNetwork::loop();
  assert(founderNetwork::connected() && packets.size() == afterBoundary + 4);
  assert(packets[packets.size() - 2].topic == packets[1].topic);

  // Even a slow socket/handshake failure gets the full cooldown after wrap.
  uptime = UINT32_MAX - 1000;
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
  testMqtt::connectSucceeds = false;
  testMqtt::onConnect = [] { uptime += 31000; };
  founderNetwork::loop();
  const uint32_t failedAt = uptime;
  assert(!founderNetwork::connected() && status()["last_connect_ms"] == 31000);
  founderNetwork::loop();
  assert(uptime == failedAt);
  uptime = failedAt + 29999;
  founderNetwork::loop();
  assert(uptime == failedAt + 29999);
  testMqtt::connectSucceeds = true;
  testMqtt::onConnect = nullptr;
  ++uptime;
  founderNetwork::loop();
  assert(founderNetwork::connected() && status()["max_connect_ms"] == 31000);
  std::cout << "Founder MQTT status packet boundary, independent snapshot, failures and retry passed\n";
  std::cout << "Founder MQTT status timing passed: build, publish, wrap and oversize skip\n";
  std::cout << "Founder MQTT acknowledgments retain outcome and count construction and transport failures\n";
  std::cout << "Founder MQTT: controller topic, cadence, non-retained snapshot and reconnect passed\n";
}
