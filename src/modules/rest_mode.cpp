#include <Arduino.h>
#include <Preferences.h>

#include "controller/storage_readback.h"
#include "modules/rest_mode.h"

static Preferences restSettings;
static bool settingsReady = false;
static bool restEnabled = false;
enum class SavedMode { Missing, Paused, Released, Invalid };
static SavedMode savedMode = SavedMode::Missing;

void restMode_begin() {
  settingsReady = restSettings.begin("vgrow-rest", false);

  if (!settingsReady) {
    savedMode = SavedMode::Invalid;
    restEnabled = true;
    Serial.println("Rest mode settings unavailable");
    return;
  }

  savedMode = SavedMode::Missing;
  const auto presence = founderStorage::probeKey(restSettings, "enabled");
  if (presence == founderStorage::KeyState::Inconsistent) savedMode = SavedMode::Invalid;
  if (presence == founderStorage::KeyState::Present) {
    switch (restSettings.getUChar("enabled", UINT8_MAX)) {
      case 0: savedMode = SavedMode::Released; break;
      case 1: savedMode = SavedMode::Paused; break;
      default: savedMode = SavedMode::Invalid; break;
    }
  }
  restEnabled = savedMode == SavedMode::Paused || savedMode == SavedMode::Invalid;
  Serial.print("Rest mode loaded: ");
  Serial.println(restMode_getName());
}

bool restMode_isEnabled() {
  return restEnabled;
}

bool restMode_settingsReady() {
  return settingsReady && savedMode != SavedMode::Invalid;
}

bool restMode_missingSetting() {
  return savedMode == SavedMode::Missing;
}

bool restMode_hasSavedRelease() {
  return savedMode == SavedMode::Released;
}

bool restMode_setEnabled(bool enabled, bool saveNow) {
  // Enter safety immediately, even if storage is unavailable. Leaving it must
  // first persist successfully. Track RAM-only changes so they are saved later.
  if (!enabled && !restMode_settingsReady()) return false;
  if (enabled) restEnabled = true;
  if (saveNow) {
    if (!settingsReady) return false;
    const auto requested = enabled ? SavedMode::Paused : SavedMode::Released;
    if (savedMode != requested || !restSettings.isKey("enabled")) {
      if (restSettings.putBool("enabled", enabled) != 1) {
        // A rejected release is safe only if the gate still reads as paused.
        // Otherwise the caller must revoke Run through the other record.
        if (!enabled && restSettings.getUChar("enabled", UINT8_MAX) != 1) savedMode = SavedMode::Invalid;
        return false;
      }
    }
    // Recheck even a cached Pause before another record can release schedules.
    if (restSettings.getUChar("enabled", UINT8_MAX) != static_cast<uint8_t>(enabled)) {
      savedMode = SavedMode::Invalid;
      restEnabled = true;
      return false;
    }
    savedMode = requested;
  }
  restEnabled = enabled;
  return !saveNow || settingsReady;
}

const char* restMode_getName() {
  return restEnabled ? "REST" : "OFF";
}

const char* restMode_getReasonName() {
  return restEnabled ? "REST MODE" : "NORMAL";
}
