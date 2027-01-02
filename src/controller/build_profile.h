#pragma once

// Check the effective compiler flags before any fallback firmware identity
// is defined. The same flags control access, OTA and the embedded image tag.
#if !defined(GROVA_FOUNDER_APP) || GROVA_FOUNDER_APP != 1 || defined(GROVA_FOUNDER_BRINGUP)
#error "Founder application requires GROVA_FOUNDER_APP=1 and no bring-up mode"
#endif
#if defined(GROVA_PAIRED_ACCESS) && defined(GROVA_SIGNED_OTA)
#error "Paired USB provisioning and signed OTA qualification require separate targets"
#endif

namespace founderBuild {
#ifdef GROVA_PAIRED_ACCESS
static_assert(GROVA_PAIRED_ACCESS == 1, "GROVA_PAIRED_ACCESS must be 1 when present");
constexpr char Target[] = "grova_founder_s3_access";
constexpr bool Private = true;
#else
#ifdef GROVA_SIGNED_OTA
static_assert(GROVA_SIGNED_OTA == 1, "GROVA_SIGNED_OTA must be 1 when present");
constexpr char Target[] = "grova_founder_s3_signed";
#else
constexpr char Target[] = "grova_founder_s3";
#endif
constexpr bool Private = false;
#endif

static_assert(__builtin_strcmp(GROVA_PLATFORMIO_TARGET, Target) == 0,
              "Access and OTA flags must match the selected PlatformIO target");
static_assert(__builtin_strcmp(GROVA_BUILD_ENV, Private ? Target : "grova_founder_s3") == 0,
              "Founder firmware build identity does not match the target");
static_assert((__builtin_strncmp(GROVA_FIRMWARE_VERSION, "access-lab.", sizeof("access-lab.") - 1) == 0) == Private,
              "Only paired builds must use the access-lab. version prefix");
}  // namespace founderBuild
