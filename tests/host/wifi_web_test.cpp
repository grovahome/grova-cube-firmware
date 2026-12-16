// Production HTTP routes with transport/radio adapters replaced, no real sockets.
#include <cassert>
#include <iostream>
#include <Preferences.h>
#include <WiFi.h>
#include "modules/wifi_web.h"
#include "modules/wifi_ota.h"
#include "modules/rest_mode.h"
char testLegacySsid[33] = "", testLegacyPassword[65] = "";
static uint32_t clockMs = 0;
unsigned long millis() { return clockMs; }
void pump_inhibit() {}
int main() {
  wifiOTA_begin(); restMode_begin(); WebServer server; wifiWeb_register(server);
  assert(!*wifiOTA_credentialAttempt());
#if defined(GROVA_FOUNDER_APP)
  assert(server.collectedHeaders.count("Origin") && server.collectedHeaders.count("Sec-Fetch-Site"));
#endif
  const auto hasError = [&](const char* code) {
    return std::string(server.body.c_str()).find(std::string("\"error\":\"") + code + "\"") != std::string::npos;
  };
  assert(wifiWeb_setupRequest(server));
  server.request("/wifi", HTTP_GET); assert(server.code == 200);
  assert(server.responseHeaders["Cache-Control"] == "no-store");
  assert(std::string(server.body.c_str()).find(wifiOTA_setupPassword()) == std::string::npos);
  server.request("/api/v1/wifi", HTTP_GET); assert(server.code == 200);
  assert(std::string(server.body.c_str()).find(wifiOTA_setupPassword()) == std::string::npos);
  server.arguments["ssid"] = "home"; server.arguments["password"] = "private-password";
#if defined(GROVA_FOUNDER_APP)
  const auto checkOrigin = [&](bool setupAp) {
    const auto saved = testNvs::data;
    server.requestHeaders["Host"] = "grova.local:80";
    const auto reject = [&](const char* route, int method) {
      server.request(route, method);
      assert(server.code == 403 && hasError("REQUEST_ORIGIN"));
      assert(server.responseHeaders["Cache-Control"] == "no-store");
    };
    for (int scenario = 0; scenario < 3; ++scenario) {
      server.requestHeaders["Origin"] = scenario == 0 ? "http://other.test" : "http://grova.local";
      if (scenario == 2) server.requestHeaders.erase("Origin");
      server.requestHeaders["Sec-Fetch-Site"] = scenario == 0 ? "same-origin" : "cross-site";
      reject("/api/v1/wifi", HTTP_POST);
      reject("/api/v1/wifi/scan", HTTP_POST);
      reject("/api/v1/wifi/scan", HTTP_GET);
      if (setupAp) reject("/api/v1/wifi/direct", HTTP_POST);
      assert(!wifiOTA_isTesting() && !wifiOTA_directMode() && testNvs::data == saved);
    }
    server.requestHeaders["Origin"] = "http://GROVA.local";
    server.requestHeaders["Sec-Fetch-Site"] = "same-origin";
  };
  server.requestHeaders["X-GROVA-Setup-Key"] = wifiOTA_setupPassword();
  checkOrigin(false);
  server.requestHeaders.erase("X-GROVA-Setup-Key");
#endif
  for (int i = 0; i < 5; ++i) {
    server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 403);
    assert(hasError("WIFI_SETUP_KEY"));
  }
  assert(!wifiOTA_isTesting());
  server.requestHeaders["X-GROVA-Setup-Key"] = wifiOTA_setupPassword();
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 429);
  assert(hasError("WIFI_SETUP_THROTTLED"));
  clockMs += 30000;
  server.request("/api/v1/wifi/scan", HTTP_POST); assert(server.code == 202);
  server.request("/api/v1/wifi/scan", HTTP_POST); assert(server.code == 409);
  assert(hasError("WIFI_SCAN_UNAVAILABLE"));
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 400);
  assert(hasError("WIFI_SETUP_REJECTED"));
  server.request("/api/v1/wifi/scan", HTTP_GET);
  assert(std::string(server.body.c_str()).find("\"scanning\":true") != std::string::npos);
  WiFi.scan = 1; server.request("/api/v1/wifi/scan", HTTP_GET);
  assert(std::string(server.body.c_str()).find("evil\\\"\\\\\\u000a<svg>") != std::string::npos);
  server.arguments["password"] = "short";
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 400);
  server.arguments["password"] = "private-password";
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 202);
  assert(wifiOTA_isTesting());
  const std::string firstAttempt = wifiOTA_credentialAttempt();
  assert(firstAttempt.size() == 16 && firstAttempt.find_first_not_of("0123456789abcdef") == std::string::npos);
  const auto receipt = "\"attempt\":\"" + firstAttempt + "\"";
  assert(std::string(server.body.c_str()) == "{\"ok\":true," + receipt + "}");
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 400);
  assert(firstAttempt == wifiOTA_credentialAttempt());
  server.request("/api/v1/wifi", HTTP_GET);
  assert(std::string(server.body.c_str()).find(receipt) != std::string::npos);
  assert(std::string(server.body.c_str()).find("private-password") == std::string::npos);
  wifiOTA_loop(); WiFi.link = WL_CONNECTED; ++clockMs; wifiOTA_loop(); clockMs += 2000; wifiOTA_loop();
  assert(!wifiWeb_setupRequest(server));
  server.localAddress = 2; assert(wifiWeb_setupRequest(server));
  server.requestHeaders.clear(); server.request("/api/v1/wifi/scan", HTTP_GET); assert(server.code == 403);
#if defined(GROVA_FOUNDER_APP)
  assert(hasError("WIFI_SETUP_REQUEST"));
  // The AP transport removes duplicate secret entry, not cross-origin protection.
  server.requestHeaders["X-GROVA-Setup-Request"] = "1";
  server.request("/api/v1/wifi/scan", HTTP_GET); assert(server.code == 200);
  server.request("/api/v1/wifi", HTTP_GET);
  assert(std::string(server.body.c_str()).find("\"requires_key\":false") != std::string::npos);
  WiFi.scan = -2;
  server.request("/api/v1/wifi/scan", HTTP_GET);
  assert(std::string(server.body.c_str()).find("WLAN-Suche fehlgeschlagen") != std::string::npos);
  server.localAddress = 1;
  server.request("/api/v1/wifi/scan", HTTP_GET); assert(server.code == 403);
  server.request("/api/v1/wifi", HTTP_GET);
  assert(std::string(server.body.c_str()).find("\"requires_key\":true") != std::string::npos);

  const char* addressPath = "/api/v1/wifi/address";
  const auto tick = [](unsigned delta) { clockMs += delta; wifiOTA_loop(); };
  const auto addressPost = [&](int expected) {
    server.request(addressPath, HTTP_POST);
    assert(server.code == expected);
    assert(server.responseHeaders.at("Cache-Control") == "no-store");
  };
  const auto headers = [&]() {
    server.localAddress = static_cast<uint32_t>(WiFi.localIP());
    server.requestHeaders = {{"Host", WiFi.localIP().toString()}, {"X-GROVA-Setup-Key", wifiOTA_setupPassword()}};
  };
  const auto requestStatic = [&]() {
    server.arguments = {{"device", wifiOTA_setupSSID()}, {"action", "try"}, {"ip", "192.168.1.31"},
                        {"gateway", "192.168.1.1"}, {"dns", "1.1.1.1"}, {"mask", "255.255.255.0"}};
  };
  headers();
  requestStatic();
  addressPost(409);  // The setup AP is still available.
  tick(5000);
  assert(!wifiOTA_setupActive() && wifiOTA_otaReady());
  assert(restMode_setEnabled(false, false));
  addressPost(409);
  assert(restMode_setEnabled(true, false));
  const auto original = testNvs::data;
  server.arguments["ip"] = "192.168.1.1";
  addressPost(400);
  server.arguments["ip"] = "192.168.1.31";
  server.arguments["device"] = "GROVA-000000000000";
  addressPost(409);
  requestStatic();
  addressPost(202);
  assert(wifiOTA_isTesting() && !wifiOTA_otaReady() && !wifiOTA_requestSetup() && !wifiOTA_startScan());
  assert(!wifiOTA_submit("other", "secret-wlan"));
  tick(999);
  assert(WiFi.stationIp == 1);
  tick(1);
  assert(!strcmp(wifiOTA_getIP(), "192.168.1.31"));
  const std::string firstTrial = wifiOTA_addressTrial();
  server.arguments = {{"device", wifiOTA_setupSSID()}, {"action", "confirm"}, {"trial", firstTrial.c_str()}};
  addressPost(403);  // Still on the previous interface address.
  headers();
  tick(1999);
  addressPost(409);
  tick(1);
  assert(wifiOTA_canConfirmAddress());
  server.request("/api/v1/wifi", HTTP_GET);
  assert(std::string(server.body.c_str()).find("\"address_ready\":true") != std::string::npos);
  assert(std::string(server.body.c_str()).find("\"address_remaining_s\":117") != std::string::npos);
  assert(std::string(server.body.c_str()).find("\"address_available\":false") != std::string::npos);
  assert(std::string(server.body.c_str()).find(firstTrial) != std::string::npos);
  tick(117000);
  assert(!wifiOTA_isTesting() && !wifiOTA_savedStatic() && WiFi.stationIp == 1 && testNvs::data == original);
  headers();
  requestStatic();
  addressPost(202);
  tick(1000); tick(2000);
  headers();
  server.arguments = {{"device", wifiOTA_setupSSID()}, {"action", "confirm"}, {"trial", firstTrial.c_str()}};
  addressPost(409);
  server.arguments["trial"] = wifiOTA_addressTrial();
  testNvs::failKey = "grova-wifi/station-ipv4";
  addressPost(409);
  assert(wifiOTA_isTesting() && testNvs::data == original);
  testNvs::failKey.clear();
  addressPost(200);
  addressPost(409);
  assert(wifiOTA_savedStatic() && !wifiOTA_isTesting() && restMode_isEnabled());
  auto clean = testNvs::data;
  assert(clean.erase("grova-wifi/station-ipv4") == 1 && clean == original);
  WiFi = {};
  wifiOTA_begin();
  WiFi.link = WL_CONNECTED;
  tick(1);
  assert(wifiOTA_savedStatic() && WiFi.stationIp == 0xc0a8011f && wifiOTA_otaReady());
  headers();
  server.arguments = {{"device", wifiOTA_setupSSID()}, {"action", "dhcp"}, {"confirm", "0"}};
  addressPost(409);
  server.arguments["confirm"] = "1";
  addressPost(202);
  tick(1);
  assert(WiFi.stationIp == 1 && !wifiOTA_savedStatic() && wifiOTA_otaReady());
  WiFi = {};
  wifiOTA_begin();
  assert(!wifiOTA_savedStatic() && !WiFi.configCalls);
  server.arguments = {{"ssid", "home"}, {"password", "private-password"}};
  std::cout << "Station address HTTP: Pause, old address, token, timeout, reboot and DHCP return passed\n";

  // Commission a fresh unit on its AP and verify the saved choice on reboot.
  WiFi = {};
  testNvs::data.clear();
  wifiOTA_begin();
  restMode_begin();
  server.requestHeaders = {{"X-GROVA-Setup-Key", wifiOTA_setupPassword()}};
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 403);
  assert(hasError("WIFI_DIRECT_INTERFACE"));
  server.localAddress = 2;
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 403);
  server.requestHeaders["X-GROVA-Setup-Request"] = "1";
  server.request("/api/v1/wifi", HTTP_GET);
  assert(std::string(server.body.c_str()).find("\"direct_available\":true") != std::string::npos);
  checkOrigin(true);
  testNvs::failKey = "vgrow-rest/enabled";
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 409);
  assert(hasError("WIFI_DIRECT_UNAVAILABLE"));
  assert(wifiOTA_requiresSetup() && !wifiOTA_directMode());
  testNvs::failKey = "grova-wifi/credentials";
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 409);
  assert(wifiOTA_requiresSetup() && !wifiOTA_directMode());
  testNvs::failKey.clear();
  testNvs::afterWrite = [](const std::string& key) {
    if (key == "grova-wifi/credentials") testNvs::data.erase(key);
  };
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 409);
  assert(wifiOTA_requiresSetup() && !wifiOTA_directMode() && restMode_isEnabled());
  assert(!wifiOTA_otaReady());
  testNvs::afterWrite = {};
  server.request("/api/v1/wifi/direct", HTTP_POST); assert(server.code == 200);
  assert(wifiOTA_directMode() && restMode_isEnabled() && !wifiOTA_requiresSetup());
  const auto directRecord = testNvs::data.at("grova-wifi/credentials");
  assert(WiFi.beginCalls == 0 && !wifiOTA_otaReady());

  WiFi = {};
  wifiOTA_begin();
  restMode_begin();
  assert(wifiOTA_directMode() && wifiOTA_setupActive() && restMode_isEnabled() && WiFi.beginCalls == 0);
  clockMs += 60001;
  wifiOTA_loop();
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady() && !wifiOTA_isConnected());
  assert(wifiWeb_setupRequest(server));
  server.requestHeaders["Host"] = "other.test";
  server.request("/api/v1/wifi", HTTP_GET); assert(server.code == 403);
  assert(hasError("WIFI_DIRECT_ADDRESS"));
  server.requestHeaders.erase("Origin");
  String directHost = wifiOTA_setupIP();
  directHost += ":80";
  server.requestHeaders["Host"] = directHost;
  assert(!wifiWeb_setupRequest(server));
  server.localAddress = 1;
  assert(wifiWeb_setupRequest(server));
  server.request("/wifi", HTTP_GET); assert(server.code == 403);
  server.localAddress = 2;
  server.request("/wifi", HTTP_GET); assert(server.code == 200);
  server.requestHeaders.erase("Host");
  server.request("/wifi", HTTP_GET); assert(server.code == 403);
  server.requestHeaders["Host"] = directHost;

  // Timeout and failed persistence preserve the AP and its durable choice.
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 202);
  const std::string expiredAttempt = wifiOTA_credentialAttempt();
  wifiOTA_loop();
  clockMs += 30000;
  wifiOTA_loop();
  assert(!wifiOTA_isTesting() && wifiOTA_directMode() && wifiOTA_setupActive());
  assert(testNvs::data.at("grova-wifi/credentials") == directRecord);
  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 202);
  assert(expiredAttempt != wifiOTA_credentialAttempt());
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  assert(wifiOTA_isTesting() && !wifiOTA_otaReady() && !wifiOTA_isConnected());
  testNvs::failKey = "grova-wifi/credentials";
  clockMs += 2000;
  wifiOTA_loop();
  assert(wifiOTA_directMode() && wifiOTA_setupActive() && !wifiOTA_isTesting());
  assert(testNvs::data.at("grova-wifi/credentials") == directRecord);
  testNvs::failKey.clear();

  server.request("/api/v1/wifi", HTTP_POST); assert(server.code == 202);
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  clockMs += 2000;
  wifiOTA_loop();
  assert(!wifiOTA_directMode() && wifiOTA_isConnected() && !wifiOTA_otaReady());
  assert(wifiOTA_setupActive() && wifiWeb_setupRequest(server) && restMode_isEnabled());
  assert(testNvs::data.at("grova-wifi/credentials") != directRecord);
  clockMs += 5000;
  wifiOTA_loop();
  assert(!wifiOTA_setupActive() && wifiOTA_otaReady());
  WiFi = {};
  wifiOTA_begin();
  assert(!*wifiOTA_credentialAttempt());
  assert(!wifiOTA_directMode() && !wifiOTA_requiresSetup() && WiFi.beginCalls == 1);
  assert(WiFi.target == "home");

  auto damaged = directRecord;
  damaged[0] ^= 1;
  testNvs::data["grova-wifi/credentials"] = damaged;
  WiFi = {};
  wifiOTA_begin();
  assert(wifiOTA_requiresSetup() && !wifiOTA_directMode() && WiFi.beginCalls == 0);
  std::cout << "Founder direct setup, reboot, authority check, trial timeout, persistence failure and WLAN handover passed\n";
#endif
  std::cout << "Wi-Fi HTTP authorization, throttle, validation, scan escaping and interface isolation passed\n";
}
