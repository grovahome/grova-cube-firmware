#pragma once

static void checkPageProtection(const WebServer& server) {
  const auto& headers = server.responseHeaders;
  assert(headers.at("Content-Security-Policy") == "frame-ancestors 'self'");
  assert(headers.at("X-Frame-Options") == "SAMEORIGIN");
  assert(headers.at("X-Content-Type-Options") == "nosniff");
  assert(headers.at("Referrer-Policy") == "no-referrer");
}

static void checkWifiHttpInput() {
  founderWeb::begin();
  auto& server = *testWeb::started;
  const auto saved = testNvs::data;
  const std::string station = "Host: grova.local\r\nOrigin: http://grova.local\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string ap = "Host: 192.168.4.1\r\nOrigin: http://192.168.4.1\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string key = "x-grova-setup-key: fixture-setup-key\r\n";
  const std::string local = "X-GROVA-Setup-Request: 1\r\n";
  const std::string mime = "Content-Type: application/x-www-form-urlencoded;charset=UTF-8\r\n";
  const std::string form = "ssid=Gr%C3%BCn+%2B+A%26B&password=fixture%2Bword%3D%25%23";
  const auto wire = [](const std::string& methodPath, const std::string& headers, const std::string& body) {
    return methodPath + " HTTP/1.1\r\n" + headers + "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  };
  const auto transfer = [&](const std::string& request, int expected, size_t chunk = 13) {
    testSocket::sent.clear();
    for (size_t offset = 0; offset < request.size(); offset += chunk) {
      assert(testSocket::sent.empty() && testSocket::input[1].empty());
      if (!offset) testWeb::nextClient = 1;
      testSocket::input[1] = request.substr(offset, chunk);
      founderWeb::loop();
    }
    assert(testSocket::sent.find("HTTP/1.1 " + std::to_string(expected)) == 0);
    for (const char* value : {"fixture-setup-key", "fixture+word", "fixture%2Bword"})
      assert(testSocket::sent.find(value) == std::string::npos);
  };
  // Station clients need the OLED key even after a successful submission.
  transfer(wire("POST /api/v1/wifi", station + mime + key, form), 202, 1);
  assert(trials == 1 && trialSsid == "Grün + A&B" && trialPassword == "fixture+word=%#");
  transfer(wire("POST /api/v1/wifi", station + mime, form), 403);
  assert(testSocket::sent.find("WIFI_SETUP_KEY") != std::string::npos);
  transfer(wire("POST /api/v1/wifi", "Host: grova.local\r\nOrigin: http://other\r\n" + mime + key, form), 403);
  transfer(wire("POST /api/v1/wifi?password=ignored", station + mime + key, form), 400, 1024);
  transfer(wire("POST /api/v1/wifi", station + mime + key, form + "&%73sid=other"), 400);
  transfer(wire("POST /api/v1/wifi", station + mime + key, form + "%00"), 400);
  transfer(wire("POST /api/v1/wifi/direct", station + key, ""), 403);
  assert(trials == 1 && !directRequests);

  const std::string address = "POST /api/v1/wifi/address";
  const std::string literal = "Host: 192.168.1.97\r\nOrigin: http://192.168.1.97\r\n";
  const std::string change = "action=try&device=GROVA-CCDDEEFF1234&ip=192.168.1.31&mask=255.255.255.0&gateway=192.168.1.1&dns=192.168.1.1";
  WiFi.link = WL_CONNECTED;
  transfer(wire(address, station + mime + key, change), 403);
  transfer(wire(address, literal + mime, change), 403);
  transfer(wire(address, literal + mime + key + "Sec-Fetch-Site: cross-site\r\n", change), 403);
  transfer(wire(address, literal + mime + key, change + "&%69p=192.168.1.31"), 400);
  transfer(wire(address, literal + mime + key, change + "&ssid=other"), 400);
  transfer(wire(address + "?action=confirm", literal + mime + key, change), 400, 1024);
  transfer(wire(address, literal + mime + key, change + "%00"), 400);
  assert(!stationAddressAttempts);
  transfer(wire(address, literal + mime + key, change), 202, 1);
  assert(stationAddressAttempts == 1);
  WiFi.link = 0;
  // On the setup AP the custom header takes the place of the OLED key.
  setup = setupPortalActive = true;
  stationConnected = false;
  server.localAddress = 2;
  transfer(wire("GET /", ap, ""), 200);
  assert(server.usedSendP);
  checkPageProtection(server);
  transfer(wire("GET /wifi", ap, ""), 200);
  checkPageProtection(server);
  transfer(wire("GET /api/v1/wifi", ap, ""), 200);
  JsonDocument state;
  assert(!deserializeJson(state, server.body) && state["requires_key"] == false && state["direct_available"] == true);
  transfer(wire(address, ap + local + mime, change), 403);
  assert(stationAddressAttempts == 1);
  transfer(wire("POST /api/v1/wifi/scan", ap + local, ""), 202);
  WiFi.scan = 1;
  transfer(wire("GET /api/v1/wifi/scan", ap + local, ""), 200);
  assert(!deserializeJson(state, server.body) && state["networks"][0]["ssid"] == WiFi.SSID(0));
  transfer(wire("GET /api/v1/wifi/scan", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/scan", "Host: 192.168.4.1\r\nSec-Fetch-Site: cross-site\r\n" + local, ""), 403);
  assert(scans == 1);
  transfer(wire("POST /api/v1/wifi", ap + mime + key, form), 403);
  transfer(wire("POST /api/v1/wifi", ap + mime + local, "ssid=Open+network&password="), 202);
  assert(trials == 2 && trialSsid == "Open network" && trialPassword.empty());
  transfer(wire("GET /api/v1/status", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/direct", ap, ""), 403);
  transfer(wire("POST /api/v1/wifi/direct", ap + local, ""), 200);
  assert(directRequests == 1);

  setup = false;
  directWifi = true;
  transfer(wire("GET /api/v1/status", station, ""), 403);
  transfer(wire("GET /api/v1/status", ap, ""), 200);
  assert(!deserializeJson(state, server.body) && state["wifi_direct"] == true);
  // A direct client that stops reading the setup page cannot keep the loop.
  testSocket::onSend = [](size_t) { errno = EAGAIN; return -1; };
  const auto before = nowMs;
  testSocket::input[1] = wire("GET /wifi", ap, "");
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(nowMs == before + 250);
  testSocket::onSend = nullptr;
  transfer(wire("GET /api/v1/wifi", ap, ""), 200);
  assert(restMode_isEnabled() && testNvs::data == saved);
  std::cout << "Wi-Fi HTTP ingress: station key, AP header, form, scan, direct mode and stalled page passed\n";
}

static bool setupRoute(const std::string& path) {
  return path == "/wifi" || path == "/api/v1/wifi" ||
         path == "/api/v1/wifi/direct" || path == "/api/v1/wifi/scan" || path == "/api/v1/wifi/address";
}

static std::vector<std::string> operationalPosts(const WebServer& server) {
  std::vector<std::string> posts;
  for (const auto& entry : server.routes) {
    if (entry.first.second == HTTP_POST && !setupRoute(entry.first.first)) posts.push_back(entry.first.first);
  }
  assert(posts.size() >= 9);
  return posts;
}

static void checkConcurrentOrigins(WebServer& server) {
  const std::string body = R"({"cmd":"set_rest_mode","enabled":false})";
  const std::string local = "Host: grova.local\r\nOrigin: http://grova.local\r\nSec-Fetch-Site: same-origin\r\n";
  const std::string frame = "Content-Type: application/json\r\nContent-Length: " +
                            std::to_string(body.size()) + "\r\n\r\n" + body;
  const auto saved = testNvs::data;
  const auto writes = outputDriverWrites;
  unsigned checked = 0;
  for (const auto& route : operationalPosts(server)) {
    const std::string head = "POST " + route + " HTTP/1.1\r\nHost: grova.local\r\n";
    for (const auto* headers : {"Origin: http://other.local\r\n", "Sec-Fetch-Site: cross-site\r\n",
                                "Origin: null\r\nSec-Fetch-Site: same-origin\r\n"}) {
      const auto request = head + headers + frame;
      for (const auto split : {head.size() + 1, request.size() - 1}) {
        testSocket::sent.clear();
        testSocket::secondSent.clear();
        testSocket::input[1] = request.substr(0, split);
        testWeb::nextClient = 1;
        founderWeb::loop();
        assert(testSocket::input[1].empty() && testSocket::sent.empty());
        testSocket::input[2] = "GET /api/v1/events HTTP/1.1\r\n" + local + "\r\n";
        testWeb::nextClient = 2;
        founderWeb::loop();
        assert(testSocket::secondSent.find("HTTP/1.1 200") == 0 && testSocket::sent.empty());
        testSocket::input[1] = request.substr(split);
        founderWeb::loop();
        assert(testSocket::sent.find("HTTP/1.1 403") == 0);
        assert(testSocket::sent.find("REQUEST_ORIGIN") != std::string::npos);
        assert(!server.indexedArgumentReads && testNvs::data == saved);
        assert(outputDriverWrites == writes && restMode_isEnabled());
        ++checked;
      }
    }
  }
  // A later local command gets its own headers, independent of the last refusal.
  testSocket::sent.clear();
  testSocket::input[1] = "POST /api/v1/control HTTP/1.1\r\n" + local + frame;
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(testSocket::sent.find("HTTP/1.1 200") == 0 && !restMode_isEnabled());
  std::cout << "Founder browser origins: " << checked << " interleaved POST refusals and local recovery passed\n";
}

static void checkJsonMediaTypes(WebServer& server) {
  server.setRequestBody("{}");
  for (const auto& route : operationalPosts(server)) {
    const auto* path = route.c_str();
    server.requestHeaders.clear();
    server.request(path, HTTP_POST);
    assert(server.code == 415);
    for (const auto* value : {"application/jsonp", "text/plain", "application/json text",
                              "application/json, application/json", "application /json", "application/jso"}) {
      server.requestHeaders["Content-Type"] = value;
      server.request(path, HTTP_POST);
      assert(server.code == 415);
    }
    for (const auto* value : {"application/json", "APPLICATION/JSON", "application/json; charset=utf-8",
                              " \tApplication/Json \t; charset=UTF-8", "application/json \t"}) {
      server.requestHeaders["Content-Type"] = value;
      server.request(path, HTTP_POST);
      assert(server.code == 400);
    }
  }
  server.arguments.clear();
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Founder JSON media types passed on all operational POST handlers\n";
}

static void checkJsonBodyFraming(WebServer& server) {
  server.requestHeaders["Content-Type"] = "application/json";
  constexpr char FramingError[] = R"({"ok":false,"message":"Invalid JSON body length","error":"REQUEST_BODY_LENGTH"})";
  for (const auto& route : operationalPosts(server)) {
    const auto* path = route.c_str();
    server.arguments = {{"plain", "{}"}};
    server.setRequestBody("");
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.setRequestBody("{}");
    server.declaredBodyLength = 3;
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.declaredBodyLength = 1;
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body == FramingError);
    server.arguments = {{"plain", ""}};
    server.setRequestBody("{}");
    server.request(path, HTTP_POST);
    assert(server.code == 400 && server.body != FramingError);
  }
  server.arguments.clear();
  server.requestHeaders.clear();
  server.setRequestBody("");
  std::cout << "Founder JSON body framing passed on all operational POST handlers\n";
}
