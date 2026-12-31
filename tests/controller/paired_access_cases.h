#pragma once

#include <sodium/utils.h>
#include "https_client.h"
#include "controller/access_console.h"

struct AccessConsole {
  std::string message, credentials;
  void println(const char* text) { message = text; }
  void printf(const char* format, unsigned slot, const char* password) {
    char output[96];
    snprintf(output, sizeof(output), format, slot, password);
    credentials = output;
  }
};

// Real HTTP framing, application dispatcher and storage verification with simulated I/O.
static void checkPairedAccess(const char* clientKey, const char* messagePath) {
  using namespace founderAccess;
  founderWeb::begin();
  assert(testWeb::started && testWeb::started->port == 443);
  checkHttpsFailures();
  const auto usb = [](const std::string& command, bool active = true) {
    AccessConsole console;
    manageAccess(command.c_str(), console, active, [](uint8_t* output, size_t size) {
      memset(output, 0xab, size);
    });
    return console;
  };
  const auto* core = founderApp::deviceId();
  const auto* boot = founderApp::bootSession();
  const auto transfer = [](const std::string& path, const std::string& auth,
                           const std::string& body, unsigned expected, bool insecureOrigin = false) {
    auto& server = *testWeb::started;
    server.responseHeaders.clear();
    testSocket::sent.clear();
    std::string request = path + " HTTP/1.1\r\nHost: grova.local:443\r\n";
    request += insecureOrigin ? "Origin: http://grova.local\r\n" : "Origin: https://grova.local\r\n";
    if (path == "GET /") request += "Accept-Encoding: gzip\r\n";
    if (!auth.empty()) request += "Authorization: " + auth + "\r\n";
    if (path == "POST /api/v1/wifi") request += "Content-Type: application/x-www-form-urlencoded\r\n";
    else if (!body.empty()) request += "Content-Type: application/json\r\n";
    request += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    const auto response = httpsExchange(request);
    if (response.find("HTTP/1.1 " + std::to_string(expected)) != 0) {
      std::cerr << path << " expected " << expected << ", got " << response.substr(0, 12) << "\n";
      assert(false);
    }
    assert(auth.empty() || response.find(auth) == std::string::npos);
    if (path == "GET /api/v1/history" && expected == 200) {
      const auto split = response.find("\r\n\r\n");
      assert(split != std::string::npos);
      const auto payload = response.substr(split + 4);
      assert(std::stoul(server.responseHeaders.at("Content-Length").c_str()) == payload.size());
      JsonDocument live;
      assert(!deserializeJson(live, payload) && live["samples"].is<JsonArrayConst>());
    }
    if (path == "GET /" && expected == 200) {
      const auto bodyStart = response.find("\r\n\r\n") + 4;
      assert(bodyStart > 3 && response.size() > bodyStart + 16384);
      const auto length = std::stoul(server.responseHeaders.at("Content-Length").c_str());
      assert(length == response.size() - bodyStart);
      assert(response.compare(bodyStart, 2, "\x1f\x8b") == 0);
    }
  };
  const auto pair = [](unsigned slot, Role role, uint8_t seed) {
    const uint8_t random[16] = {seed};
    char password[PasswordChars + 1], encoded[53];
    assert(pairHttp(slot, role, random, password) && strlen(password) == PasswordChars);
    const auto plain = "grova" + std::to_string(slot) + ":" + password;
    sodium_bin2base64(encoded, sizeof(encoded), reinterpret_cast<const uint8_t*>(plain.data()), plain.size(),
                      sodium_base64_VARIANT_ORIGINAL);
    const auto& bytes = testNvs::data.at("founder-access/clients");
    assert(std::search(bytes.begin(), bytes.end(), password, password + PasswordChars) == bytes.end());
    return std::string("Basic ") + encoded;
  };
  const std::string status = "GET /api/v1/status", control = "POST /api/v1/control";
  const std::string release = R"({"cmd":"set_rest_mode","enabled":false})";
  const std::string targets = R"({"cmd":"set_targets","temperature_c":27,"humidity_pct":63,"cmd_id":"role"})";
  transfer(status, "", "", 401);
  assert(testWeb::started->responseHeaders.at("WWW-Authenticate") == "Basic realm=\"GROVA Core\"");
  transfer("GET /api/v1/history/system", "", "", 401);
  transfer("GET /", "", "", 401);
  const uint8_t zero[16] = {};
  char password[PasswordChars + 1];
  assert(!pairHttp(1, Role::Administrator, zero, password) && !*password);
  const auto beforeSetup = testNvs::data;
  for (auto command : {"pair 0 admin", "pair 1 none", "pair 12 admin", "reset", "reset confirm", "revoke 12"})
    assert(usb(command).message != "Access change verified");
  assert(usb("pair 1 admin", false).credentials.empty() && testNvs::data == beforeSetup);
  const auto setupAccount = usb("pair 1 admin");
  assert(setupAccount.message == "Access change verified");
  assert(setupAccount.credentials == "User grova1, password abababababababababababababababab\n");
  assert(usb("revoke 1").message == "Access change verified");
  const auto admin = pair(1, Role::Administrator, 4);
  const auto op = pair(2, Role::Operator, 5);
  const auto view = pair(8, Role::Viewer, 6);
  assert(begin(core) && httpRole(admin.c_str()) == Role::Administrator);
  for (const auto& account : {view, op, admin}) {
    transfer(status, account, "", 200);
    const auto expected = account == view ? "viewer" : account == op ? "operator" : "admin";
    assert(testWeb::started->responseHeaders.at("X-GROVA-Role") == expected);
    // Read-only access reaches the recorder. This host harness has no live PSRAM log.
    transfer("GET /api/v1/history/system", account, "", 503);
    transfer(status, "", "", 401);
  }
  // Short writes and intermittent backpressure through record boundaries.
  testSocket::onSend = [](size_t length) {
    if (testSocket::attempts % 3) return int(std::min<size_t>(length, 611));
    errno = EAGAIN;
    return -1;
  };
  transfer("GET /", view, "", 200);
  testSocket::blockNextAlert = true;
  transfer("GET /api/v1/history", view, "", 200);
  assert(!testSocket::blockNextAlert);
  testSocket::onSend = nullptr;
  transfer("GET /api/v1/history", view, "", 200);
  assert(statusJson()["history_http_timing"]["live"]["response_count"] == 2);
  const auto delivered = founderWeb::dashboardTiming().completed;
  testSocket::blockNextAlert = true;
  transfer("GET /", view, "", 200);
  assert(!testSocket::blockNextAlert);
  assert(founderWeb::dashboardTiming().completed == delivered + 1);
  testSocket::blockNextAlert = true;
  httpsExchange("GET / HTTP/1.1\r\nHost: grova.local:443\r\nAccept-Encoding: gzip\r\nAuthorization: " +
                view + "\r\n\r\n", "grova.local", TlsStall::CloseDeadline);
  assert(!testSocket::blockNextAlert);
  transfer(control, admin, targets, 403, true);
  const auto saved = testNvs::data;
  const auto writes = outputDriverWrites;
  transfer(control, view, release, 403);
  transfer(control, op, targets, 403);
  transfer(control, op, R"({"cmd":"restore_setting"})", 403);
  transfer(control, admin, R"({"cmd":"set_fan_auto"})", 403);
  transfer("POST /api/v1/wifi", op, "ssid=fixture&password=fixture", 403);
  transfer("GET /api/v1/configuration", view, "", 403);
  transfer("GET /api/v1/diagnostics/memory", view, "", 403);
  transfer("GET /api/v1/diagnostics/memory", op, "", 403);
  const auto beforeSnapshot = founderHttps::timing().established;
  transfer("GET /api/v1/diagnostics/memory", admin, "", 200);
  JsonDocument memory;
  assert(testWeb::started->body.length() <= 1024 && !deserializeJson(memory, testWeb::started->body));
  const auto metrics = memory["https"];
  assert(metrics["cube_id"] == core && metrics["boot_session_id"] == boot);
  assert(metrics["established"] == beforeSnapshot + 1 && metrics["active"] == 1 && metrics["max_active"] == 1);
  assert(metrics["failed"] == 2 && metrics["timeouts"] == 1 && metrics["setup_errors"] == 0);
  assert(metrics["max_handshake_ms"] == 4000 && metrics["min_worker_stack_bytes"].isNull());
  String response;
  assert(!founderApp::command(release.c_str(), response, false));
  assert(testNvs::data == saved && outputDriverWrites == writes && restMode_isEnabled());
  transfer(control, admin, targets, 200);  // Same ID is still available.
  transfer(control, op, release, 200);
  assert(!restMode_isEnabled());
  assert(usb("reset CONFIRM").message != "Access change verified");
  assert(usb("pair 1 viewer").credentials.empty() && httpRole(admin.c_str()) == Role::Administrator);
  transfer(control, op, R"({"cmd":"stop_all"})", 200);
  assert(restMode_isEnabled());
  const auto updated = pair(8, Role::Operator, 7);
  transfer(status, view, "", 401);
  assert(httpRole(updated.c_str()) == Role::Operator && revoke(8) && !revoke(9));
  transfer(status, updated, "", 401);
  assert(!pairMqtt(0, Role::Operator, clientKey) && !pairMqtt(4, Role::Viewer, clientKey));
  assert(usb(std::string("mqtt 4 operator ") + clientKey).message == "Access change verified");
  assert(begin(core));
  std::ifstream input(messagePath, std::ios::binary);
  const std::string frame{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
  assert(!frame.empty());
  const auto verify = [&](const char* session, const std::string& data, Role expected) {
    auto* bytes = reinterpret_cast<const uint8_t*>(data.data());
    unsigned length = data.size();
    assert(mqttRole(session, bytes, length) == expected);
    if (expected == Role::None) assert(length == data.size() && bytes == reinterpret_cast<const uint8_t*>(data.data()));
    return std::string(reinterpret_cast<const char*>(bytes), length);
  };
  verify("ffffffffffffffff", frame, Role::None);
  verify(boot, release, Role::None);
  verify(boot, frame + " ", Role::None);
  const auto body = verify(boot, frame, Role::Operator);
  bool forbidden = false;
  founderApp::CommandReceipt receipt;
  assert(!founderApp::authorizedCommand(targets.c_str(), response, true, &receipt, 0, Role::Operator, forbidden));
  assert(forbidden && !receipt.hasId);
  assert(founderApp::authorizedCommand(body.c_str(), response, true, &receipt, 0, Role::Operator, forbidden));
  assert(!forbidden && !restMode_isEnabled() && receipt.hasId && !strcmp(receipt.id, "paired-run"));
  verify(boot, frame, Role::None);
  assert(usb("pause").message == "Pause saved" && restMode_isEnabled());
  assert(revoke(4) && pairMqtt(4, Role::Administrator, clientKey));
  verify(boot, frame, Role::None);
  const char* key = "founder-access/clients";
  testNvs::failCommitKey = key;
  assert(!revoke(2) && httpRole(admin.c_str()) == Role::None);
  testNvs::failCommitKey.clear();
  assert(begin(core) && httpRole(op.c_str()) == Role::None && httpRole(admin.c_str()) == Role::Administrator);
  assert(!begin("other-core") && httpRole(admin.c_str()) == Role::None);
  testNvs::failReadKey = key;
  assert(!begin(core) && httpRole(admin.c_str()) == Role::None);
  testNvs::failReadKey.clear();
  testNvs::data.at(key).back() ^= 1;
  assert(!begin(core) && !revoke(1));
  assert(usb("reset CONFIRM").message == "Access change verified");
  assert(begin(core) && httpRole(admin.c_str()) == Role::None);
  transfer(status, admin, "", 401);
  const auto recovered = pair(1, Role::Administrator, 8);
  transfer(status, recovered, "", 200);
  std::cout << "Verified HTTPS, paired grants, command roles, signed MQTT, revocation and offline recovery passed\n";
}
