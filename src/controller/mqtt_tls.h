#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>

namespace founderNetwork {
enum class TlsResult : uint8_t { Ok, Setup, Timeout, Handshake, Trust, Hostname, Expired, Future };
inline const char* tlsErrorName(TlsResult result) {
  switch (result) {
    case TlsResult::Setup: return "SETUP";
    case TlsResult::Timeout: return "TIMEOUT";
    case TlsResult::Trust: return "CERTIFICATE_TRUST";
    case TlsResult::Hostname: return "HOSTNAME_MISMATCH";
    case TlsResult::Expired: return "CERTIFICATE_EXPIRED";
    case TlsResult::Future: return "CERTIFICATE_NOT_YET_VALID";
    case TlsResult::Ok: return "OK";
    default: return "HANDSHAKE";
  }
}

class BrokerTls {
public:
  BrokerTls();
  ~BrokerTls();
  static bool validAuthority(const char* pem);
  TlsResult connect(int socket, const char* hostname, const char* authority, uint32_t epoch);
  int read(uint8_t* bytes, size_t length);
  int write(const uint8_t* bytes, size_t length);

private:
  struct Session;
  std::unique_ptr<Session> session;
};
}  // namespace founderNetwork
