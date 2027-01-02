#ifdef GROVA_PAIRED_ACCESS
#include "controller/access.h"
#include "controller/storage_checksum.h"
#include "controller/storage_readback.h"

#include <sodium/core.h>
#include <sodium/crypto_core_ed25519.h>
#include <sodium/crypto_hash_sha256.h>
#include <sodium/crypto_sign.h>
#include <sodium/utils.h>
#include <stdio.h>
#include <strings.h>

namespace founderAccess {
namespace {
enum class Kind : uint8_t { Empty, Http, Mqtt };
struct Entry {
  Kind kind;
  Role role;
  uint8_t value[32];  // Hash of a random HTTP credential or MQTT verification key.
};
struct Table {
  uint32_t version;
  char core[24];
  Entry entries[Slots];
  uint32_t checksum;
};
static_assert(sizeof(Entry) == 34 && sizeof(Table) == 304, "Review paired-access schema");
Preferences prefs;
Table accounts = {};
char identity[24] = {};
uint32_t sequence[Slots] = {};
bool opened = false, usable = false;
constexpr char Key[] = "clients";

bool validSlot(unsigned slot) { return slot >= 1 && slot <= Slots; }
bool validRole(Role role) { return role >= Role::Viewer && role <= Role::Administrator; }
bool validTable(const Table& table) {
  if (table.version != 1 || memcmp(identity, table.core, sizeof(identity)) ||
      table.checksum != founderStorage::bytesChecksum(&table, offsetof(Table, checksum))) return false;
  for (const Entry& entry : table.entries) {
    if (entry.kind == Kind::Empty) {
      if (entry.role != Role::None) return false;
    } else if ((entry.kind != Kind::Http && entry.kind != Kind::Mqtt) || !validRole(entry.role)) {
      return false;
    }
  }
  return true;
}

bool save(Table& next) {
  if (!opened) return false;
  next.checksum = founderStorage::bytesChecksum(&next, offsetof(Table, checksum));
  // An unconfirmed write may have persisted. Disable all remote access
  // until physical recovery or a fresh, verified load in that case.
  usable = false;
  if (!validTable(next) ||
      founderStorage::writeVerified(prefs, Key, &next, sizeof(next)) != founderStorage::StorageWrite::Confirmed)
    return false;
  accounts = next;
  usable = true;
  return true;
}

bool replace(unsigned slot, const Entry& entry) {
  if (!usable || !validSlot(slot)) return false;
  auto next = accounts;
  next.entries[slot - 1] = entry;
  return save(next);
}

constexpr size_t EncodedLength = 52;  // Base64 of "grova1:" followed by 32 hex characters.
}  // namespace

bool begin(const char* core) {
  opened = usable = false;
  accounts = {};
  memset(identity, 0, sizeof(identity));
  if (!core || !*core || strlen(core) >= sizeof(identity) || sodium_init() < 0 ||
      !prefs.begin("founder-access", false)) return false;
  opened = true;
  strcpy(identity, core);
  const auto state = founderStorage::probeKey(prefs, Key);
  const size_t size = prefs.getBytesLength(Key);
  if (state == founderStorage::KeyState::Missing && !size) {
    accounts.version = 1;
    memcpy(accounts.core, identity, sizeof(identity));
    usable = true;  // A new board has no remote grants.
  } else if (state == founderStorage::KeyState::Present && size == sizeof(accounts) &&
             prefs.getBytes(Key, &accounts, size) == size && validTable(accounts)) {
    usable = true;
  }
  return usable;
}

bool clearAll() {
  Table empty = {};
  empty.version = 1;
  memcpy(empty.core, identity, sizeof(identity));
  return save(empty);
}

bool revoke(unsigned slot) { return replace(slot, {}); }

bool pairHttp(unsigned slot, Role role, const uint8_t (&entropy)[16], char (&password)[PasswordChars + 1]) {
  sodium_memzero(password, sizeof(password));
  if (!usable || !validSlot(slot) || !validRole(role) || sodium_is_zero(entropy, sizeof(entropy))) return false;
  char plain[40] = {}, encoded[EncodedLength + 1] = {};
  snprintf(plain, sizeof(plain), "grova%u:", slot);
  sodium_bin2hex(plain + 7, PasswordChars + 1, entropy, sizeof(entropy));
  sodium_bin2base64(encoded, sizeof(encoded), reinterpret_cast<const uint8_t*>(plain), sizeof(plain) - 1,
                    sodium_base64_VARIANT_ORIGINAL);
  Entry entry{Kind::Http, role, {}};
  const bool ok = crypto_hash_sha256(entry.value, reinterpret_cast<const uint8_t*>(encoded), EncodedLength) == 0 &&
                  replace(slot, entry);
  if (ok) memcpy(password, plain + 7, sizeof(password));
  sodium_memzero(plain, sizeof(plain));
  sodium_memzero(encoded, sizeof(encoded));
  return ok;
}

Role httpRole(const char* authorization) {
  if (!usable || !authorization || strncasecmp(authorization, "Basic ", 6) ||
      strlen(authorization + 6) != EncodedLength) return Role::None;
  uint8_t digest[crypto_hash_sha256_BYTES];
  if (crypto_hash_sha256(digest, reinterpret_cast<const uint8_t*>(authorization + 6), EncodedLength))
    return Role::None;
  for (const auto& entry : accounts.entries)
    if (entry.kind == Kind::Http && !sodium_memcmp(digest, entry.value, sizeof(digest))) return entry.role;
  return Role::None;
}

bool pairMqtt(unsigned slot, Role role, const char* publicKey) {
  Entry entry{Kind::Mqtt, role, {}};
  if (!usable || !validSlot(slot) || (role != Role::Operator && role != Role::Administrator) ||
      !publicKey || strlen(publicKey) != 64 ||
      sodium_hex2bin(entry.value, sizeof(entry.value), publicKey, 64, nullptr, nullptr, nullptr) ||
      crypto_core_ed25519_is_valid_point(entry.value) != 1) return false;
  return replace(slot, entry);
}

Role mqttRole(const char* boot, const uint8_t*& payload, unsigned& length) {
  // Detached Ed25519 over the exact context line and JSON. Pairing is
  // per Core, slot and role. A new boot gets a fresh context.
  constexpr unsigned SignatureChars = crypto_sign_BYTES * 2;
  char prefix[72];
  if (!usable || !boot || strlen(boot) != 16 || !payload || length > 4096 ||
      length <= SignatureChars + 1 || payload[SignatureChars] != '\n') return Role::None;
  const int count = snprintf(prefix, sizeof(prefix), "GROVA-MQTT-V1 %s %s ", identity, boot);
  const uint8_t* message = payload + SignatureChars + 1;
  const unsigned size = length - SignatureChars - 1;
  if (count < 1 || size_t(count) >= sizeof(prefix) || size <= unsigned(count) + 11 ||
      memcmp(prefix, message, count)) return Role::None;
  const uint8_t* fields = message + count;
  const unsigned slot = fields[0] - '0';
  if (!validSlot(slot) || fields[1] != ' ' || fields[10] != '\n') return Role::None;
  const auto& entry = accounts.entries[slot - 1];
  if (entry.kind != Kind::Mqtt) return Role::None;
  uint8_t number[4], signature[crypto_sign_BYTES];
  if (sodium_hex2bin(number, sizeof(number), reinterpret_cast<const char*>(fields + 2), 8, nullptr, nullptr, nullptr) ||
      sodium_hex2bin(signature, sizeof(signature), reinterpret_cast<const char*>(payload), SignatureChars,
                    nullptr, nullptr, nullptr)) return Role::None;
  const uint32_t next = (uint32_t(number[0]) << 24) | (uint32_t(number[1]) << 16) |
                        (uint32_t(number[2]) << 8) | number[3];
  if (next <= sequence[slot - 1] || crypto_sign_verify_detached(signature, message, size, entry.value))
    return Role::None;
  sequence[slot - 1] = next;
  payload = fields + 11;
  length = size - count - 11;
  return entry.role;
}
}  // namespace founderAccess
#endif
