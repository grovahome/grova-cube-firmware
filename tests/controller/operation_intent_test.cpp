#include <cassert>
#include <cstdio>
#include <cstring>

#include "controller/operation_intent.h"

using founderOperation::Intent;
using founderOperation::Record;
using Scope = Intent::Scope;

static constexpr uint32_t Zones = 3;

static void rejectDamaged(const Record& original, size_t bytes) {
  for (size_t word = 0; word < bytes / sizeof(uint32_t); ++word) {
    for (unsigned bit = 0; bit < 32; ++bit) {
      auto damaged = original;
      damaged.words[word] ^= uint32_t(1) << bit;
      assert(damaged.decode(bytes, Zones).scope == Scope::Invalid);
    }
  }
}

int main() {
  // These fixtures deliberately do not use the encoder's marker constants.
  Record pause;
  assert(pause.encode(Intent(Scope::Pause)) == 8);
  assert(pause.words[0] == 0x50415553u && pause.words[1] == ~0x50415553u);
  assert(pause.decode(8, Zones).scope == Scope::Pause);
  rejectDamaged(pause, 8);

  Intent run(Scope::Registry);
  run.revision = 7;
  run.equipment = 0;
  run.timezone = Zones - 1;
  run.registry = UINT32_MAX;
  Record current;
  const uint32_t expected[] = {0x47525634u, ~0x47525634u, 7u, ~7u, 0u, UINT32_MAX,
                               2u, ~2u, UINT32_MAX, 0u};
  assert(current.encode(run) == sizeof(expected));
  assert(!memcmp(current.words, expected, sizeof(expected)));

  const uint32_t markers[] = {0x47525631u, 0x47525631u, 0x47525632u, 0x47525633u, 0x47525634u};
  for (size_t n = 0; n < 5; ++n) {
    auto sample = current;
    sample.words[0] = markers[n];
    sample.words[1] = ~markers[n];
    const size_t bytes = (n + 1) * 8;
    const auto value = sample.decode(bytes, Zones);
    assert(value.running() && value.hasRevision() == (n >= 1) && value.hasEquipment() == (n >= 2));
    assert(value.hasTimezone() == (n >= 3) && value.hasRegistry() == (n == 4));
    assert(value.revision == (n ? 7u : 0u) && value.timezone == (n >= 3 ? 2u : 0u));
    assert(value.registry == (n == 4 ? UINT32_MAX : 0u));
    rejectDamaged(sample, bytes);
    if (n < 4) assert(sample.encode(value) == 0);
    if (n >= 3) assert(sample.decode(bytes, Zones - 1).scope == Scope::Invalid);
    for (size_t length = 0; length <= 48; ++length) {
      const bool sharedMarker = n < 2 && (length == 8 || length == 16);
      assert(sample.decode(length, Zones).running() == (sharedMarker || length == bytes));
    }
    sample.words[0] = 0x50415553u;
    sample.words[1] = ~sample.words[0];
    if (n) assert(sample.decode(bytes, Zones).scope == Scope::Invalid);
  }
  puts("Pause and five Run layouts, invalid lengths, bit faults and timezone bounds passed");
}
