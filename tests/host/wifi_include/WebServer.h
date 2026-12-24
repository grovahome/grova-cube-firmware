#pragma once
#include "IPAddress.h"
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#define HTTP_GET 0
#define HTTP_POST 1
#define CONTENT_LENGTH_NOT_SET ((size_t)-2)
class WebServer;
namespace testWeb {
inline WebServer* started = nullptr;
inline int nextClient = -1;
inline std::shared_ptr<int> (*acceptSocket)() = nullptr;
inline void (*afterHeader)() = nullptr;
inline void (*afterSend)() = nullptr;
}
class WebServer {
public:
  explicit WebServer(int port = 80) : port(port) {}
  const int port;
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
    // As on Arduino, a dashboard transfer can retain a copy after dispatch.
    std::shared_ptr<int> owner{};
    int fd() const { return stopped ? -1 : socket; }
    void stop() { stopped = true; owner.reset(); }
  };
  Client client() { return {localAddress, _currentClient.stopped, clientSocket}; }
  std::set<std::string> collectedHeaders;
  void collectHeaders(const char** names, size_t count) {
    collectedHeaders = std::set<std::string>(names, names + count);
    _headerKeysCount = int(count);
    for (size_t i = 0; i < count; ++i) _currentHeaders[i].key = names[i];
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
  void send(int status, const char* type, const String& text) {
    writeResponse(status, type, text, false);
  }
  void send_P(int status, const char* type, const char* text) {
    usedSendP = true;
    writeResponse(status, type, text, true);
  }
  void send_P(int status, const char* type, const char* bytes, size_t length) {
    String binary;
    binary.concat(bytes, length);
    usedSendP = true;
    writeResponse(status, type, binary, true);
  }
  void request(const char* path, int method) {
    code = 0;
    indexedArgumentReads = 0;
    usedSendP = false;
    body = "";
    if (!_currentClient.owner) _currentClient = {localAddress, false, clientSocket};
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
#ifdef GROVA_PAIRED_ACCESS
    responseHeaders["Connection"] = "close";
    std::string header = "HTTP/1.1 " + std::to_string(status) + " \r\n";
#else
    std::string header = "HTTP/1.1 " + std::to_string(status) + "\r\n";
#endif
    for (const auto& field : responseHeaders) header += field.first + ": " + field.second.c_str() + "\r\n";
    output = (header + "\r\n").c_str();
  }
  struct Listener {
    Client available() {
      if (testWeb::acceptSocket) {
        auto peer = testWeb::acceptSocket();
        return {1, false, peer ? *peer : -1, peer};
      }
      int socket = testWeb::nextClient;
      testWeb::nextClient = -1;
      return {1, false, socket};
    }
  } _server;
  struct RequestArgument { String key, value; };
  struct Handler {
    Handler* next() { return nullptr; }
    bool canHandle(int, const String&) const { return true; }
  } handler;
  Handler* _firstHandler = &handler;
  Handler* _currentHandler = nullptr;
  int _currentMethod = 0, _currentVersion = 0, _clientContentLength = 0;
  int _currentArgCount = 0, _headerKeysCount = 0;
  bool _chunked = false;
  size_t _contentLength = 0;
  String _currentUri, _responseHeaders;
  RequestArgument* _currentArgs = nullptr;
  RequestArgument _currentHeaders[16];
  void _handleRequest() {
    arguments.clear();
    requestHeaders.clear();
    setRequestBody("");
    for (int i = 0; i < _headerKeysCount; ++i)
      requestHeaders[_currentHeaders[i].key.c_str()] = _currentHeaders[i].value;
    for (int i = 0; i < _currentArgCount; ++i) {
      auto& arg = _currentArgs[i];
      if (arg.key == "plain") setRequestBody(arg.value);
      else arguments[arg.key.c_str()] = arg.value;
    }
    declaredBodyLength = _clientContentLength;
    clientSocket = _currentClient.fd();
    request(_currentUri.c_str(), _currentMethod);
  }
  Client _currentClient{1};
  virtual size_t _currentClientWrite(const char*, size_t size) { return size; }
  virtual size_t _currentClientWrite_P(const char*, size_t size) { return size; }
private:
  void writeResponse(int status, const char* type, const String& text, bool fromFlash) {
    code = status;
    body = text;
#ifdef GROVA_PAIRED_ACCESS
    String header;
    _prepareHeader(header, status, type, text.length());
    _currentClientWrite(header.c_str(), header.length());
#else
    (void)type;
    const std::string header = "HTTP/1.1 " + std::to_string(status) + "\r\nContent-Length: " +
                               std::to_string(text.length()) + "\r\n\r\n";
    _currentClientWrite(header.data(), header.size());
#endif
    if (fromFlash) _currentClientWrite_P(text.c_str(), text.length());
    else if (text.length()) _currentClientWrite(text.c_str(), text.length());
    if (testWeb::afterSend) testWeb::afterSend();
  }
  String requestUri;
  int requestMethod = HTTP_GET;
  String requestBody;
  std::function<void()> notFound;
};
