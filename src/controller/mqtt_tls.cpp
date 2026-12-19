#include "controller/mqtt_tls.h"
#include <Arduino.h>
#include <lwip/sockets.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <new>

namespace founderNetwork {
namespace {
bool retryable() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
int tlsSend(void* context, const unsigned char* bytes, size_t length) {
  int sent = lwip_send(*static_cast<int*>(context), bytes, length, MSG_DONTWAIT);
  return sent < 0 && retryable() ? MBEDTLS_ERR_SSL_WANT_WRITE : sent;
}
int tlsReceive(void* context, unsigned char* bytes, size_t length) {
  int received = lwip_recv(*static_cast<int*>(context), bytes, length, MSG_DONTWAIT);
  return received < 0 && retryable() ? MBEDTLS_ERR_SSL_WANT_READ : received;
}

int compareDate(const mbedtls_x509_time& a, const mbedtls_x509_time& b) {
  const int first[] = {a.year, a.mon, a.day, a.hour, a.min, a.sec};
  const int second[] = {b.year, b.mon, b.day, b.hour, b.min, b.sec};
  for (size_t i = 0; i < 6; ++i) if (first[i] != second[i]) return first[i] - second[i];
  return 0;
}

// The pinned ESP32-S3 SDK disables MBEDTLS_HAVE_TIME_DATE. Add date flags at every verified depth.
int checkDates(void* context, mbedtls_x509_crt* cert, int, uint32_t* flags) {
  const auto& now = *static_cast<const mbedtls_x509_time*>(context);
  if (compareDate(now, cert->valid_from) < 0) *flags |= MBEDTLS_X509_BADCERT_FUTURE;
  if (compareDate(now, cert->valid_to) > 0) *flags |= MBEDTLS_X509_BADCERT_EXPIRED;
  return 0;
}

int ioResult(int result) {
  if (result > 0) return result;
  errno = result == MBEDTLS_ERR_SSL_WANT_WRITE || result == MBEDTLS_ERR_SSL_WANT_READ ? EAGAIN : ECONNRESET;
  return -1;
}

TlsResult verifyResult(uint32_t flags) {
  if (flags == UINT32_MAX) return TlsResult::Handshake;
  if (flags & MBEDTLS_X509_BADCERT_EXPIRED) return TlsResult::Expired;
  if (flags & MBEDTLS_X509_BADCERT_FUTURE) return TlsResult::Future;
  if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return TlsResult::Hostname;
  return flags ? TlsResult::Trust : TlsResult::Ok;
}
}

struct BrokerTls::Session {
  int socket = -1;
  mbedtls_x509_time now{};
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context rng;
  mbedtls_x509_crt ca;
  mbedtls_ssl_config config;
  mbedtls_ssl_context ssl;
  Session() {
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&rng);
    mbedtls_x509_crt_init(&ca);
    mbedtls_ssl_config_init(&config);
    mbedtls_ssl_init(&ssl);
  }
  ~Session() {
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&config);
    mbedtls_x509_crt_free(&ca);
    mbedtls_ctr_drbg_free(&rng);
    mbedtls_entropy_free(&entropy);
  }
};
BrokerTls::BrokerTls() = default;
BrokerTls::~BrokerTls() = default;

bool BrokerTls::validAuthority(const char* pem) {
  const char begin[] = "-----BEGIN CERTIFICATE-----", end[] = "-----END CERTIFICATE-----";
  if (strncmp(pem, begin, sizeof(begin)-1)) return false;
  const char* tail = strstr(pem, end);
  if (!tail) return false;
  tail += sizeof(end)-1;
  if (tail[strspn(tail, " \t\r\n")]) return false;
  mbedtls_x509_crt crt;
  mbedtls_x509_crt_init(&crt);
  bool ok = mbedtls_x509_crt_parse(&crt, reinterpret_cast<const unsigned char*>(pem), strlen(pem)+1) == 0 &&
            crt.ca_istrue && !crt.next &&
            mbedtls_x509_crt_check_key_usage(&crt, MBEDTLS_X509_KU_KEY_CERT_SIGN) == 0;
  mbedtls_x509_crt_free(&crt);
  return ok;
}

TlsResult BrokerTls::connect(int socket, const char* hostname, const char* authority, uint32_t epoch) {
  time_t timestamp = epoch;
  struct tm utc{};
  if (!epoch || !gmtime_r(&timestamp, &utc)) return TlsResult::Setup;
  session.reset(new (std::nothrow) Session);
  if (!session) return TlsResult::Setup;
  auto& s = *session;
  s.now = {utc.tm_year+1900, utc.tm_mon+1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec};
  s.socket = socket;
  if (mbedtls_x509_crt_parse(&s.ca, reinterpret_cast<const unsigned char*>(authority), strlen(authority)+1) ||
      mbedtls_ctr_drbg_seed(&s.rng, mbedtls_entropy_func, &s.entropy, nullptr, 0) ||
      mbedtls_ssl_config_defaults(&s.config, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                  MBEDTLS_SSL_PRESET_DEFAULT)) return TlsResult::Setup;
  mbedtls_ssl_conf_min_version(&s.config, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
  mbedtls_ssl_conf_authmode(&s.config, MBEDTLS_SSL_VERIFY_REQUIRED);
  mbedtls_ssl_conf_ca_chain(&s.config, &s.ca, nullptr);
  mbedtls_ssl_conf_rng(&s.config, mbedtls_ctr_drbg_random, &s.rng);
  mbedtls_ssl_conf_verify(&s.config, checkDates, &s.now);
  if (mbedtls_ssl_setup(&s.ssl, &s.config) || mbedtls_ssl_set_hostname(&s.ssl, hostname)) return TlsResult::Setup;
  mbedtls_ssl_set_bio(&s.ssl, &s.socket, tlsSend, tlsReceive, nullptr);
  const uint32_t started = millis();
  while (uint32_t(millis()) - started < 3000) {
    const int rc = mbedtls_ssl_handshake(&s.ssl);
    if (uint32_t(millis()) - started >= 3000) return TlsResult::Timeout;
    if (rc == 0) return verifyResult(mbedtls_ssl_get_verify_result(&s.ssl));
    if (rc != MBEDTLS_ERR_SSL_WANT_READ && rc != MBEDTLS_ERR_SSL_WANT_WRITE) {
      const auto verification = verifyResult(mbedtls_ssl_get_verify_result(&s.ssl));
      return verification == TlsResult::Ok ? TlsResult::Handshake : verification;
    }
    delay(1);
  }
  return TlsResult::Timeout;
}
int BrokerTls::read(uint8_t* bytes, size_t length) {
  return ioResult(mbedtls_ssl_read(&session->ssl, bytes, length));
}
int BrokerTls::write(const uint8_t* bytes, size_t length) {
  return ioResult(mbedtls_ssl_write(&session->ssl, bytes, std::min<size_t>(length, MBEDTLS_SSL_OUT_CONTENT_LEN)));
}
}  // namespace founderNetwork
