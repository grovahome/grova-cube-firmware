#include <arpa/inet.h>
#include <cassert>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <lwip/dns.h>
#include "controller/network.h"
#include "controller/app.h"
#include "controller/output_test.h"
#include "controller/virtual_sensors.h"
#include "controller/mqtt_inputs.h"

namespace {
uint32_t offset = 0;
bool online = true;
int humidity = 60;
}
unsigned long getEpochSeconds() { return time(nullptr); }
unsigned long millis() {
  return uint32_t(offset + std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count());
}
void delay(unsigned long ms) { usleep(ms * 1000); }
bool wifiOTA_isConnected() { return online; }
bool wifiOTA_requiresSetup() { return false; }
bool wifiOTA_isTesting() { return false; }
void founderOutputTest::loop() {}
namespace founderApp {
const char* deviceId() { return getenv("FIXTURE_ID"); }
String status(StatusView, StatusBudget*) {
  JsonDocument status;
  status["cube_id"] = deviceId();
  status["epoch_s"] = getEpochSeconds();
  status["time_synced"] = true;
  auto row = status["signals"].to<JsonArray>().add<JsonObject>();
  row["source"] = "SHT4x@ch0/0x44";
  row["id"] = "climate.humidity_pct";
  row["unit"] = "%";
  row["valid"] = true;
  row["quality"] = "OK";
  row["age_ms"] = 50;
  row["value"] = humidity;
  std::string wire;
  serializeJson(status, wire);
  return String(wire.c_str());
}
#ifdef GROVA_PAIRED_ACCESS
const char* bootSession() { return "0001020304050607"; }
static unsigned stops = 0, denials = 0;

// The loopback peer has no drivers. Exercise the real transport and role
// policy, then acknowledge a fixture stop without touching equipment.
bool authorizedCommand(const String& body, String& response, bool remote, CommandReceipt* receipt,
                       uint32_t generation, founderAccess::Role role, bool& forbidden) {
  JsonDocument command;
  assert(remote && receipt && !generation && role == founderAccess::Role::Operator);
  assert(!deserializeJson(command, body.c_str()) && command["boot_session_id"] == bootSession());
  assert(command["expires_at_s"].as<uint32_t>() > getEpochSeconds());
  forbidden = !founderAccess::mayCommand(role, command["cmd"].as<const char*>(), remote);
  if (forbidden) {
    ++denials;
    response = R"({"error":"ACCESS_ROLE"})";
    return false;
  }
  assert(command["cmd"] == "stop_all" && command["cmd_id"] == "stop");
  strcpy(receipt->id, "stop");
  receipt->hasId = true;
  ++stops;
  return true;
}
#endif
bool command(const String&, String&, bool, CommandReceipt*) { std::abort(); }
}
namespace founderVirtualSensors {
bool telemetry(String& s) { s = R"({"version":1,"items":[]})"; return true; }
}
int main(int argc, char** argv) {
  assert(argc == 2 && getenv("FIXTURE_PASS") && getenv("FIXTURE_ID"));
  testDns::resolved.address = htonl(INADDR_LOOPBACK);
  founderNetwork::begin();
  JsonDocument config, list;
  config["host"] = "localhost";
  config["port"] = atoi(argv[1]);
  config["user"] = founderApp::deviceId();
  config["password"] = getenv("FIXTURE_PASS");
  if (const char* path = getenv("FIXTURE_CA")) {
    std::ifstream file(path);
    std::string ca((std::istreambuf_iterator<char>(file)), {});
    config["tls"] = true;
    config["tls_ca"] = ca;
  }
  assert(founderNetwork::configure(config.as<JsonObjectConst>()));
#ifdef GROVA_PAIRED_ACCESS
  assert(founderAccess::begin(founderApp::deviceId()));
  assert(founderAccess::pairMqtt(4, founderAccess::Role::Operator, getenv("FIXTURE_PUBLIC_KEY")));
#else
  assert(!deserializeJson(list, R"([{"id":"room","signal":"climate.humidity_pct"}])"));
  assert(founderNetwork::configureInputs(list.as<JsonVariantConst>()));
  founderAutomation::Config rules;
  rules.count = 1;
  rules.fallbackPercent = 35;
  auto& rule = rules.rules[0];
  strcpy(rule.source, "mqtt/room");
  rule.signal = SIGNAL_CLIMATE_HUMIDITY_PCT;
  rule.target = 50;
  rule.band = 10;
  founderAutomation::State ruleState{};
#endif
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line == "down") online = false;
    else if (line == "up") { online = true; offset += 31000; }
    else if (line == "expire") offset += 10000;
    else if (line == "humid") { humidity = 82; offset += 10000; }
    else if (line != "step") return 2;
    founderNetwork::loop();
    JsonDocument report;
    founderNetwork::appendStatus(report.to<JsonObject>(), true);
#ifdef GROVA_PAIRED_ACCESS
    report["stops"] = founderApp::stops;
    report["denials"] = founderApp::denials;
#else
    auto decision = founderAutomation::evaluate(rules, ruleState, millis(), true, [](unsigned id, const char* source) {
      return founderDevices::readSignal(static_cast<SignalId>(id), source);
    });
    report["rule_demand"] = decision.percent;
    report["rule_reason"] = decision.reason;
#endif
    std::string body;
    serializeJson(report, body);
    std::cout << body << std::endl;
  }
}
