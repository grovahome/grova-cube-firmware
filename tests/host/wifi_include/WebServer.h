#pragma once
#include "IPAddress.h"
#include <functional>
#include <map>
#define HTTP_GET 0
#define HTTP_POST 1
class WebServer;
namespace testWeb {
inline WebServer* started = nullptr;
inline void (*afterHeader)() = nullptr;
inline void (*afterSend)() = nullptr;
}
class WebServer {
public:
  explicit WebServer(int = 80) {}
  std::map<std::pair<std::string, int>, std::function<void()>> routes;
  std::map<std::string, String> arguments, requestHeaders, responseHeaders;
  int code = 0;
  bool usedSendP = false;
  String body;
  uint32_t localAddress = 1;
  struct Client { uint32_t address; IPAddress localIP() { return {address}; } };
  Client client() { return {localAddress}; }
  void collectHeaders(const char**, size_t) {}
  void on(const char* path, int method, std::function<void()> callback) { routes[{path, method}] = callback; }
  void onNotFound(std::function<void()> callback) { notFound = callback; }
  void begin() { testWeb::started = this; }
  void handleClient() {}
  int method() const { return requestMethod; }
  String arg(const char* name) { return arguments[name]; }
  String header(const char* name) { return requestHeaders[name]; }
  void sendHeader(const char* name, const char* value) {
    responseHeaders[name] = value;
    if (testWeb::afterHeader) testWeb::afterHeader();
  }
  void send(int status, const char*, const String& text) {
    code = status;
    body = text;
    if (testWeb::afterSend) testWeb::afterSend();
  }
  void send_P(int status, const char* type, const char* text) {
    usedSendP = true;
    send(status, type, text);
  }
  void request(const char* path, int method) {
    code = 0;
    usedSendP = false;
    body = "";
    responseHeaders.clear();
    requestMethod = method;
    const auto route = routes.find({path, method});
    if (route != routes.end()) route->second();
    else if (notFound) notFound();
  }
private:
  int requestMethod = HTTP_GET;
  std::function<void()> notFound;
};
