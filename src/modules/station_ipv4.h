#pragma once
#include <stdint.h>

namespace stationIpv4 {
// Octets are stored most significant first, independent of the network driver.
struct Settings {
  uint32_t address, gateway, mask, dns;
};

inline bool parse(const char* text, uint32_t& value) {
  if (!text) return false;
  uint32_t parsed = 0;
  for (unsigned octet = 0; octet < 4; ++octet) {
    if (*text < '0' || *text > '9') return false;
    if (*text == '0' && text[1] >= '0' && text[1] <= '9') return false;
    unsigned part = 0;
    do {
      part = 10 * part + (*text++ - '0');
      if (part > 255) return false;
    } while (*text >= '0' && *text <= '9');
    parsed = (parsed << 8) | part;
    if (octet != 3) {
      if (*text != '.') return false;
      ++text;
    }
  }
  if (*text) return false;
  value = parsed;
  return true;
}

inline bool valid(const Settings& config) {
  const uint32_t address = config.address, mask = config.mask, gateway = config.gateway;
  const uint32_t hosts = ~mask;
  if (!mask || hosts < 3 || (hosts & (hosts + 1)) != 0) return false;
  const uint32_t network = address & mask, broadcast = network | hosts;
  // Keep the entire subnet private and separate from the recovery AP.
  if (!((network >= 0x0a000000 && broadcast <= 0x0affffff) ||
        (network >= 0xac100000 && broadcast <= 0xac1fffff) ||
        (network >= 0xc0a80000 && broadcast <= 0xc0a8ffff))) return false;
  if (network <= 0xc0a804ff && broadcast >= 0xc0a80400) return false;
  if (address == network || address == broadcast || gateway == address ||
      gateway <= network || gateway >= broadcast) return false;
  const uint32_t dns = config.dns;
  return (dns >> 24) != 0 && (dns >> 24) != 127 && (dns >> 24) < 224 &&
         (dns >> 16) != 0xa9fe && (dns >> 8) != 0xc0a804 &&
         dns != network && dns != broadcast && dns != address;
}

inline bool parseSettings(const char* address, const char* gateway, const char* mask,
                          const char* dns, Settings& result) {
  Settings next{};
  if (!parse(address, next.address) || !parse(gateway, next.gateway) ||
      !parse(mask, next.mask) || !parse(dns, next.dns) || !valid(next)) return false;
  result = next;
  return true;
}
}  // namespace stationIpv4
