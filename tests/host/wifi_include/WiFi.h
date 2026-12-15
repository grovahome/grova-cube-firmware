#pragma once
#include "Arduino.h"
#include "IPAddress.h"
#include <functional>
#define WIFI_STA 1
#define WIFI_AP_STA 3
#define WL_CONNECTED 3
#define WIFI_SCAN_RUNNING -1
#define WIFI_AUTH_OPEN 0
struct FakeWiFi {
  int link = 0, scan = -2, beginCalls = 0, stationRssi = -65;
  int currentMode = WIFI_STA;
  uint32_t stationIp = 1;
  uint32_t gateway = 0, mask = 0, dns = 0;
  unsigned configCalls = 0;
  bool rejectConfig = false;
  bool config(IPAddress address, IPAddress gw, IPAddress subnet, IPAddress resolver) {
    ++configCalls;
    if (rejectConfig) return false;
    stationIp = address.value ? address.value : 1;
    gateway = gw.value;
    mask = subnet.value;
    dns = resolver.value;
    return true;
  }
  std::function<void()> beginHook;
  bool ap = false, apFailure = false, gotIp = true, stationModeFails = false;
  std::string target, targetPassword;
  bool modemSleep = true;
  void setSleep(bool enabled) { modemSleep = enabled; }
  void persistent(bool) {}
  void mode(int requested) { if (requested != WIFI_STA || !stationModeFails) currentMode = requested; }
  int getMode() { return currentMode; }
  void setAutoReconnect(bool) {}
  bool softAP(const char*, const char*, int, int, int) { ap = !apFailure; return ap; }
  void softAPdisconnect(bool) { ap = false; }
  IPAddress softAPIP() { return {2}; }
  IPAddress localIP() { return {gotIp && link == WL_CONNECTED ? stationIp : 0U}; }
  int status() { return link; }
  String SSID() { return String(target.c_str()); }
  String SSID(int) { return "evil\"\\\n<svg>"; }
  int RSSI() { return stationRssi; }
  int RSSI(int) { return -65; }
  int encryptionType(int) { return 1; }
  void disconnect(bool, bool) { link = 0; }
  void begin(const char* ssid, const char* pass) { ++beginCalls; target = ssid; targetPassword = pass; if (beginHook) beginHook(); }
  void scanDelete() { scan = -2; }
  int scanComplete() { return scan; }
  int scanNetworks(bool, bool) { scan = WIFI_SCAN_RUNNING; return scan; }
};
inline FakeWiFi WiFi;
#ifndef GROVA_TEST_CONTROLLER_ESP
struct FakeESP { uint64_t mac=0x123456abcdefULL; uint64_t getEfuseMac() { return mac; } };
inline FakeESP ESP;
#endif
