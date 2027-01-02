#pragma once

#include <stddef.h>
#include <stdint.h>

namespace founderOperation {
// Each release generation bound one more input. Older records remain readable,
// but missing pins are never synthesized from the current configuration.
struct Intent {
  enum class Scope : uint8_t { Invalid, Pause, Legacy, Revision, Equipment, Timezone, Registry };
  constexpr Intent(Scope state = Scope::Invalid) : scope(state) {}
  Scope scope;
  uint32_t revision = 0, equipment = 0, timezone = 0, registry = 0;

  bool running() const { return scope >= Scope::Legacy; }
  bool hasRevision() const { return scope >= Scope::Revision; }
  bool hasEquipment() const { return scope >= Scope::Equipment; }
  bool hasTimezone() const { return scope >= Scope::Timezone; }
  bool hasRegistry() const { return scope >= Scope::Registry; }
};

// The NVS format is a sequence of 32-bit values and their bitwise inverses.
// The first two Run formats share a marker and differ only in record length.
struct Record {
  static constexpr uint32_t Pause = 0x50415553U;
  static constexpr uint32_t Run = 0x47525631U;
  static constexpr uint32_t RunEquipment = 0x47525632U;
  static constexpr uint32_t RunTimezone = 0x47525633U;
  static constexpr uint32_t RunRegistry = 0x47525634U;
  static constexpr size_t PairBytes = 2 * sizeof(uint32_t);
  uint32_t words[10]{};

  static bool accepts(size_t bytes) {
    return bytes >= PairBytes && bytes <= sizeof(words) && bytes % PairBytes == 0;
  }

  Intent decode(size_t bytes, uint32_t zoneCount) const {
    if (!accepts(bytes)) return {};
    const size_t pairs = bytes / PairBytes;
    for (size_t i = 0; i < pairs; ++i) {
      if (words[2 * i + 1] != ~words[2 * i]) return {};
    }
    using Scope = Intent::Scope;
    if (pairs == 1 && words[0] == Pause) return {Scope::Pause};
    constexpr uint32_t markers[] = {Run, Run, RunEquipment, RunTimezone, RunRegistry};
    constexpr Scope scopes[] = {Scope::Legacy, Scope::Revision, Scope::Equipment, Scope::Timezone, Scope::Registry};
    if (words[0] != markers[pairs - 1]) return {};
    Intent result{scopes[pairs - 1]};
    if (result.hasRevision()) result.revision = words[2];
    if (result.hasEquipment()) result.equipment = words[4];
    if (result.hasTimezone()) {
      if (words[6] >= zoneCount) return {};
      result.timezone = words[6];
    }
    if (result.hasRegistry()) result.registry = words[8];
    return result;
  }

  // New writes only use the compact Pause or a fully pinned Run.
  size_t encode(const Intent& intent) {
    if (intent.scope == Intent::Scope::Pause) {
      words[0] = Pause;
      words[1] = ~Pause;
      return PairBytes;
    }
    if (intent.scope != Intent::Scope::Registry) return 0;
    words[0] = RunRegistry;
    words[2] = intent.revision;
    words[4] = intent.equipment;
    words[6] = intent.timezone;
    words[8] = intent.registry;
    for (size_t i = 0; i < 10; i += 2) words[i + 1] = ~words[i];
    return sizeof(words);
  }
};
static_assert(sizeof(Record) == 40, "Operation record layout");
}  // namespace founderOperation
