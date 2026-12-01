#pragma once

#include <cstddef>
#include <cstring>

inline constexpr char fakeElfSha256[] =
    "1212121212121212121212121212121212121212121212121212121212121212";

inline int esp_ota_get_app_elf_sha256(char* destination, std::size_t size) {
  if (size < sizeof(fakeElfSha256)) return 0;
  std::memcpy(destination, fakeElfSha256, sizeof(fakeElfSha256));
  return sizeof(fakeElfSha256);
}
