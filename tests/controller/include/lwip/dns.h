#pragma once

#include <cstdint>
#include <string>

using err_t = int;
inline constexpr err_t ERR_OK = 0, ERR_INPROGRESS = -1, ERR_MEM = -2;
inline constexpr uint8_t LWIP_DNS_ADDRTYPE_IPV4 = 0;
struct ip_addr_t { uint32_t address; };
inline bool IP_IS_V4(const ip_addr_t*) { return true; }
inline const ip_addr_t* ip_2_ip4(const ip_addr_t* address) { return address; }
inline uint32_t ip4_addr_get_u32(const ip_addr_t* address) { return address->address; }
using dns_found_callback = void (*)(const char*, const ip_addr_t*, void*);

namespace testDns {
inline std::string host;
inline unsigned queries = 0;
inline bool deferLookup = false;
inline ip_addr_t resolved{0x0201a8c0};
inline dns_found_callback reply = nullptr;
inline void* replyContext = nullptr;

inline void answer(const ip_addr_t* address) {
  const auto callback = reply;
  reply = nullptr;
  callback(host.c_str(), address, replyContext);
}
}

inline err_t dns_gethostbyname_addrtype(const char* host, ip_addr_t* address,
                                      dns_found_callback callback, void* context, uint8_t) {
  ++testDns::queries;
  testDns::host = host;
  if (testDns::deferLookup) {
    testDns::reply = callback;
    testDns::replyContext = context;
    return ERR_INPROGRESS;
  }
  *address = testDns::resolved;
  return ERR_OK;
}
