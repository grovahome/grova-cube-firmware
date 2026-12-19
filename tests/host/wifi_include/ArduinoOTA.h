#pragma once
#include <functional>
enum ota_error_t { OTA_AUTH_ERROR, OTA_BEGIN_ERROR, OTA_CONNECT_ERROR, OTA_RECEIVE_ERROR, OTA_END_ERROR };
struct FakeOTA {
  int begins = 0, ends = 0, handles = 0;
  int command = 0;
  int getCommand() const { return command; }
  std::string hostname;
  void setHostname(const char* name) { hostname=name; }
  std::function<void()> start, finish;
  std::function<void(unsigned, unsigned)> progress;
  void onEnd(std::function<void()> callback) { finish = callback; }
  void onProgress(std::function<void(unsigned, unsigned)> callback) { progress = callback; }
  std::function<void(ota_error_t)> error;
  void onStart(std::function<void()> callback) { start = callback; }
  void onError(std::function<void(ota_error_t)> callback) { error = callback; }
  void begin() { ++begins; }
  void end() { ++ends; }
  void handle() { ++handles; }
};
inline FakeOTA ArduinoOTA;
