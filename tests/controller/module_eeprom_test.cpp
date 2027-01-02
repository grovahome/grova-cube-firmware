#include "controller/module_eeprom.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace founderModules;
using Image = std::array<uint8_t, SlotBytes>;

// Synthetic encoding vectors only. None of these values is a calibration.
static ModuleRecord sample(ModuleType type, uint32_t generation = 1) {
  ModuleRecord r{};
  r.type = type;
  r.hardware = 2;
  r.serial = 0x0102030405060708ULL;
  r.generation = generation;
  r.hasChip = type == ModuleType::Climate || type == ModuleType::Co2;
  r.chip = type == ModuleType::Co2 ? 0x1234a1b2c3d4ULL : 0xa1b2c3d4;
  if (type == ModuleType::Soil) {
    r.hasProfile = true;
    r.profile = {"Fixture \xc3\xa4", 7, 15, false, {-1, 2, 11, 100}, {1, 12, 8, 90}, {0, 1, 3, 31}};
  }
  return r;
}

static Image image(const ModuleRecord& record) {
  Image out;
  out.fill(0xff);
  assert(encodeSlot(out.data(), out.size(), record));
  return out;
}

static IdPage identity(const ModuleRecord& record) {
  uint8_t page[PageBytes];
  assert(encodeIdPage(page, sizeof(page), record));
  const auto id = parseIdPage(page, sizeof(page));
  assert(id.valid());
  return id;
}

static Slot readImage(const Image& source, const IdPage& id = identity(sample(ModuleType::Soil))) {
  const size_t used = slotReadSize(source.data(), PageBytes);
  assert(used >= HeaderBytes && used <= SlotBytes);
  return parseSlot(source.data(), used, id);
}

static void seal(Image& source, size_t length) {
  detail::putLE(source.data() + 6, length, 2);
  detail::putLE(source.data() + 24, detail::checksum(source.data(), length), 4);
}

static void expectBad(const Slot& slot, const char* expected) {
  assert(!slot.valid() && !strcmp(slot.status(), expected));
  assert(!slot.record.serial && !slot.record.hasProfile && !slot.record.hasChip);
}

static void identificationPage() {
  using Page = std::array<uint8_t, PageBytes>;
  const Page golden = {
      'G','V','I','D', 1,1,2,0, 8,7,6,5,4,3,2,1,
      0,0,0,0, 0,0,0,0, 0,0,0,0, 0x22,0xd3,0x73,0x7f};
  auto bad = [](const IdPage& id, const char* reason) {
    assert(!id.valid() && !id.hardware && !id.serial && !uint8_t(id.type));
    assert(!id.hasChip && !id.chip && !id.checksum);
    assert(!strcmp(id.status(), reason));
  };
  Page page{};
  bad(IdPage{}, "unread");
  bad(parseIdPage(nullptr, PageBytes), "invalid");
  bad(parseIdPage(page.data(), page.size()), "invalid");
  page.fill(0xff);
  bad(parseIdPage(page.data(), page.size()), "blank");
  page.back() = 0;
  bad(parseIdPage(page.data(), page.size()), "invalid");
  auto record = sample(ModuleType::Soil);
  assert(!encodeIdPage(nullptr, PageBytes, record));
  for (size_t n = 0; n <= 33; ++n) {
    if (n == PageBytes) continue;
    assert(!encodeIdPage(page.data(), n, record));
    bad(parseIdPage(golden.data(), n), "invalid");
  }
  for (unsigned type = 1; type <= 7; ++type) {
    record = sample(ModuleType(type));
    assert(encodeIdPage(page.data(), page.size(), record));
    if (type == 1) assert(page == golden);
    const auto id = parseIdPage(page.data(), page.size());
    assert(id.valid() && !strcmp(id.status(), "valid"));
    assert(id.hardware == record.hardware && id.type == record.type && id.serial == record.serial);
    assert(id.hasChip == record.hasChip && id.chip == (record.hasChip ? record.chip : 0));
    assert(page[16] == (type == 2 ? 4 : type == 3 ? 6 : 0));
    const auto first = page;
    record.generation++;
    record.hasProfile = false;
    assert(encodeIdPage(page.data(), page.size(), record) && page == first);
    if (record.hasChip) {
      record.hasChip = false;
      assert(encodeIdPage(page.data(), page.size(), record) && page != first);
      assert(!parseIdPage(page.data(), page.size()).hasChip);
    }
  }
  for (size_t i = 0; i < PageBytes; ++i) {
    for (unsigned bit = 0; bit < 8; ++bit) {
      page = golden;
      page[i] ^= uint8_t(1u << bit);
      bad(parseIdPage(page.data(), page.size()), i < 4 ? "invalid" : "crc_error");
    }
  }
  for (unsigned i : {4, 5, 6, 8, 16, 27}) {
    page = golden;
    if (i == 8) memset(page.data() + i, 0, 8);
    else page[i] = i == 6 ? 0 : 0xff;
    detail::putLE(page.data() + 28, ~detail::crcUpdate(UINT32_MAX, page.data(), 28), 4);
    bad(parseIdPage(page.data(), page.size()), i == 4 ? "unsupported_version" : "invalid");
  }
  record.serial = 0;
  assert(!encodeIdPage(page.data(), page.size(), record));
  record.serial = UINT64_MAX;
  assert(!encodeIdPage(page.data(), page.size(), record));
}

static void framing() {
  // Independent fixed bytes pin integer order, TLV length, CRC coverage and the marker.
  const uint8_t climate[] = {
      'G','V','C','L', 1,0,32,0, 0xf2,0xf0,0xeb,0x26, 0x78,0x56,0x34,0x12,
      0,0,0,0,0,0,0,0, 0x66,0x91,0x04,0x1b, 'D','O','N','E'};
  const auto r02 = sample(ModuleType::Climate, 0x12345678);
  const auto golden = image(r02);
  assert(!memcmp(climate, golden.data(), sizeof(climate)));
  assert(slotReadSize(golden.data(), 32) == sizeof(climate));
  const auto decoded = readImage(golden, identity(r02));
  assert(decoded.valid() && decoded.record.chip == 0xa1b2c3d4);
  assert(decoded.record.serial == 0x0102030405060708ULL && !decoded.record.hasProfile);
  assert(decoded.record.generation == 0x12345678 && decoded.record.hardware == 2);
  assert(slotReadSize(nullptr, 0) == HeaderBytes);
  expectBad(parseSlot(nullptr, SlotBytes, IdPage{}), "truncated");
  expectBad(Slot{}, "unread");
  Image blank;
  blank.fill(0xff);
  expectBad(readImage(blank, IdPage{}), "blank");
  const auto blankId = parseIdPage(blank.data(), PageBytes);
  expectBad(readImage(blank, blankId), "blank");
  expectBad(readImage(golden, blankId), "identity_conflict");
  blank[31] = 0;
  expectBad(readImage(blank), "bad_magic");
  expectBad(readImage(Image{}), "bad_magic");
  for (unsigned id = 1; id <= 7; ++id) {
    const auto r = sample(ModuleType(id));
    auto bytes = image(r);
    const size_t used = slotReadSize(bytes.data(), HeaderBytes);
    const auto board = identity(r);
    const auto parsed = parseSlot(bytes.data(), bytes.size(), board);
    assert(parsed.valid() && parsed.record.type == r.type);
    assert(parsed.record.hasChip == r.hasChip && (!r.hasChip || parsed.record.chip == r.chip));
    assert(parsed.record.hasProfile == r.hasProfile);
    assert(used == (id == 1 ? 90 : 32));
    for (size_t i = 0; i < used; ++i) {
      expectBad(parseSlot(bytes.data(), i, board), "truncated");
      assert(!encodeSlot(blank.data(), i, r));
      for (unsigned bit = 0; bit < 8; ++bit) {
        bytes[i] ^= uint8_t(1u << bit);
        assert(!readImage(bytes, board).valid());
        bytes[i] ^= uint8_t(1u << bit);
      }
    }
    bytes[used] ^= 1;
    assert(readImage(bytes, board).valid());
  }
  auto invalid = golden;
  for (unsigned length : {0u, 31u, 2049u, 65535u}) {
    detail::putLE(invalid.data() + 6, length, 2);
    assert(slotReadSize(invalid.data(), 32) == HeaderBytes);
    expectBad(readImage(invalid), "bad_length");
  }
}

static void semanticValidation() {
  const auto soil = sample(ModuleType::Soil);
  const auto source = image(soil);
  const Slot slot = readImage(source);
  assert(slot.valid() && slot.record.hasProfile);
  const auto& profile = slot.record.profile;
  assert(!strcmp(profile.substrate, soil.profile.substrate) && profile.mask == 15 && profile.revision == 7);
  for (unsigned i = 0; i < 4; ++i) {
    assert(profile.capdac[i] == soil.profile.capdac[i]);
    assert(profile.dry[i] == soil.profile.dry[i] && profile.wet[i] == soil.profile.wet[i]);
  }
  Image bytes;
  auto bad = [&](ModuleRecord r) { assert(!encodeSlot(bytes.data(), bytes.size(), r)); };
  auto r = soil;
  r.hardware = 0; bad(r);
  r = soil; r.serial = UINT64_MAX; bad(r);
  r = soil; r.serial = 0; bad(r);
  r = soil; r.hasChip = true; bad(r);
  r = sample(ModuleType::Climate); r.chip = 1ULL << 32; bad(r);
  r = sample(ModuleType::Co2); r.chip = 1ULL << 48; bad(r);
  r = soil; r.type = ModuleType::Light; bad(r);
  r = soil; r.profile.mask = 0x10; bad(r);
  r = soil; r.profile.mask = 0; bad(r);
  r = soil; r.profile.revision = 0; bad(r);
  r = soil; r.profile.capdac[3] = 32; bad(r);
  r = soil; r.profile.dry[2] = r.profile.wet[2]; bad(r);
  for (float value : {NAN, INFINITY, -INFINITY, -15.f, 15.f}) {
    r = soil; r.profile.dry[0] = value; bad(r);
  }
  for (const char* text : {"", "  ", " \xc2\xa0\xe2\x80\x89", "\x01", "\x7f", "\xc2\x80", "\xc0\x80", "\xe0\x80\x80",
                           "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xc2", "\xf0\x90\x90\x7f"}) {
    r = soil; strcpy(r.profile.substrate, text); bad(r);
  }
  r = soil;
  strcpy(r.profile.substrate, "A \xe2\x98\x80 \xf0\x9f\x8c\xb1");
  assert(!strcmp(readImage(image(r)).record.profile.substrate, r.profile.substrate));
  memset(r.profile.substrate, 'a', sizeof(r.profile.substrate));
  bad(r);
  r.profile.substrate[32] = 0;
  r.profile.mask = 0x07;
  r.profile.dry[3] = r.profile.wet[3] = 0;
  assert(encodeSlot(bytes.data(), bytes.size(), r) == 112);
  assert(strlen(readImage(bytes).record.profile.substrate) == 32);
  bytes[81] = 0;
  seal(bytes, 112);
  expectBad(readImage(bytes), "invalid_record");
  r.hasProfile = false;
  assert(encodeSlot(bytes.data(), bytes.size(), r) == HeaderBytes && !readImage(bytes).record.hasProfile);
}

static void factoryProvenance() {
  auto record = sample(ModuleType::Soil);
  const auto id = identity(record);
  const auto legacy = image(record);
  const Slot previous = readImage(legacy);
  // Pin the .564 fixture's original payload and zero reserved bytes via CRC.
  assert(legacy[38] == 0 && legacy[39] == 0 && previous.checksum == 0x22e5a681u);
  assert(previous.valid() && previous.record.hasProfile && !previous.record.profile.factory);
  record.profile.factory = true;
  const auto factory = image(record);
  const Slot decoded = readImage(factory);
  assert(factory[38] == 1 && factory[39] == 0 && decoded.checksum == 0x4b295a8cu);
  assert(decoded.valid() && decoded.record.profile.factory && identity(record).checksum == id.checksum);
  auto changed = factory;
  changed[38] = 0;
  expectBad(readImage(changed), "crc_error");
  seal(changed, 90);
  assert(changed == legacy && !readImage(changed).record.profile.factory);
  for (unsigned bit = 1; bit < 16; ++bit) {
    changed = factory;
    changed[38 + bit / 8] |= uint8_t(1u << (bit % 8));
    seal(changed, 90);
    expectBad(readImage(changed), "unsupported_field");
    expectBad(chooseSlot(previous, readImage(changed)), "unsupported_field");
  }
  // A normal update cannot remove the designated factory baseline.
  record.profile.factory = false;
  ++record.generation;
  assert(!encodeSlot(changed.data(), changed.size(), record, factory.data(), factory.size()));
  record.profile.factory = true;
  ++record.profile.revision;
  assert(!encodeSlot(changed.data(), changed.size(), record, factory.data(), factory.size()));
}

static void profileSets() {
  auto record = sample(ModuleType::Soil);
  const auto id = identity(record);
  SoilProfile users[3] = {record.profile, record.profile, record.profile};
  users[0].revision = 11;
  users[1].revision = 40;
  users[2].revision = 12;
  users[1].mask = 3;
  users[2].substrate[0] = 'U';
  record.profile.factory = true;
  const auto baseline = image(record);
  ++record.generation;
  Image full{};
  auto write = [&](size_t count) {
    return encodeSlot(full.data(), full.size(), record, baseline.data(), baseline.size(), users, count);
  };
  assert(!write(MaxProfiles));
  assert(!encodeSlot(full.data(), full.size(), record, nullptr, 0, nullptr, 1));
  for (size_t n = 0; n < MaxProfiles; ++n) {
    const size_t used = write(n);
    assert(used == 90 + 58 * n);
    SoilProfile extras[3]{};
    const auto slot = parseSlot(full.data(), used, id, extras);
    assert(slot.valid() && slot.record.profile.factory && slot.profileCount == n + 1);
    assert(slot.maxRevision == (n >= 2 ? 40 : n ? 11 : 7));
    assert(readImage(full).maxRevision == slot.maxRevision);
    for (size_t j = 0; j < n; ++j) {
      assert(!extras[j].factory && extras[j].revision == users[j].revision);
      assert(extras[j].mask == users[j].mask && !strcmp(extras[j].substrate, users[j].substrate));
    }
    assert(chooseSlot(readImage(baseline), slot).profileCount == n + 1);
  }
  assert(full[90] == 3 && full[91] == 0x80);
  const uint8_t optional[] = {0x23, 0, 1, 0, 0x42};
  memcpy(full.data() + 264, optional, sizeof(optional));
  seal(full, 269);
  Image next;
  ++record.generation;
  assert(!encodeSlot(next.data(), next.size(), record, full.data(), 269));
  assert(encodeSlot(next.data(), next.size(), record, full.data(), 269, users, 3) == 269);
  assert(!memcmp(next.data() + 264, optional, sizeof(optional)));
  assert(readImage(next).profileCount == 4);
  for (unsigned offset : {32, 90, 96, 98, 156}) {
    auto damaged = full;
    if (offset == 98 || offset == 156) damaged[offset] = 7;  // repeated revision
    else damaged[offset] ^= 1;  // missing, duplicate primary or extra factory
    expectBad(readImage(damaged), "crc_error");
    seal(damaged, 269);
    expectBad(chooseSlot(readImage(baseline), readImage(damaged)), "invalid_record");
  }
  memcpy(next.data() + 269, full.data() + 90, 58);
  next[277] = 13;
  seal(next, 327);
  expectBad(readImage(next), "invalid_record");
  users[2].factory = true;
  assert(!write(3));
  users[2].factory = false;
  users[2].revision = users[1].revision;
  assert(!write(3));
  record.profile.factory = false;
  assert(encodeSlot(next.data(), next.size(), record, nullptr, 0, users, 2));
  assert(!readImage(next).record.profile.factory && readImage(next).profileCount == 3);
  record.hasProfile = false;
  assert(!encodeSlot(next.data(), next.size(), record, nullptr, 0, users, 1));
}

static void compatibility() {
  const auto record = sample(ModuleType::Soil);
  const auto base = image(record);
  const auto active = readImage(base);
  auto conflict = [&](Image bytes, size_t used, const char* reason) {
    seal(bytes, used);
    const Slot slot = readImage(bytes);
    expectBad(slot, reason);
    expectBad(chooseSlot(slot, active), reason);
    expectBad(chooseSlot(active, slot), reason);
  };
  Image test = base;
  test[4] = 2; conflict(test, 90, "unsupported_version");
  test = base; test[5] = 255; conflict(test, 90, "unsupported_field");
  test = base; test[11] ^= 1; conflict(test, 90, "identity_conflict");
  test = base; test[16] = 1; conflict(test, 90, "unsupported_field");
  test = base; test[32] = 1; conflict(test, 90, "unsupported_field");
  test = base; test[34] = 0xff; conflict(test, 40, "invalid_record");
  test = base; test[34] = 0; conflict(test, 36, "invalid_record");
  for (unsigned i : {1, 2, 3}) conflict(base, 90 + i, "invalid_record");
  test = image(sample(ModuleType::Soil));
  test[36] = 2; conflict(test, 90, "unsupported_field");
  test[36] = 1;
  memcpy(test.data() + 90, test.data() + 32, 58);
  conflict(test, 148, "invalid_record");

  // Two opaque tags before the profile, one zero-length tag and one unaligned value.
  test = base;
  const uint8_t opaque[] = {0x10,0,0,0, 0x22,0,3,0, 0x88,0x99,0xaa};
  memcpy(test.data() + 32, opaque, sizeof(opaque));
  memcpy(test.data() + 43, base.data() + 32, 58);
  seal(test, 101);
  assert(readImage(test).record.hasProfile);
  Image next;
  auto update = record;
  ++update.generation;
  assert(encodeSlot(next.data(), next.size(), update, test.data(), 101) == 101);
  assert(!memcmp(next.data() + 90, opaque, sizeof(opaque)));
  assert(readImage(next).record.generation == 2);
  assert(!encodeSlot(test.data(), test.size(), update, test.data(), 101));
  assert(!encodeSlot(next.data(), 100, update, test.data(), 101));
  ++update.serial;
  assert(!encodeSlot(next.data(), next.size(), update, test.data(), 101));
  test[46] ^= 1;
  assert(!encodeSlot(next.data(), next.size(), record, test.data(), 101));
}

static void selection() {
  const auto r = sample(ModuleType::Soil, UINT32_MAX);
  const auto old = readImage(image(r));
  auto newer = r;
  newer.generation = 0;
  const auto fresh = readImage(image(newer));
  assert(chooseSlot(old, fresh).record.generation == 0);
  assert(chooseSlot(fresh, old).record.generation == 0);
  assert(chooseSlot(old, old).valid());
  newer.generation = 0x7fffffffu;
  expectBad(chooseSlot(old, readImage(image(newer))), "generation_conflict");
  newer.generation = UINT32_MAX;
  ++newer.profile.revision;
  expectBad(chooseSlot(old, readImage(image(newer))), "generation_conflict");
  ++newer.serial;
  expectBad(readImage(image(r), identity(newer)), "identity_conflict");
  expectBad(readImage(image(r), IdPage{}), "identity_conflict");
  expectBad(chooseSlot(old, readImage(image(newer), identity(newer))), "identity_conflict");
  newer = r; ++newer.hardware;
  expectBad(chooseSlot(old, readImage(image(newer))), "identity_conflict");
  newer = sample(ModuleType::Climate);
  const auto climateImage = image(newer);
  const auto climate = readImage(climateImage, identity(newer));
  assert(climate.valid());
  expectBad(chooseSlot(old, climate), "identity_conflict");
  ++newer.chip;
  expectBad(readImage(climateImage, identity(newer)), "identity_conflict");
  expectBad(chooseSlot(climate, readImage(image(newer), identity(newer))), "identity_conflict");
  newer.hasChip = false;
  expectBad(readImage(climateImage, identity(newer)), "identity_conflict");
  expectBad(chooseSlot(old, Slot{}), "unread");
  expectBad(chooseSlot(parseSlot(nullptr, 0, IdPage{}), old), "truncated");
  Image corrupt = image(r);
  corrupt[55] ^= 0x20;
  expectBad(readImage(corrupt), "crc_error");
  const auto fallback = chooseSlot(readImage(corrupt), fresh);
  assert(fallback.valid() && fallback.recovered && fallback.record.generation == 0);
}

// RAM only. Each transfer is constrained to a single 32-byte page. Stop after
// an arbitrary byte, model a busy device, or inject a bad readback.
struct MockMemory {
  const IdPage id = identity(sample(ModuleType::Soil));
  Image slots[2];
  size_t budget = SIZE_MAX;
  unsigned busyPolls = 0, transfers = 0, damageAt = 0;

  bool program(unsigned index, size_t pos, const uint8_t* data, size_t length) {
    assert(index < 2 && pos + length <= SlotBytes && length && pos % PageBytes + length <= PageBytes);
    ++transfers;
    for (size_t i = 0; i < length; ++i) {
      if (!budget) return false;
      --budget;
      slots[index][pos + i] = data[i];
    }
    if (damageAt == transfers) slots[index][pos] ^= 1;
    for (unsigned poll = 0; poll <= 5; ++poll) {
      if (poll >= busyPolls) return true;
    }
    return false;
  }

  Slot current() const { return chooseSlot(readImage(slots[0], id), readImage(slots[1], id)); }

  bool replace(unsigned target, const Image& candidate) {
    const auto active = current(), requested = readImage(candidate, id);
    if (target > 1 || !active.valid() || !requested.valid() ||
        readImage(slots[1 - target], id).checksum != active.checksum ||
        requested.record.generation != active.record.generation + 1u) return false;
    const size_t used = slotReadSize(candidate.data(), HeaderBytes);
    const uint8_t invalid[4] = {};
    auto& copy = slots[target];
    if (!program(target, 28, invalid, 4) || memcmp(copy.data() + 28, invalid, 4)) return false;
    if (!program(target, 0, candidate.data(), 28)) return false;
    for (size_t pos = HeaderBytes; pos < used; pos += PageBytes) {
      const size_t bytes = used - pos < PageBytes ? used - pos : PageBytes;
      if (!program(target, pos, candidate.data() + pos, bytes)) return false;
    }
    Image staged = copy;
    memcpy(staged.data() + 28, "DONE", 4);
    if (memcmp(staged.data(), candidate.data(), used) || !readImage(staged, id).valid()) return false;
    if (!program(target, 28, candidate.data() + 28, 4)) return false;
    return !memcmp(copy.data(), candidate.data(), used) && current().checksum == requested.checksum;
  }
};

static void simulatedPowerCuts() {
  for (unsigned target : {0, 1}) {
    MockMemory start;
    start.slots[1 - target] = image(sample(ModuleType::Soil, 10));
    start.slots[target] = image(sample(ModuleType::Soil, 9));
    auto foreign = sample(ModuleType::Soil, 11);
    ++foreign.serial;
    assert(!start.replace(target, image(foreign)) && start.transfers == 0);
    auto next = image(sample(ModuleType::Soil, 11));
    if (target == 1) {
      // Use every page, including the last byte of the second slot.
      detail::putLE(next.data() + 90, 42, 2);
      detail::putLE(next.data() + 92, SlotBytes - 94, 2);
      seal(next, SlotBytes);
    }
    const size_t used = slotReadSize(next.data(), HeaderBytes);
    const size_t traffic = used + 4;
    for (size_t cut = 0; cut <= traffic; ++cut) {
      auto copy = start;
      copy.budget = cut;
      copy.busyPolls = 5;
      assert(copy.replace(target, next) == (cut == traffic));
      assert(copy.slots[1 - target] == start.slots[1 - target]);
      const auto afterReset = copy.current();
      assert(afterReset.valid() && afterReset.record.generation == (cut < traffic ? 10u : 11u));
    }
    auto ok = start;
    assert(ok.replace(target, next));
    for (unsigned n = 1; n <= ok.transfers; ++n) {
      auto faulty = start;
      faulty.damageAt = n;
      assert(!faulty.replace(target, next) && faulty.current().record.generation == 10);
    }
    auto stuck = start;
    stuck.busyPolls = 6;
    assert(!stuck.replace(target, next) && stuck.transfers == 1 && stuck.current().record.generation == 10);
    assert(!start.replace(1 - target, next) && start.transfers == 0);
  }
}

int main() {
  identificationPage();
  framing();
  semanticValidation();
  factoryProvenance();
  profileSets();
  compatibility();
  selection();
  simulatedPowerCuts();
  printf("Module EEPROM v1: DF ID page, framing, CRC, identities, profiles, TLVs and simulated cuts passed (Slot %zu bytes)\n",
         sizeof(Slot));
}
