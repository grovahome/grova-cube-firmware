#pragma once

#include <float.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// GROVA DF identity and two calibration slots. No bus or provisioning side effects.
// The byte layout and compatibility rules live in docs/module-eeprom.md.
namespace founderModules {
constexpr size_t SlotBytes = 2048;
constexpr size_t PageBytes = 32;
constexpr size_t HeaderBytes = PageBytes;
constexpr uint8_t FormatVersion = 1;
constexpr uint8_t MaxProfiles = 4;

enum class ModuleType : uint8_t {
  Soil = 1, Climate = 2, Co2 = 3, Spectrum = 4, Light = 5, Distance = 6, AirQuality = 7
};

struct SoilProfile {
  char substrate[33];
  uint32_t revision;
  uint8_t mask;
  bool factory;  // Provenance only. User selection lives on the controller.
  float dry[4], wet[4];
  uint8_t capdac[4];
};

// RAM view assembled from two independent storage areas.
struct ModuleRecord {
  ModuleType type;
  uint16_t hardware;
  uint64_t serial;
  bool hasChip;
  uint64_t chip;
  bool hasProfile;
  SoilProfile profile;
  uint32_t generation;
};

// M24C32-DF application identity, separate from the two replaceable slots.
struct IdPage {
  uint64_t serial = 0;
  uint64_t chip = 0;
  uint32_t checksum = 0;
  uint16_t hardware = 0;
  ModuleType type{};
  bool hasChip = false;
  enum class State : uint8_t { Unread, Blank, Invalid, CrcError, UnsupportedVersion, Valid };
  State state = State::Unread;
  bool valid() const { return state == State::Valid; }
  const char* status() const {
    switch (state) {
      case State::Blank: return "blank";
      case State::Invalid: return "invalid";
      case State::CrcError: return "crc_error";
      case State::UnsupportedVersion: return "unsupported_version";
      case State::Valid: return "valid";
      default: return "unread";
    }
  }
};

enum class SlotState : uint8_t {
  Unread, Blank, BadMagic, Incomplete, BadLength, Truncated, CrcError,
  UnsupportedVersion, UnsupportedField, InvalidRecord,
  IdentityConflict, GenerationConflict, Valid
};

struct Slot {
  ModuleRecord record{};
  uint32_t checksum = 0;
  uint32_t maxRevision = 0;
  uint8_t profileCount = 0;
  SlotState state = SlotState::Unread;
  bool recovered = false;

  bool valid() const { return state == SlotState::Valid; }
  const char* status() const {
    switch (state) {
      case SlotState::Blank: return "blank";
      case SlotState::BadMagic: return "bad_magic";
      case SlotState::Incomplete: return "incomplete";
      case SlotState::BadLength: return "bad_length";
      case SlotState::Truncated: return "truncated";
      case SlotState::CrcError: return "crc_error";
      case SlotState::UnsupportedVersion: return "unsupported_version";
      case SlotState::UnsupportedField: return "unsupported_field";
      case SlotState::InvalidRecord: return "invalid_record";
      case SlotState::IdentityConflict: return "identity_conflict";
      case SlotState::GenerationConflict: return "generation_conflict";
      case SlotState::Valid: return "valid";
      default: return "unread";
    }
  }
};

namespace detail {
constexpr uint16_t ProfileTag = 0x8002;
constexpr uint16_t ExtraProfileTag = 0x8003;
constexpr size_t ProfilePrefix = 44;
static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
              "Module v1 requires binary32 floats");

inline Slot error(SlotState state) {
  Slot result;
  result.state = state;
  return result;
}

inline uint64_t readLE(const uint8_t* p, unsigned count) {
  uint64_t value = 0;
  while (count) value = (value << 8) | p[--count];
  return value;
}

inline float readFloat(const uint8_t* p) {
  const uint32_t bits = uint32_t(readLE(p, 4));
  float value;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

inline uint32_t crcUpdate(uint32_t crc, const uint8_t* data, size_t count) {
  while (count--) {
    crc ^= *data++;
    for (unsigned i = 0; i < 8; ++i) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
  }
  return crc;
}

// Exclude the checksum itself and the independently written commit marker.
inline uint32_t checksum(const uint8_t* bytes, size_t length) {
  const uint32_t crc = crcUpdate(UINT32_MAX, bytes, 24);
  return ~crcUpdate(crc, bytes + HeaderBytes, length - HeaderBytes);
}

inline SlotState headerState(const uint8_t* p, size_t size) {
  if (!p || size < HeaderBytes) return SlotState::Truncated;
  if (memcmp(p, "GVCL", 4)) {
    for (size_t i = 0; i < HeaderBytes; ++i) if (p[i] != 0xff) return SlotState::BadMagic;
    return SlotState::Blank;
  }
  if (memcmp(p + 28, "DONE", 4)) return SlotState::Incomplete;
  if (p[4] != FormatVersion) return SlotState::UnsupportedVersion;
  const size_t used = size_t(readLE(p + 6, 2));
  return used < HeaderBytes || used > SlotBytes ? SlotState::BadLength : SlotState::Valid;
}

inline unsigned chipBytes(ModuleType type) {
  return type == ModuleType::Climate ? 4 : type == ModuleType::Co2 ? 6 : 0;
}

inline bool knownType(uint8_t type) {
  return type >= uint8_t(ModuleType::Soil) && type <= uint8_t(ModuleType::AirQuality);
}

inline bool validIdentity(uint16_t hardware, uint64_t serial) {
  return hardware && hardware != UINT16_MAX && serial && serial != UINT64_MAX;
}

inline bool sameIdentity(const ModuleRecord& a, const ModuleRecord& b) {
  return a.type == b.type && a.hardware == b.hardware && a.serial == b.serial &&
         a.hasChip == b.hasChip && (!a.hasChip || a.chip == b.chip);
}

inline bool usableForSelection(SlotState state) {
  return state == SlotState::Blank || state == SlotState::BadMagic || state == SlotState::Incomplete ||
         state == SlotState::BadLength || state == SlotState::CrcError || state == SlotState::Valid;
}

// Match the draft form's check for an empty label after trimming whitespace.
inline bool isSpace(uint32_t c) {
  return c == 0x20 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) ||
         c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 || c == 0xfeff;
}

// Validate each scalar without a JSON library or a dynamically allocated string.
inline bool validName(const char* text, size_t length) {
  bool named = false;
  for (size_t i = 0; i < length;) {
    const uint8_t lead = uint8_t(text[i++]);
    uint32_t c = lead;
    if (lead >= 0x80) {
      if (lead < 0xc2 || lead > 0xf4) return false;
      const unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
      if (length - i < count) return false;
      c &= 0x3f >> count;
      for (unsigned n = 0; n < count; ++n) {
        const uint8_t next = uint8_t(text[i++]);
        if ((next & 0xc0) != 0x80) return false;
        c = (c << 6) | (next & 0x3f);
      }
      if ((count == 2 && c < 0x800) || (count == 3 && c < 0x10000) ||
          (c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) return false;
    }
    if (c < 0x20 || (c >= 0x7f && c <= 0x9f)) return false;
    named |= !isSpace(c);
  }
  return named;
}

inline bool validProfile(const SoilProfile& profile, size_t nameBytes) {
  if (!profile.revision || !profile.mask || (profile.mask & 0xf0) ||
      !validName(profile.substrate, nameBytes)) return false;
  for (unsigned zone = 0; zone < 4; ++zone) {
    if (profile.capdac[zone] > 31) return false;
    const float dry = profile.dry[zone], wet = profile.wet[zone];
    if (!(profile.mask & (1u << zone)) && dry == 0 && wet == 0) continue;
    const float offset = 3.125f * profile.capdac[zone];
    if (!(dry > offset - 15 && dry < offset + 15 && wet > offset - 15 && wet < offset + 15 &&
          dry != wet)) return false;
  }
  return true;
}

inline SlotState decodeFields(Slot& slot, const uint8_t* data, size_t used, SoilProfile* extra) {
  auto& record = slot.record;
  uint32_t revisions[MaxProfiles];
  for (size_t pos = HeaderBytes; pos < used;) {
    if (used - pos < 4) return SlotState::InvalidRecord;
    const uint16_t tag = uint16_t(readLE(data + pos, 2));
    const size_t length = size_t(readLE(data + pos + 2, 2));
    pos += 4;
    if (length > used - pos || !tag) return SlotState::InvalidRecord;
    const uint8_t* value = data + pos;
    if (tag == ProfileTag || tag == ExtraProfileTag) {
      const auto expected = record.hasProfile ? ExtraProfileTag : ProfileTag;
      if (tag != expected || slot.profileCount >= MaxProfiles ||
          record.type != ModuleType::Soil || length <= ProfilePrefix ||
          length > ProfilePrefix + 32) return SlotState::InvalidRecord;
      if (value[0] != 1 || value[2] > 1 || value[3]) return SlotState::UnsupportedField;
      SoilProfile profile{};
      profile.mask = value[1];
      profile.factory = value[2] == 1;
      if (profile.factory && slot.profileCount) return SlotState::InvalidRecord;
      profile.revision = uint32_t(readLE(value + 4, 4));
      for (uint8_t n = 0; n < slot.profileCount; ++n)
        if (revisions[n] == profile.revision) return SlotState::InvalidRecord;
      memcpy(profile.capdac, value + 8, 4);
      for (unsigned i = 0; i < 4; ++i) {
        profile.dry[i] = readFloat(value + 12 + 8 * i);
        profile.wet[i] = readFloat(value + 16 + 8 * i);
      }
      const size_t nameBytes = length - ProfilePrefix;
      memcpy(profile.substrate, value + ProfilePrefix, nameBytes);
      if (!validProfile(profile, nameBytes)) return SlotState::InvalidRecord;
      if (!slot.profileCount) record.profile = profile;
      else if (extra) extra[slot.profileCount - 1] = profile;
      if (slot.maxRevision < profile.revision) slot.maxRevision = profile.revision;
      revisions[slot.profileCount++] = profile.revision;
      record.hasProfile = true;
    } else if (tag & 0x8000) {
      return SlotState::UnsupportedField;
    }
    pos += length;
  }
  return SlotState::Valid;
}
}  // namespace detail

// Read exactly one page at 0x5C, offset 0x0000 (A10=0). No lock query.
inline IdPage parseIdPage(const uint8_t* data, size_t length) {
  using State = IdPage::State;
  IdPage id;
  id.state = State::Invalid;
  if (!data || length != PageBytes) return id;
  if (memcmp(data, "GVID", 4)) {
    for (size_t i = 0; i < PageBytes; ++i) if (data[i] != 0xff) return id;
    id.state = State::Blank;
    return id;
  }
  const uint32_t checksum = ~detail::crcUpdate(UINT32_MAX, data, 28);
  if (checksum != detail::readLE(data + 28, 4)) {
    id.state = State::CrcError;
    return id;
  }
  if (data[4] != FormatVersion) {
    id.state = State::UnsupportedVersion;
    return id;
  }
  const uint16_t hardware = uint16_t(detail::readLE(data + 6, 2));
  const uint64_t serial = detail::readLE(data + 8, 8);
  if (!detail::knownType(data[5]) || !detail::validIdentity(hardware, serial)) return id;
  const unsigned width = data[16];
  if (width && width != detail::chipBytes(ModuleType(data[5]))) return id;
  for (size_t i = 17 + width; i < 28; ++i) if (data[i]) return id;
  id.serial = serial;
  id.hardware = hardware;
  id.type = ModuleType(data[5]);
  id.hasChip = width != 0;
  id.chip = detail::readLE(data + 17, width);
  id.checksum = checksum;
  id.state = State::Valid;
  return id;
}

// One page suffices for empty, invalid, unsupported and profile-free headers.
inline size_t slotReadSize(const uint8_t* header, size_t size) {
  if (detail::headerState(header, size) != SlotState::Valid) return HeaderBytes;
  return size_t(detail::readLE(header + 6, 2));
}

// Index zero is record.profile. Optional caller storage must hold MaxProfiles - 1
// more entries. Only use the first profileCount - 1 entries of a VALID slot.
inline Slot parseSlot(const uint8_t* data, size_t size, const IdPage& id, SoilProfile* extra = nullptr) {
  using namespace detail;
  const SlotState state = headerState(data, size);
  if (state != SlotState::Valid) return error(state);
  const size_t used = size_t(readLE(data + 6, 2));
  if (size < used) return error(SlotState::Truncated);
  Slot slot;
  slot.checksum = checksum(data, used);
  if (slot.checksum != readLE(data + 24, 4)) return error(SlotState::CrcError);
  if (!id.valid() || readLE(data + 8, 4) != id.checksum) return error(SlotState::IdentityConflict);
  if (data[5] || readLE(data + 16, 8)) return error(SlotState::UnsupportedField);
  auto& record = slot.record;
  record.type = id.type;
  record.hardware = id.hardware;
  record.serial = id.serial;
  record.hasChip = id.hasChip;
  record.chip = id.chip;
  record.generation = uint32_t(readLE(data + 12, 4));
  slot.state = decodeFields(slot, data, used, extra);
  return slot.valid() ? slot : error(slot.state);
}

inline Slot chooseSlot(const Slot& a, const Slot& b) {
  if (!a.valid() || !b.valid()) {
    // A damaged inactive copy may be ignored. Never downgrade past an unread
    // slot, unknown schema, or committed, CRC-correct semantic conflict.
    if (!detail::usableForSelection(a.state)) return a;
    if (!detail::usableForSelection(b.state)) return b;
    if (!a.valid() && !b.valid()) return a.state == SlotState::Blank ? b : a;
    Slot selected = a.valid() ? a : b;
    selected.recovered = (a.valid() ? b : a).state != SlotState::Blank;
    return selected;
  }
  if (!detail::sameIdentity(a.record, b.record)) return detail::error(SlotState::IdentityConflict);
  const uint32_t distance = a.record.generation - b.record.generation;
  if (distance == 0x80000000u || (!distance && a.checksum != b.checksum))
    return detail::error(SlotState::GenerationConflict);
  return distance < 0x80000000u ? a : b;
}

#if !defined(ARDUINO) && !defined(ESP_PLATFORM)
// Offline image construction only. The firmware contains no encoder or EEPROM writer.
namespace detail {
inline void putLE(uint8_t* dest, uint64_t value, unsigned count) {
  while (count--) {
    *dest++ = uint8_t(value);
    value >>= 8;
  }
}
inline void putFloat(uint8_t* dest, float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  putLE(dest, bits, 4);
}
}  // namespace detail

inline bool encodeIdPage(uint8_t* data, size_t length, const ModuleRecord& record) {
  if (!data || length != PageBytes || !detail::knownType(uint8_t(record.type)) ||
      !detail::validIdentity(record.hardware, record.serial)) return false;
  const unsigned width = record.hasChip ? detail::chipBytes(record.type) : 0;
  if (record.hasChip && (!width || (record.chip >> (8 * width)))) return false;
  memcpy(data, "GVID", 4);
  data[4] = FormatVersion;
  data[5] = uint8_t(record.type);
  detail::putLE(data + 6, record.hardware, 2);
  detail::putLE(data + 8, record.serial, 8);
  data[16] = uint8_t(width);
  detail::putLE(data + 17, record.chip, width);
  memset(data + 17 + width, 0, 11 - width);
  detail::putLE(data + 28, ~detail::crcUpdate(UINT32_MAX, data, 28), 4);
  return true;
}

// Supply the active image separately when editing a record to carry through
// all unknown optional TLVs. A zero result invalidates the entire output.
inline size_t encodeSlot(uint8_t* out, size_t size, const ModuleRecord& record,
                         const uint8_t* previous = nullptr, size_t previousSize = 0,
                         const SoilProfile* extra = nullptr, size_t extraCount = 0) {
  using namespace detail;
  if (!out || size < HeaderBytes || (!previous && previousSize)) return 0;
  if (extraCount >= MaxProfiles || (extraCount && (!extra || !record.hasProfile))) return 0;
  if (size > SlotBytes) size = SlotBytes;
  uint8_t page[PageBytes];
  if (!encodeIdPage(page, sizeof(page), record)) return 0;
  const IdPage id = parseIdPage(page, sizeof(page));
  if (!id.valid()) return 0;
  if (previous) {
    const auto old = parseSlot(previous, previousSize, id);
    if (!old.valid() || (old.profileCount > 1 && !extraCount)) return 0;
    // An ordinary update may never erase or silently replace the factory baseline.
    if (old.record.hasProfile && old.record.profile.factory) {
      const auto& a = old.record.profile;
      const auto& b = record.profile;
      if (!record.hasProfile || !b.factory || a.revision != b.revision || a.mask != b.mask ||
          strncmp(a.substrate, b.substrate, sizeof(a.substrate)) ||
          memcmp(a.dry, b.dry, sizeof(a.dry)) || memcmp(a.wet, b.wet, sizeof(a.wet)) ||
          memcmp(a.capdac, b.capdac, sizeof(a.capdac))) return 0;
    }
    const uintptr_t dst = uintptr_t(out), src = uintptr_t(previous);
    if (dst >= src ? dst - src < previousSize : src - dst < size) return 0;
  }
  memcpy(out, "GVCL", 4);
  out[4] = FormatVersion;
  out[5] = 0;
  putLE(out + 8, id.checksum, 4);
  putLE(out + 12, record.generation, 4);
  memset(out + 16, 0, 8);
  size_t used = HeaderBytes;
  for (size_t index = 0; record.hasProfile && index <= extraCount; ++index) {
    const auto& profile = index ? extra[index - 1] : record.profile;
    size_t nameBytes = 0;
    while (nameBytes < sizeof(profile.substrate) && profile.substrate[nameBytes]) ++nameBytes;
    const size_t length = ProfilePrefix + nameBytes;
    if (nameBytes > 32 || size - used < 4 + length) return 0;
    putLE(out + used, index ? ExtraProfileTag : ProfileTag, 2);
    putLE(out + used + 2, length, 2);
    uint8_t* value = out + used + 4;
    value[0] = 1;
    value[1] = profile.mask;
    value[2] = profile.factory ? 1 : 0;
    value[3] = 0;
    putLE(value + 4, profile.revision, 4);
    memcpy(value + 8, profile.capdac, 4);
    for (unsigned i = 0; i < 4; ++i) {
      putFloat(value + 12 + 8 * i, profile.dry[i]);
      putFloat(value + 16 + 8 * i, profile.wet[i]);
    }
    memcpy(value + ProfilePrefix, profile.substrate, nameBytes);
    used += 4 + length;
  }
  if (previous) {
    const size_t end = slotReadSize(previous, previousSize);
    for (size_t pos = HeaderBytes; pos < end;) {
      const uint16_t tag = uint16_t(readLE(previous + pos, 2));
      const size_t bytes = 4 + size_t(readLE(previous + pos + 2, 2));
      if (tag != ProfileTag && tag != ExtraProfileTag) {
        if (size - used < bytes) return 0;
        memcpy(out + used, previous + pos, bytes);
        used += bytes;
      }
      pos += bytes;
    }
  }
  putLE(out + 6, used, 2);
  putLE(out + 24, checksum(out, used), 4);
  memcpy(out + 28, "DONE", 4);
  return parseSlot(out, used, id).valid() ? used : 0;
}
#endif
}  // namespace founderModules
