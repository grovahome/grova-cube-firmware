#pragma once

#include <cassert>
#include <cstdint>
#include <string>

inline constexpr int MSG_DONTWAIT = 8;

namespace testSocket {
inline std::string sent, secondSent, thirdSent;
inline unsigned attempts = 0;
inline int (*onThirdSend)(size_t length) = nullptr;
inline int (*onSend)(size_t length) = nullptr;
}

inline int lwip_send(int socket, const void* buffer, size_t length, int flags) {
  assert((socket >= 1 && socket <= 3) && flags == MSG_DONTWAIT);
  ++testSocket::attempts;
  const auto hook = socket == 1 ? testSocket::onSend : socket == 3 ? testSocket::onThirdSend : nullptr;
  const int count = hook ? hook(length) : int(length);
  if (count > 0) {
    assert(size_t(count) <= length);
    auto& out = socket == 1 ? testSocket::sent : socket == 2 ? testSocket::secondSent : testSocket::thirdSent;
    out.append(static_cast<const char*>(buffer), size_t(count));
  }
  return count;
}
