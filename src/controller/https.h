#pragma once

#ifdef GROVA_PAIRED_ACCESS
#include <cstddef>
#include <memory>

namespace founderHttps {
bool matchesCore(const char* core);
const char* fingerprint();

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
  void close();

 private:
  struct State;
  std::unique_ptr<State> state;
};
}  // namespace founderHttps
#endif
