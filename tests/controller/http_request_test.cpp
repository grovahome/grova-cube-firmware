#include "controller/http_request.h"

#include <cassert>
#include <iostream>
#include <string>

using founderHttp::Request;
static const std::string host = " HTTP/1.1\r\nHost: cube.test\r\n";

static void fragments(const std::string& wire, int expected) {
  Request frame;
  for (size_t size : {size_t(1), size_t(7), size_t(512), wire.size()}) {
    int code = 0;
    for (size_t offset = 0; !code && offset < wire.size(); offset += size) {
      code = frame.feed(wire.data() + offset, std::min(size, wire.size() - offset));
      if (code == 200) assert(offset + size >= wire.size());
    }
    assert(code == expected);
    frame.clear();
    assert(!frame.headerCount && !frame.argCount && !frame.path && !frame.length);
  }
}

int main() {
  const auto get = "GET /api/v1/history?source=SHT4x%40ch3%2F0x44&signal=climate.temperature_c" + host +
                   "Origin: http://cube.test\t\r\nAccept-Encoding: gzip, deflate\r\n\r\n";
  const auto control = "POST /api/v1/control" + host + "Content-Type: application/json\r\n";
  const auto json = control + "Content-Length: 2\r\n\r\n{}";
  const auto wifi = "POST /api/v1/wifi" + host;
  const auto form = wifi + "Content-Type: application/x-www-form-urlencoded;charset=UTF-8\r\n";
  const auto withBody = [](const std::string& head, const std::string& body) {
    return head + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  };
  const auto setup = withBody(form, "ssid=Room+%26+Patio&password=abc%2B%3D%25%26");
  for (const auto& wire : {get, json, setup}) {
    for (size_t split = 1; split < wire.size(); ++split) {
      Request r;
      assert(r.feed(wire.data(), split) == 0);
      assert(r.feed(wire.data() + split, wire.size() - split) == 200);
      assert(r.version == 1 && !strcmp(r.header("HOST"), "cube.test"));
      if (wire == get) {
        assert(!r.post && !strcmp(r.path, "/api/v1/history") && r.argCount == 2);
        assert(!strcmp(r.args[0].value, "SHT4x@ch3/0x44") && !strcmp(r.args[1].name, "signal"));
        assert(!strcmp(r.header("origin"), "http://cube.test"));
      } else if (wire == json) {
        assert(r.post && r.argCount == 1 && !strcmp(r.args[0].name, "plain") && !strcmp(r.args[0].value, "{}"));
      } else {
        assert(r.post && r.argCount == 2 && !strcmp(r.args[0].value, "Room & Patio"));
        assert(!strcmp(r.args[1].value, "abc+=%&"));
      }
    }
  }
  fragments("GET / HTTP/1.0\r\n\r\n", 200);
  fragments("GET / HTTP/1.1\r\n\r\n", 400);
  fragments("POST /api/v1/wifi/scan" + host + "\r\n", 200);
  fragments("POST /api/v1/wifi/direct" + host + "Content-Length: 0\r\n\r\n", 200);
  fragments(withBody(control, std::string(Request::BodyBytes, 'x')), 200);
  fragments(control + "Content-Length: 16385\r\n\r\n", 413);
  fragments(control + "Content-Length: 18446744073709551616\r\n\r\n", 413);
  fragments(control + "Content-Length: 2\r\n\r\n{", 0);
  fragments(withBody(control, std::string("x\0y", 3)), 400);
  fragments("GET /" + host + "Content-Length: 1\r\n\r\n", 400);
  for (auto field : {"Content-Length: ", "Content-Length: -1", "Content-Length: 1.0",
                     "Content-Length: 3\r\ncontent-length: 3", "Host: other", "Origin:",
                     "transfer-encoding: chunked", "Sec-Fetch-Site: ", "X-Test : value",
                     "Content-Type: text/plain", " Extra: folded", "X: invalid\nY: 1", "X: invalid\rY: 1"}) {
    fragments(control + field + "\r\n\r\n", 400);
  }
  fragments(control + "Expect: 100-continue\r\n\r\n", 417);
  fragments("PUT /" + host + "\r\n", 405);
  fragments("GET /?pla%69n=x" + host + "\r\n", 400);
  for (auto bad : {"ssid=ok&ss%69d=bad", "password=a%00b", "ssid=%", "ssid=%0", "ssid=%xy", "other=y"}) {
    fragments(withBody(form, bad), 400);
  }
  fragments(withBody(wifi, "ssid=test"), 415);
  fragments(withBody(form, "ssid=" + std::string(508, 'x')), 413);
  fragments("POST /api/v1/wifi?ssid=x" + host + "\r\n", 400);
  auto prefix = "GET /" + host + "X-Padding: ";
  fragments(prefix + std::string(Request::HeaderBytes - prefix.size() - 4, 'a') + "\r\n\r\n", 200);
  fragments(prefix + std::string(Request::HeaderBytes - prefix.size() - 3, 'a') + "\r\n\r\n", 431);
  auto fields = "GET /" + host;
  for (unsigned i = 1; i < Request::HeaderCount; ++i) fields += "X-" + std::to_string(i) + ": a\r\n";
  fragments(fields + "\r\n", 200);
  fragments(fields + "Extra: x\r\n\r\n", 431);
  std::string args = "GET /?first=1";
  for (unsigned i = 1; i < Request::ArgumentCount; ++i) args += "&n=" + std::to_string(i);
  fragments(args + host + "\r\n", 200);
  fragments(args + "&extra=1" + host + "\r\n", 400);
  std::cout << "HTTP framing: " << get.size() + json.size() + setup.size() - 3
            << " split points, limits, forms and framing checks passed\n";
}
