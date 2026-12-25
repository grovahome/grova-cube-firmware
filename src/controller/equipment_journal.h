#pragma once

#include <algorithm>
#include <stddef.h>
#include <stdint.h>

#include "controller/device_profiles.h"

namespace founderEquipment {
// On-flash layouts. Schema 2 ends before the displaced port guards.

struct Action {
  char id[48];
  uint8_t slot;
};
struct Ledger {
  uint32_t schema;
  uint32_t next;
  Action actions[16];
  uint32_t checksum;
};

enum class RunState : uint32_t {
  None,
  Reserved,
  Started,
  Completed,
  InterruptedUnknown,
  StartFailed,
  Skipped,
  LegacyUnknown,
  Interrupted
};

struct RunRecord {
  uint32_t token = 0, state = 0, requestedMs = 0, elapsedMs = 0;
  uint32_t commandStartedAt = 0, recordedAt = 0, output = 0;
  char name[40] = {};
};

struct LegacyPlanLedger {
  uint32_t schema = 1, token[Count] = {}, checksum = 0;
};

struct PulseGuard {
  uint32_t token = 0, recordedAt = 0;
  void include(uint32_t minute, uint32_t epoch) {
    token = std::max(token, minute);
    recordedAt = std::max(recordedAt, epoch);
  }
};

struct PlanLedger {
  uint32_t schema = 2, token[Count] = {};
  RunRecord last[Count];
  uint32_t checksum = 0;
  // Only schema 3 has this tail. Keep schema 2 while the slot records
  // themselves carry every physical port's high-water marks.
  PulseGuard displaced[3];
  uint32_t extendedChecksum = 0;
};
constexpr size_t SlotLedgerSize = offsetof(PlanLedger, displaced);

uint32_t eventChecksum(const Ledger& ledger);
bool validEventLedger(const Ledger& saved);
bool migratePlanLedger(const LegacyPlanLedger& old, PlanLedger& next);
bool validPlanLedger(const PlanLedger& saved, size_t length);
PulseGuard portGuard(const PlanLedger& ledger, unsigned output);
// Carry forward the physical cooldown guards and return the exact length to persist.
size_t preparePlanLedger(const PlanLedger& previous, PlanLedger& next);
const char* runStateName(uint32_t state);
}  // namespace founderEquipment
