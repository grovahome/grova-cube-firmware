#pragma once

#ifdef GROVA_PAIRED_ACCESS
#include "controller/access_policy.h"
#include <stddef.h>

namespace founderAccess {
constexpr unsigned Slots = 8;
constexpr size_t PasswordChars = 32;
bool begin(const char* core);

// Only the physical console can change these records. The HTTP password
// is returned once after durable storage and must be cleared by the caller.
bool pairHttp(unsigned slot, Role role, const uint8_t (&entropy)[16], char (&password)[PasswordChars + 1]);
bool pairMqtt(unsigned slot, Role role, const char* publicKey);
bool revoke(unsigned slot);
bool clearAll();
Role httpRole(const char* authorization);
// On success advance the input span past its authenticated envelope.
Role mqttRole(const char* boot, const uint8_t*& payload, unsigned& length);
}  // namespace founderAccess
#endif
