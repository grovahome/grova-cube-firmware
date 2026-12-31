#pragma once
#include <cstdint>

struct esp_partition_pos_t { uint32_t offset, size; };
struct esp_image_metadata_t { uint32_t image_len; };
inline unsigned metadataReads = 0;
inline uint32_t metadataBytes = 2800000;
inline int metadataResult = 0;

inline int esp_image_get_metadata(const esp_partition_pos_t*, esp_image_metadata_t* metadata) {
  ++metadataReads;
  metadata->image_len = metadataBytes;
  return metadataResult;
}
