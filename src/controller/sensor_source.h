#pragma once
#include <stdio.h>
#include <string.h>

#include "controller/devices.h"
#include "controller/sensor_catalog.h"

namespace founderDevices {
namespace catalog {
// Only the local cache can use a shorter source buffer. Stored rules and
// network IDs retain SourceIdBytes even when a build has only short model names.
constexpr size_t nameLength(const char* name) {
  return *name ? 1 + nameLength(name + 1) : 0;
}
constexpr size_t longer(size_t a, size_t b) { return a > b ? a : b; }
constexpr size_t longestName(unsigned n) {
  return n ? longer(nameLength(Candidates[n - 1].model.name), longestName(n - 1))
           : nameLength(catalog::Bmp280.name);
}
constexpr size_t LocalSourceBytes = longestName(CandidateCount) + sizeof("@root0/0xFF");
static_assert(LocalSourceBytes <= SourceIdBytes, "Sensor name exceeds the source ID contract");
static_assert(catalog::ChannelCount <= 10, "Update source formatting for two-digit channels");

inline void formatSource(const Model& model, int lane, uint8_t address, char (&source)[LocalSourceBytes]) {
  snprintf(source, sizeof(source), "%s@%s%d/0x%02X", model.name,
           lane < 0 ? "root" : "ch", lane < 0 ? 0 : lane, address);
}

// A saved binding can refer to a currently unplugged sensor. Validate the
// canonical identity from the catalogue without constructing a live device.
inline bool supportsPhysicalReference(SignalRef ref) {
  const char* suffix = ref.source ? strchr(ref.source, '@') : nullptr;
  if (!suffix) return false;
  int lane = -1;
  if (strncmp(suffix, "@root0/", 7)) {
    if (strncmp(suffix, "@ch", 3) || suffix[3] < '0' || suffix[3] >= '0' + ChannelCount ||
        suffix[4] != '/') return false;
    lane = suffix[3] - '0';
  }
  char source[LocalSourceBytes];
  for (const auto& candidate : Candidates) {
    const Model& model = candidate.type == BOSCH && !strncmp(ref.source, Bmp280.name, strlen(Bmp280.name))
                             ? Bmp280 : candidate.model;
    if (!model.supports(ref.quantity) || strncmp(ref.source, model.name, strlen(model.name))) continue;
    formatSource(model, lane, candidate.address, source);
    if (!strcmp(ref.source, source)) return true;
  }
  return false;
}
}  // namespace catalog
}  // namespace founderDevices
