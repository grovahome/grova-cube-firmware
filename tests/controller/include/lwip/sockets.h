#pragma once

#include <cassert>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <string>

#if defined(GROVA_PAIRED_ACCESS) && defined(__linux__)
#include <sys/socket.h>
namespace testSocket {
inline int listener = -1;
}
#else
inline constexpr int MSG_DONTWAIT = 8, MSG_PEEK = 2;
#endif

namespace testSocket {
inline std::string sent, secondSent, thirdSent;
inline unsigned attempts = 0;
#ifdef GROVA_PAIRED_ACCESS
inline bool blockNextAlert = false;
#endif
inline unsigned receives = 0;
inline std::string input[4];
inline int readError[4] = {EAGAIN, EAGAIN, EAGAIN, EAGAIN};
inline int (*onThirdSend)(size_t length) = nullptr;
inline int (*onSend)(size_t length) = nullptr;
}

inline int lwip_recv(int socket, void* buffer, size_t length, int flags) {
#if defined(GROVA_PAIRED_ACCESS) && defined(__linux__)
  if (testSocket::listener >= 0) return ::recv(socket, buffer, length, flags);
#endif
  assert(socket >= 1 && socket <= 3 && length <= 1024);
  assert(flags == MSG_DONTWAIT || flags == (MSG_DONTWAIT | MSG_PEEK));
  ++testSocket::receives;
  auto& data = testSocket::input[socket];
  if (data.empty()) {
    errno = testSocket::readError[socket];
    return errno ? -1 : 0;
  }
  const auto n = std::min(length, data.size());
  memcpy(buffer, data.data(), n);
  if (!(flags & MSG_PEEK)) data.erase(0, n);
  return int(n);
}

inline int lwip_send(int socket, const void* buffer, size_t length, int flags) {
#if defined(GROVA_PAIRED_ACCESS) && defined(__linux__)
  if (testSocket::listener >= 0) return ::send(socket, buffer, length, flags | MSG_NOSIGNAL);
#endif
  assert((socket >= 1 && socket <= 3) && flags == MSG_DONTWAIT);
  ++testSocket::attempts;
#ifdef GROVA_PAIRED_ACCESS
  // The paired TLS 1.2 fixture can stall an alert regardless of the page size.
  if (testSocket::blockNextAlert && length && static_cast<const uint8_t*>(buffer)[0] == 21) {
    testSocket::blockNextAlert = false;
    errno = EAGAIN;
    return -1;
  }
#endif
  const auto hook = socket == 1 ? testSocket::onSend : socket == 3 ? testSocket::onThirdSend : nullptr;
  const int count = hook ? hook(length) : int(length);
  if (count > 0) {
    assert(size_t(count) <= length);
    auto& out = socket == 1 ? testSocket::sent : socket == 2 ? testSocket::secondSent : testSocket::thirdSent;
    out.append(static_cast<const char*>(buffer), size_t(count));
  }
  return count;
}
