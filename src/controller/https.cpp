#ifdef GROVA_PAIRED_ACCESS
#include "controller/https.h"
#include "grova_https.h"

#include <Arduino.h>
#include <lwip/sockets.h>
#ifdef ARDUINO_ARCH_ESP32
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>

#include <atomic>
#include <cerrno>
#include <cstring>
#include <new>

namespace founderHttps {
bool matchesCore(const char* core) { return core && !strcmp(core, Core); }
const char* fingerprint() { return CertificateSha256; }

namespace {
constexpr int Suites[] = {MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, 0};
constexpr uint32_t HandshakeMs = 4000;

bool retrySocket() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
int receive(void* context, unsigned char* bytes, size_t length) {
  const int count = lwip_recv(*static_cast<int*>(context), bytes, length > 1024 ? 1024 : length, MSG_DONTWAIT);
  if (count >= 0) return count;
  return retrySocket() ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
int sendBytes(void* context, const unsigned char* bytes, size_t length) {
  const int count = lwip_send(*static_cast<int*>(context), bytes, length, MSG_DONTWAIT);
  if (count > 0) return count;
  return count < 0 && retrySocket() ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
bool pending(int code) {
  return code == MBEDTLS_ERR_SSL_WANT_READ || code == MBEDTLS_ERR_SSL_WANT_WRITE;
}
}  // namespace

struct Session::State {
  explicit State(int fd) : socket(fd), started(millis()) {
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&random);
    mbedtls_ssl_config_init(&config);
    mbedtls_ssl_init(&ssl);
    mbedtls_pk_init(&key);
    mbedtls_x509_crt_init(&leaf);
  }
  ~State() {
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&config);
    mbedtls_pk_free(&key);
    mbedtls_x509_crt_free(&leaf);
    mbedtls_ctr_drbg_free(&random);
    mbedtls_entropy_free(&entropy);
  }

  bool setup() {
    const auto* pem = reinterpret_cast<const unsigned char*>(PrivateKey);
    if (mbedtls_ctr_drbg_seed(&random, mbedtls_entropy_func, &entropy, nullptr, 0) ||
        mbedtls_x509_crt_parse(&leaf, reinterpret_cast<const unsigned char*>(Certificate), sizeof(Certificate)))
      return false;
#if MBEDTLS_VERSION_MAJOR >= 3
    if (mbedtls_pk_parse_key(&key, pem, sizeof(PrivateKey), nullptr, 0, mbedtls_ctr_drbg_random, &random) ||
        mbedtls_pk_check_pair(&leaf.pk, &key, mbedtls_ctr_drbg_random, &random)) return false;
#else
    if (mbedtls_pk_parse_key(&key, pem, sizeof(PrivateKey), nullptr, 0) ||
        mbedtls_pk_check_pair(&leaf.pk, &key)) return false;
#endif
    if (mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT)) return false;
#if MBEDTLS_VERSION_NUMBER >= 0x03020000
    mbedtls_ssl_conf_min_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
#else
    mbedtls_ssl_conf_min_version(&config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
#endif
    mbedtls_ssl_conf_ciphersuites(&config, Suites);
    mbedtls_ssl_conf_rng(&config, mbedtls_ctr_drbg_random, &random);
    if (mbedtls_ssl_conf_own_cert(&config, &leaf, &key) || mbedtls_ssl_setup(&ssl, &config)) return false;
    mbedtls_ssl_set_bio(&ssl, &socket, sendBytes, receive, nullptr);
    return true;
  }

  enum class Phase { Negotiating, Ready, Failed };
  Phase step() {
    if (uint32_t(millis()) - started >= HandshakeMs) return Phase::Failed;
    const int result = mbedtls_ssl_handshake(&ssl);
    if (pending(result)) return Phase::Negotiating;
    return result == 0 ? Phase::Ready : Phase::Failed;
  }

#ifdef ARDUINO_ARCH_ESP32
  // Keep the expensive handshake off the control loop. At most one worker
  // per fixed input slot. Ownership returns to the loop at the release store.
  static void negotiate(void* argument) {
    auto& self = *static_cast<State*>(argument);
    auto result = self.setup() ? self.step() : Phase::Failed;
    while (result == Phase::Negotiating) {
      vTaskDelay(1);
      result = self.step();
    }
    self.phase.store(result, std::memory_order_release);
    vTaskDelete(nullptr);
  }
#endif

  int finishIO(int result) {
    if (result > 0) return result;
    if (pending(result)) {
      errno = EAGAIN;
      return -1;
    }
    phase = Phase::Failed;
    if (result == 0 || result == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    errno = ECONNRESET;
    return -1;
  }

  int socket;
  uint32_t started;
  bool attempted = false;
  std::atomic<Phase> phase{Phase::Negotiating};
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context random;
  mbedtls_ssl_config config;
  mbedtls_ssl_context ssl;
  mbedtls_pk_context key;
  mbedtls_x509_crt leaf;
};

Session::Session() = default;
Session::~Session() = default;
Session::Session(Session&&) noexcept = default;
Session& Session::operator=(Session&&) noexcept = default;

void Session::start(int socket) {
  state.reset(new (std::nothrow) State(socket));
}

bool Session::handshaking() {
  if (!state) return false;
  if (!state->attempted) {
    // Browsers preconnect TCP sockets. Wait for the first TLS byte before
    // allocating record buffers or a task stack. Peek without consuming it.
    unsigned char first;
    const int count = lwip_recv(state->socket, &first, 1, MSG_PEEK | MSG_DONTWAIT);
    if (uint32_t(millis()) - state->started >= HandshakeMs || count == 0 || (count < 0 && !retrySocket())) {
      state->phase = State::Phase::Failed;
      return false;
    }
    if (count < 0) return true;
    state->attempted = true;
#ifdef ARDUINO_ARCH_ESP32
    if (xTaskCreate(State::negotiate, "https-accept", 16384, state.get(), 1, nullptr) != pdPASS)
      state->phase = State::Phase::Failed;
#else
    if (!state->setup()) state->phase = State::Phase::Failed;
#endif
  }
#ifndef ARDUINO_ARCH_ESP32
  if (state->phase == State::Phase::Negotiating) state->phase = state->step();
#endif
  return state->phase.load(std::memory_order_acquire) == State::Phase::Negotiating;
}

int Session::read(char* buffer, size_t length) {
  if (!state || state->phase != State::Phase::Ready) {
    errno = ECONNRESET;
    return -1;
  }
  return state->finishIO(mbedtls_ssl_read(&state->ssl, reinterpret_cast<unsigned char*>(buffer), length));
}

int Session::write(const char* buffer, size_t length) {
  if (!state || state->phase != State::Phase::Ready) {
    errno = ECONNRESET;
    return -1;
  }
  if (length > MBEDTLS_SSL_OUT_CONTENT_LEN) length = MBEDTLS_SSL_OUT_CONTENT_LEN;
  return state->finishIO(mbedtls_ssl_write(&state->ssl, reinterpret_cast<const unsigned char*>(buffer), length));
}

void Session::close() {
  if (state && state->phase == State::Phase::Ready) mbedtls_ssl_close_notify(&state->ssl);
  state.reset();
}
}  // namespace founderHttps
#endif
