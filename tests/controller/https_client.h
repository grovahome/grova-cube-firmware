#pragma once

#include <openssl/ssl.h>

#include "controller/https.h"

// TLS 1.3 hides alert types inside encrypted records. Intercept only the
// real close call in the native harness so lwip_send can inject EAGAIN.
struct mbedtls_ssl_context;
extern "C" int __real_mbedtls_ssl_close_notify(mbedtls_ssl_context*);
extern "C" int __wrap_mbedtls_ssl_close_notify(mbedtls_ssl_context* context) {
  testSocket::sendingClose = true;
  const int result = __real_mbedtls_ssl_close_notify(context);
  testSocket::sendingClose = false;
  return result;
}

enum class TlsStall { None, Response, CloseDeadline };

// An independent OpenSSL client, with memory BIOs in place of a TCP connection.
// Exercise the same mbedTLS server, framing, dispatcher and page sender as the S3.
static std::string httpsExchange(const std::string& request, const char* host = "grova.local",
                                 TlsStall stall = TlsStall::None) {
  assert(testSocket::input[1].empty());
  testSocket::sent.clear();
  auto* context = SSL_CTX_new(TLS_client_method());
  assert(context && SSL_CTX_load_verify_locations(context, getenv("FOUNDER_TEST_CA"), nullptr));
  SSL_CTX_set_verify(context, SSL_VERIFY_PEER, nullptr);
  auto* client = SSL_new(context);
  assert(client && SSL_set1_host(client, host) && SSL_set_tlsext_host_name(client, host));
  SSL_set_bio(client, BIO_new(BIO_s_mem()), BIO_new(BIO_s_mem()));
  SSL_set_connect_state(client);
  testWeb::nextClient = 1;
  std::string response;
  size_t offset = 0;
  bool done = false;
  for (int attempt = 0; attempt < 3000 && !done; ++attempt) {
    char bytes[4096];
    int result;
    if (!SSL_is_init_finished(client)) {
      result = SSL_do_handshake(client);
    } else if (offset < request.size()) {
      assert(SSL_get_verify_result(client) == X509_V_OK);
      result = SSL_write(client, request.data() + offset, std::min<size_t>(19, request.size() - offset));
      if (result > 0) offset += size_t(result);
    } else {
      result = SSL_read(client, bytes, sizeof(bytes));
      if (result > 0) response.append(bytes, result);
    }
    if (result <= 0) {
      const int error = SSL_get_error(client, result);
      if (error == SSL_ERROR_ZERO_RETURN) done = true;
      else if (error == SSL_ERROR_SSL && SSL_get_verify_result(client) == X509_V_ERR_HOSTNAME_MISMATCH) {
        assert(request.empty());
        done = true;
      } else assert(error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE);
    }
    while ((result = BIO_read(SSL_get_wbio(client), bytes, sizeof(bytes))) > 0)
      testSocket::input[1].append(bytes, result);
    if (stall == TlsStall::Response && offset == request.size()) {
      // One blocked write exhausts the send budget. No extra TLS alert
      // may be attempted on the still-referenced underlying socket.
      const unsigned before = testSocket::attempts;
      testSocket::onSend = [](size_t) {
        nowMs += 250;
        errno = EAGAIN;
        return -1;
      };
      founderWeb::loop();
      testSocket::onSend = nullptr;
      assert(testSocket::attempts == before + 1 && testSocket::sent.empty());
      done = true;
      break;
    }
    founderWeb::loop();
    if (stall == TlsStall::CloseDeadline && !testSocket::blockNextAlert) {
      // Expire the original page budget after the blocked close notification.
      const auto blocked = founderWeb::dashboardTiming();
      assert(blocked.active == 1);
      const auto attempts = testSocket::attempts;
      nowMs += 5000;
      founderWeb::loop();
      const auto expired = founderWeb::dashboardTiming();
      assert(!expired.active && expired.timeouts == blocked.timeouts + 1);
      assert(expired.completed == blocked.completed && testSocket::attempts == attempts);
      done = true;
      break;
    }
    if (!testSocket::sent.empty()) {
      assert(testSocket::sent.find("HTTP/1.1") == std::string::npos);
      const int size = int(testSocket::sent.size());
      assert(BIO_write(SSL_get_rbio(client), testSocket::sent.data(), size) == size);
      testSocket::sent.clear();
    }
  }
  if (!done || offset != request.size() || founderWeb::inputTiming().active) {
    std::cerr << "HTTPS exchange incomplete. Client sent " << offset << "/" << request.size()
              << " bytes, received " << response.size() << ", handshake " << SSL_is_init_finished(client)
              << ", completed " << done << ", TLS errors " << founderHttps::timing().failed
              << ", active inputs " << unsigned(founderWeb::inputTiming().active) << std::endl;
  }
  assert(done && offset == request.size() && !founderWeb::inputTiming().active);
  assert(founderHttps::timing().active == 0);
  assert(SSL_get_verify_result(client) == (request.empty() ? X509_V_ERR_HOSTNAME_MISMATCH : X509_V_OK));
  SSL_free(client);
  SSL_CTX_free(context);
  return response;
}

static void checkHttpsFailures() {
  assert(founderHttps::matchesCore(founderApp::deviceId()));
  assert(!founderHttps::matchesCore("grova-core-000000000000"));
  assert(strlen(founderHttps::fingerprint()) == 64);
  const auto complete = founderWeb::inputTiming().complete;
  const auto idle = founderWeb::inputTiming().idle;
  const auto initial = founderHttps::timing();
  testWeb::nextClient = 1;
  testSocket::input[1] = "GET / HTTP/1.1\r\nHost: grova.local\r\n\r\n";
  founderWeb::loop();
  assert(!founderWeb::inputTiming().active && testSocket::sent.find("HTTP/") == std::string::npos);
  testSocket::input[1].clear();
  assert(founderHttps::timing().failed == initial.failed + 1);
  testWeb::nextClient = 1;
  founderWeb::loop();
  assert(founderWeb::inputTiming().active == 1);
  nowMs += 4001;
  founderWeb::loop();
  assert(!founderWeb::inputTiming().active);
  assert(founderWeb::inputTiming().idle == idle + 1);
  assert(founderHttps::timing().timeouts == initial.timeouts);
  // A partial handshake must expire even across a 32-bit uptime wrap.
  const auto previousTime = nowMs;
  nowMs = UINT32_MAX - 1000;
  testWeb::nextClient = 1;
  testSocket::input[1] = "\x16";
  founderWeb::loop();
  nowMs += 3999;
  founderWeb::loop();
  assert(founderWeb::inputTiming().active == 1);
  ++nowMs;
  founderWeb::loop();
  assert(!founderWeb::inputTiming().active);
  const auto timedOut = founderHttps::timing();
  assert(timedOut.timeouts == initial.timeouts + 1 && timedOut.maxHandshakeMs == 4000);
  assert(!timedOut.active && !timedOut.established && !timedOut.setupErrors);
  nowMs = previousTime;
  assert(httpsExchange("", "unrelated.local").empty());
  assert(founderWeb::inputTiming().complete == complete);
  assert(httpsExchange("GET / HTTP/1.1\r\nHost: grova.local\r\n\r\n", "grova.local", TlsStall::Response).empty());
  assert(founderHttps::timing().established == initial.established + 1);
}
