#pragma once

#include <sodium/core.h>
#include <sodium/crypto_hash_sha256.h>
#include <sodium/crypto_sign.h>
#include "controller/ota_identity.h"

namespace founderOta {
// SEC-004. The last 64 bytes of a signed transfer are detached Ed25519
// signature bytes. They are outside the ESP application and its digest.
constexpr size_t SignatureBytes = crypto_sign_BYTES;

inline size_t applicationSize(size_t total) {
  if (total > MaxBytes || total <= SignatureBytes || !plausibleSize(total - SignatureBytes)) return 0;
  return total - SignatureBytes;
}

template<class Read>
bool verifySignature(size_t total, const uint8_t* header, Read read) {
  constexpr size_t headerBytes = 16;
  const size_t bytes = applicationSize(total);
  if (!bytes || !header || sodium_init() < 0) return false;
  crypto_hash_sha256_state state;
  if (crypto_hash_sha256_init(&state) ||
      crypto_hash_sha256_update(&state, header, headerBytes)) return false;
  uint8_t block[512];
  for (size_t offset = headerBytes; offset < bytes;) {
    const size_t count = bytes - offset < sizeof(block) ? bytes - offset : sizeof(block);
    if (!read(offset, block, count) || crypto_hash_sha256_update(&state, block, count)) return false;
    offset += count;
  }

  // OpenSSH PROTOCOL.sshsig signed data. Empty reserved field and
  // SHA-256 only. No sender-supplied algorithm, namespace or key.
  static constexpr char prefix[] =
      "SSHSIG\0\0\0\x1b" "founder-ota-image@grovahome"
      "\0\0\0\0" "\0\0\0\x06" "sha256" "\0\0\0\x20";
  static constexpr uint8_t publisher[] = GROVA_OTA_KEY_BYTES;
  static_assert(sizeof(publisher) == crypto_sign_PUBLICKEYBYTES, "Invalid publisher key");
  uint8_t message[sizeof(prefix) - 1 + crypto_hash_sha256_BYTES];
  memcpy(message, prefix, sizeof(prefix) - 1);
  return !crypto_hash_sha256_final(&state, message + sizeof(prefix) - 1) &&
         read(bytes, block, SignatureBytes) &&
         !crypto_sign_verify_detached(block, message, sizeof(message), publisher);
}
}  // namespace founderOta
