#pragma once

#ifdef GROVA_PAIRED_ACCESS
#include <cstddef>
#include <cstdint>
#include <memory>

namespace founderHttps {
bool matchesCore(const char* core);
const char* fingerprint();

// Only the application loop owns the counters. Unused preconnections
// never count as negotiated sessions or unsuccessful handshakes.
struct Timing {
  uint32_t active = 0, maxActive = 0, established = 0;
  uint32_t setupErrors = 0, failed = 0, timeouts = 0;
  uint32_t maxHandshakeMs = 0, minWorkerStackBytes = UINT32_MAX;
};
Timing timing();

// The request slot owns both the socket and its TLS state. Keep them together
// when handing a long dashboard response to the nonblocking page sender.
class Session {
 public:
  Session();
  ~Session();
  Session(Session&&) noexcept;
  Session& operator=(Session&&) noexcept;

  void start(int socket);
  bool handshaking();
  int read(char* buffer, size_t length);
  int write(const char* buffer, size_t length);
  enum class Close { Complete, Pending, Failed };
  Close close();

 private:
  int socket = -1;
  uint32_t accepted = 0;
  struct State;
  std::unique_ptr<State> state;
};
}  // namespace founderHttps
#endif
