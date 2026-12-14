#pragma once
#include "IPAddress.h"
#include <functional>
#include <iterator>
#include <map>
#include <set>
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
  virtual ~WebServer() = default;
  std::map<std::pair<std::string, int>, std::function<void()>> routes;
  std::map<std::string, String> arguments, requestHeaders, responseHeaders;
  int code = 0;
  int declaredBodyLength = 0;
  mutable unsigned indexedArgumentReads = 0;
  bool usedSendP = false;
  String body;
  uint32_t localAddress = 1;
  int clientSocket = 1;
  struct Client {
    uint32_t address;
    bool stopped = false;
    IPAddress localIP() { return {address}; }
    int socket = 1;
    int fd() const { return stopped ? -1 : socket; }
    void stop() { stopped = true; }
  };
  Client client() { return {localAddress, _currentClient.stopped, clientSocket}; }
  std::set<std::string> collectedHeaders;
  void collectHeaders(const char** names, size_t count) {
    collectedHeaders = std::set<std::string>(names, names + count);
  }
  void on(const char* path, int method, std::function<void()> callback) { routes[{path, method}] = callback; }
  void onNotFound(std::function<void()> callback) { notFound = callback; }
  void begin() { testWeb::started = this; }
  void handleClient() {}
  int method() const { return requestMethod; }
  const String& uri() const { return requestUri; }
  String arg(const char* name) const {
    const auto found = arguments.find(name);
    return found == arguments.end() ? String{} : found->second;
  }
  void setRequestBody(const String& value) {
    requestBody = value;
    declaredBodyLength = value.length();
  }
  int clientContentLength() const { return declaredBodyLength; }
  int args() const { return arguments.size() + (requestMethod == HTTP_POST && requestBody.length() > 0); }
  String arg(int index) const {
    ++indexedArgumentReads;
    if (index < int(arguments.size())) return std::next(arguments.begin(), index)->second;
    return requestBody;
  }
  String argName(int index) const {
    if (index < int(arguments.size())) return std::next(arguments.begin(), index)->first.c_str();
    return "plain";
  }
  String header(const char* name) { return requestHeaders[name]; }
  bool hasHeader(const char* name) const {
    const auto entry = requestHeaders.find(name);
    return entry != requestHeaders.end() && entry->second.length() > 0;
  }
  void sendHeader(const char* name, const char* value) {
    responseHeaders[name] = value;
    if (testWeb::afterHeader) testWeb::afterHeader();
  }
  void send(int status, const char*, const String& text) {
    writeResponse(status, text, false);
  }
  void send_P(int status, const char*, const char* text) {
    usedSendP = true;
    writeResponse(status, text, true);
  }
  void send_P(int status, const char*, const char* bytes, size_t length) {
    String binary;
    binary.concat(bytes, length);
    usedSendP = true;
    writeResponse(status, binary, true);
  }
  void request(const char* path, int method) {
    code = 0;
    indexedArgumentReads = 0;
    usedSendP = false;
    body = "";
    _currentClient = {localAddress, false, clientSocket};
    responseHeaders.clear();
    requestMethod = method;
    requestUri = path;
    const auto route = routes.find({path, method});
    if (route != routes.end()) route->second();
    else if (notFound) notFound();
  }
protected:
  void _prepareHeader(String& output, int status, const char* type, size_t length) {
    code = status;
    responseHeaders["Content-Type"] = type;
    responseHeaders["Content-Length"] = std::to_string(length).c_str();
    std::string header = "HTTP/1.1 " + std::to_string(status) + "\r\n";
    for (const auto& field : responseHeaders) header += field.first + ": " + field.second.c_str() + "\r\n";
    output = (header + "\r\n").c_str();
  }
  Client _currentClient{1};
  virtual size_t _currentClientWrite(const char*, size_t size) { return size; }
  virtual size_t _currentClientWrite_P(const char*, size_t size) { return size; }
private:
  void writeResponse(int status, const String& text, bool fromFlash) {
    code = status;
    body = text;
    const std::string header = "HTTP/1.1 " + std::to_string(status) + "\r\nContent-Length: " +
                               std::to_string(text.length()) + "\r\n\r\n";
    _currentClientWrite(header.data(), header.size());
    if (fromFlash) _currentClientWrite_P(text.c_str(), text.length());
    else if (text.length()) _currentClientWrite(text.c_str(), text.length());
    if (testWeb::afterSend) testWeb::afterSend();
  }
  String requestUri;
  int requestMethod = HTTP_GET;
  String requestBody;
  std::function<void()> notFound;
};
