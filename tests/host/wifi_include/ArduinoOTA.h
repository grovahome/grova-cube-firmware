#pragma once
#include <functional>
struct FakeOTA {
  int begins = 0;
  std::string hostname;
  void setHostname(const char* name) { hostname=name; }
  std::function<void()> start;
  void onStart(std::function<void()> callback) { start = callback; }
  void begin() { ++begins; }
  void handle() {}
};
inline FakeOTA ArduinoOTA;
