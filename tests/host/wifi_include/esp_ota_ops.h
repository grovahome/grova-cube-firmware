#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

constexpr int ESP_OK = 0;
constexpr unsigned ESP_PARTITION_TYPE_APP = 0;
constexpr unsigned ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10;
constexpr unsigned ESP_PARTITION_SUBTYPE_APP_OTA_1 = 0x11;
struct esp_partition_t {
  unsigned subtype;
  size_t size;
  uint32_t address;
  unsigned type = ESP_PARTITION_TYPE_APP;
  bool encrypted = false;
};
namespace testOta {
inline esp_partition_t active{ESP_PARTITION_SUBTYPE_APP_OTA_0, 0x640000, 0x10000};
inline esp_partition_t slot{ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x640000, 0x650000};
inline std::vector<uint8_t> image;
inline std::vector<uint8_t> installed;
inline const char* digest = "";
inline bool available = true;
inline unsigned reads = 0, failRead = 0;
}
inline const esp_partition_t* esp_ota_get_running_partition() { return &testOta::active; }
inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) {
  return testOta::available ? &testOta::slot : nullptr;
}
inline int esp_partition_read(const esp_partition_t* slot, size_t offset, void* out, size_t size) {
  assert(slot == &testOta::active || (slot == &testOta::slot && offset >= 16));
  const auto& bytes = slot == &testOta::active ? testOta::installed : testOta::image;
  assert(size && size <= 512 && offset + size <= bytes.size());
  if (++testOta::reads == testOta::failRead) return -1;
  memcpy(out, bytes.data() + offset, size);
  return 0;
}
