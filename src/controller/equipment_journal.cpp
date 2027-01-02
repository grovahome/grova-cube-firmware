#include "controller/equipment_journal.h"

#include "controller/equipment_values.h"
#include "controller/storage_checksum.h"

namespace founderEquipment {

uint32_t eventChecksum(const Ledger& ledger) {
  return founderStorage::bytesChecksum(&ledger, offsetof(Ledger, checksum));
}

bool validEventLedger(const Ledger& saved) {
  if (saved.schema != 1 || saved.next >= 16 || saved.checksum != eventChecksum(saved)) return false;
  // Before the first wrap only a contiguous prefix is occupied. The writer
  // zeroes each slot before copying an ID, including the unused suffix.
  unsigned used = 0;
  for (unsigned i = 0; i < 16; ++i) {
    const auto& action = saved.actions[i];
    const auto& id = action.id;
    if (id[sizeof(id) - 1] || action.slot >= Count) return false;
    const size_t length = strlen(id);
    for (size_t n = length + 1; n < sizeof(id); ++n) {
      if (id[n]) return false;
    }
    if (!length) {
      if (action.slot) return false;
      continue;
    }
    if (i != used || !cleanText(id, sizeof(id) - 1)) return false;
    for (unsigned prior = 0; prior < used; ++prior) {
      const auto& other = saved.actions[prior];
      if (action.slot == other.slot && !strcmp(id, other.id)) return false;
    }
    ++used;
  }
  return used == 16 || saved.next == used;
}

const char* runStateName(uint32_t state) {
  static const char* names[] = {
      "NONE",         "RESERVED", "STARTED",        "COMPLETED",  "INTERRUPTED_UNKNOWN",
      "START_FAILED", "SKIPPED",  "LEGACY_UNKNOWN", "INTERRUPTED"};
  return state <= unsigned(RunState::Interrupted) ? names[state] : "INVALID";
}

static bool validRunRecord(const RunRecord& r, uint32_t token) {
  if (r.state > unsigned(RunState::Interrupted) || r.token != token || r.name[39] != 0 ||
      r.output >= 3 || r.requestedMs > 10000 || r.elapsedMs > r.requestedMs) return false;
  const auto state = static_cast<RunState>(r.state);
  if (state == RunState::None || state == RunState::LegacyUnknown) {
    // An unused slot is empty. Migration adds only the schema 1 token and state.
    if (r.requestedMs || r.elapsedMs || r.commandStartedAt || r.recordedAt || r.output) return false;
    for (char c : r.name) if (c) return false;
    return state == RunState::None ? token == 0 : validPlanToken(token);
  }
  if (!validPlanToken(token)) return false;
  // A real reservation always records the calendar epoch. Zero would bypass sensor cooldown.
  // The writer only advances recordedAt, including after a backward clock correction.
  if (!r.requestedMs || !r.recordedAt || r.recordedAt < r.commandStartedAt) return false;
  // Only finishRun records a duration. Recovery can observe a reservation
  // either before or after the start was persisted, never a partial duration.
  switch (state) {
    case RunState::Reserved:
    case RunState::Skipped:
    case RunState::StartFailed:
      return !r.commandStartedAt && !r.elapsedMs;
    case RunState::Started:
      return r.commandStartedAt && !r.elapsedMs;
    case RunState::InterruptedUnknown:
      return !r.elapsedMs;
    case RunState::Interrupted:
      return r.commandStartedAt != 0;
    case RunState::Completed:
      return r.commandStartedAt && r.elapsedMs == r.requestedMs;
    default:
      return false;
  }
}

static uint32_t planChecksum(const PlanLedger& l) {
  return founderStorage::bytesChecksum(&l, offsetof(PlanLedger, checksum));
}

static uint32_t extendedPlanChecksum(const PlanLedger& l) {
  return founderStorage::bytesChecksum(&l, offsetof(PlanLedger, extendedChecksum));
}

bool migratePlanLedger(const LegacyPlanLedger& old, PlanLedger& next) {
  if (old.schema != 1 ||
      old.checksum != founderStorage::bytesChecksum(&old, offsetof(LegacyPlanLedger, checksum))) return false;
  for (auto token : old.token) {
    if (token && !validPlanToken(token)) return false;
  }
  next = PlanLedger{};
  for (unsigned i = 0; i < Count; ++i) {
    next.token[i] = old.token[i];
    next.last[i].token = old.token[i];
    if (old.token[i]) next.last[i].state = unsigned(RunState::LegacyUnknown);
  }
  return true;
}

bool validPlanLedger(const PlanLedger& saved, size_t length) {
  if (saved.checksum != planChecksum(saved)) return false;
  for (unsigned i = 0; i < Count; ++i) {
    if (!validRunRecord(saved.last[i], saved.token[i])) return false;
  }
  if (length == SlotLedgerSize) return saved.schema == 2;
  if (length != sizeof(saved) || saved.schema != 3 || saved.extendedChecksum != extendedPlanChecksum(saved)) return false;
  bool present = false;
  for (const auto& guard : saved.displaced) {
    if (!guard.token && !guard.recordedAt) continue;
    if (!validPlanToken(guard.token) || !guard.recordedAt) return false;
    present = true;
  }
  return present;
}

PulseGuard portGuard(const PlanLedger& ledger, unsigned output) {
  PulseGuard guard;
  if (output >= 3) return guard;
  guard = ledger.displaced[output];
  for (const auto& r : ledger.last) {
    // Empty and migrated records have no physical identity.
    if (r.recordedAt && r.output == output) guard.include(r.token, r.recordedAt);
  }
  return guard;
}

size_t preparePlanLedger(const PlanLedger& previous, PlanLedger& next) {
  // Reusing a slot for a different pump can erase the only record for
  // its old port. Carry both maxima in the same verified write until
  // another slot record covers them, even across a clock correction.
  next.schema = 2;
  for (unsigned p = 0; p < 3; ++p) {
    const auto before = portGuard(previous, p);
    next.displaced[p] = {};
    const auto after = portGuard(next, p);
    if (before.token > after.token || before.recordedAt > after.recordedAt) {
      next.displaced[p] = before;
      next.schema = 3;
    }
  }
  next.checksum = planChecksum(next);
  next.extendedChecksum = next.schema == 3 ? extendedPlanChecksum(next) : 0;
  return next.schema == 3 ? sizeof(next) : SlotLedgerSize;
}
}  // namespace founderEquipment
