#pragma once

#include <cassert>
#include <cstdint>
#include <string>

inline constexpr int MSG_DONTWAIT = 8;

namespace testSocket {
inline std::string sent, secondSent;
inline unsigned attempts = 0;
inline int (*onSend)(size_t length) = nullptr;
}

inline int lwip_send(int socket, const void* buffer, size_t length, int flags) {
  assert((socket == 1 || socket == 2) && flags == MSG_DONTWAIT);
  ++testSocket::attempts;
  const int count = socket == 1 && testSocket::onSend ? testSocket::onSend(length) : int(length);
  if (count > 0) {
    assert(size_t(count) <= length);
    (socket == 1 ? testSocket::sent : testSocket::secondSent).append(static_cast<const char*>(buffer), size_t(count));
  }
  return count;
}
