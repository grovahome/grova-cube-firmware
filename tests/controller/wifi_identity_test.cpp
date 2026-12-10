#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <WiFi.h>

#include <cassert>
#include <iostream>

#include "modules/rest_mode.h"
#include "modules/wifi_ota.h"
extern bool otaOutputsInhibited, otaFansStopped;
char testLegacySsid[33] = "", testLegacyPassword[65] = "";
static unsigned long now = 0;
unsigned long millis() { return now; }
int main() {
  ESP.mac = 0x112233AABBCCULL;
  wifiOTA_begin();
  assert(!WiFi.modemSleep);
  restMode_begin();
  assert(!wifiOTA_otaReady());
  assert(wifiOTA_signalStrengthDbm() == 0);
  assert(strlen(wifiOTA_setupPassword()) == 8);
  std::string first = wifiOTA_setupSSID();
  assert(first == "GROVA-CCBBAA332211");
  ESP.mac = 0x445566AABBCCULL;
  wifiOTA_begin();
  std::string second = wifiOTA_setupSSID();
  assert(second == "GROVA-CCBBAA665544" && second != first);
  assert(wifiOTA_submit("hidden-home", "password"));
  wifiOTA_loop();
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  now += 2100;
  wifiOTA_loop();
  assert(!wifiOTA_requiresSetup());
  assert(!wifiOTA_otaReady() && ArduinoOTA.begins == 0 && ArduinoOTA.handles == 0);
  WiFi.stationRssi = -62;
  assert(wifiOTA_signalStrengthDbm() == -62);
  WiFi.gotIp = false;
  assert(wifiOTA_signalStrengthDbm() == 0);
  WiFi.gotIp = true;
  WiFi.stationRssi = 0;
  assert(wifiOTA_signalStrengthDbm() == 0);
  assert(wifiOTA_setupCloseDelayMs() == 5000);
  assert(wifiOTA_setupActive());
  now += 4999; wifiOTA_loop(); assert(wifiOTA_setupActive());
  WiFi.stationModeFails = true;
  now += 1; wifiOTA_loop();
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady() && ArduinoOTA.begins == 0);
  WiFi.stationModeFails = false;
  now += 4999;
  wifiOTA_loop();
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady());
  ++now;
  wifiOTA_loop();
  assert(!wifiOTA_setupActive() && wifiOTA_otaReady() && ArduinoOTA.begins == 1 && ArduinoOTA.handles == 1);
  assert(ArduinoOTA.hostname == second);
  assert(restMode_setEnabled(false, false));
  assert(ArduinoOTA.start && ArduinoOTA.error && !otaOutputsInhibited && !otaFansStopped);
  assert(wifiOTA_lastError() == nullptr && wifiOTA_otaFailureCount() == 0);
  ArduinoOTA.error(OTA_AUTH_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "AUTH"));
  ArduinoOTA.error(OTA_BEGIN_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "BEGIN"));
  assert(!otaOutputsInhibited && !otaFansStopped && !restMode_isEnabled());
  ArduinoOTA.start();
  assert(otaOutputsInhibited && otaFansStopped && restMode_isEnabled());
  assert(!strcmp(wifiOTA_lastError(), "BEGIN"));
  const auto saved = testNvs::data;
  ArduinoOTA.error(OTA_CONNECT_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "CONNECT"));
  ArduinoOTA.error(OTA_RECEIVE_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "RECEIVE"));
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "END") && wifiOTA_otaFailureCount() == 5);
  ArduinoOTA.error(OTA_END_ERROR);
  assert(!strcmp(wifiOTA_lastError(), "END") && wifiOTA_otaFailureCount() == 6);
  wifiOTA_loop();
  assert(otaOutputsInhibited && otaFansStopped && restMode_isEnabled());
  assert(testNvs::data == saved && wifiOTA_otaReady());
  now += 3000;
  assert(wifiOTA_requestSetup());
  assert(wifiOTA_setupCloseDelayMs() == 60000);
  assert(wifiOTA_isConnected() && !wifiOTA_otaReady() && ArduinoOTA.ends == 1);
  const auto handled = ArduinoOTA.handles;
  wifiOTA_loop();
  now += 59999;
  wifiOTA_loop();
  assert(ArduinoOTA.begins == 1 && ArduinoOTA.handles == handled && !wifiOTA_otaReady());
  ++now;
  wifiOTA_loop();
  assert(ArduinoOTA.begins == 2 && ArduinoOTA.handles == handled + 1 && wifiOTA_otaReady());
  WiFi.link = 0;
  wifiOTA_loop();
  assert(!wifiOTA_otaReady() && ArduinoOTA.ends == 2);
  WiFi.link = WL_CONNECTED;
  wifiOTA_loop();
  assert(wifiOTA_otaReady() && ArduinoOTA.begins == 3);
  // Association without a DHCP lease is still an outage on a commissioned board.
  const auto storedWifi = testNvs::data;
  assert(restMode_setEnabled(false, false));
  now = UINT32_MAX - 30000;
  WiFi.gotIp = false;
  wifiOTA_loop();
  const auto tick = [](uint32_t ms) { now = uint32_t(now + ms); wifiOTA_loop(); };
  tick(59999);
  assert(!wifiOTA_setupActive() && !wifiOTA_otaReady() && !restMode_isEnabled());
  tick(1);
  assert(wifiOTA_setupActive() && !wifiOTA_requiresSetup());
  tick(599999);
  assert(wifiOTA_setupActive());
  WiFi.stationModeFails = true;
  tick(1);
  assert(wifiOTA_setupActive() && !wifiOTA_otaReady());
  WiFi.stationModeFails = false;
  tick(9999);
  assert(wifiOTA_setupActive());
  tick(1);
  assert(!wifiOTA_setupActive() && WiFi.getMode() == WIFI_STA);
  const int attempts = WiFi.beginCalls;
  tick(24 * 60 * 60 * 1000);
  assert(!wifiOTA_setupActive() && !restMode_isEnabled() && WiFi.beginCalls > attempts);
  assert(WiFi.target == "hidden-home" && testNvs::data == storedWifi);
  assert(wifiOTA_requestSetup());  // A local request can reopen the window while offline.
  tick(0);
  tick(599999);
  assert(wifiOTA_submit("new-wlan", "wrong-password"));
  tick(0);
  tick(29999);
  assert(wifiOTA_setupActive() && wifiOTA_isTesting());
  tick(1);
  assert(!wifiOTA_setupActive() && !wifiOTA_isTesting() && WiFi.target == "hidden-home");
  assert(testNvs::data == storedWifi);
  WiFi.gotIp = true;
  tick(1);
  assert(wifiOTA_otaReady() && !wifiOTA_requiresSetup());
  WiFi.link = 0;
  tick(1);
  tick(60000);
  assert(wifiOTA_setupActive() && !restMode_isEnabled());
  wifiOTA_begin();
  assert(wifiOTA_lastError() == nullptr && wifiOTA_otaFailureCount() == 0);
  std::cout << "Founder WLAN and OTA names stay unique for equal MAC manufacturer bytes\n";
}
