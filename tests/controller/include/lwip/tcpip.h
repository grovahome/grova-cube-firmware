#pragma once

#include "dns.h"

using tcpip_callback_fn = void (*)(void*);

namespace testDns {
inline bool rejectPost = false, deferPost = false;
inline tcpip_callback_fn pending = nullptr;
inline void* pendingContext = nullptr;

inline void runQueued() {
  const auto callback = pending;
  pending = nullptr;
  callback(pendingContext);
}
}

inline err_t tcpip_try_callback(tcpip_callback_fn function, void* context) {
  if (testDns::rejectPost) return ERR_MEM;
  if (testDns::deferPost) {
    testDns::pending = function;
    testDns::pendingContext = context;
  } else {
    function(context);
  }
  return ERR_OK;
}
