#pragma once
#include <cstdint>
struct IPAddress {
    uint32_t raw = 0;
    IPAddress() = default;
    IPAddress(uint32_t value): raw(value) {}
    IPAddress(int a,int b,int c,int d): raw(uint32_t(a) | (uint32_t(b)<<8) | (uint32_t(c)<<16) | (uint32_t(d)<<24)) {}
    operator uint32_t() const { return raw; }
};
