#pragma once
#include <cstddef>
#include <cstdint>
struct esp_chip_info_t { uint16_t full_revision; };
inline void esp_chip_info(esp_chip_info_t* chip) { chip->full_revision = 103; }
inline void esp_fill_random(void* output, size_t count) {
  static uint8_t value = 0;
  for (size_t i = 0; i < count; ++i) static_cast<uint8_t*>(output)[i] = value++;
}
