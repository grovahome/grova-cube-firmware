#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <esp_system.h>
#include <string.h>
#include <atomic>
#include "config.h"
#include "modules/wifi_ota.h"
#include "modules/wifi_credentials.h"
#include "controller/storage_readback.h"
#if defined(GROVA_FOUNDER_APP)
#include <Update.h>
#include <esp_ota_ops.h>
#include "firmware_info.h"
#include "controller/ota_channel.h"
#include "controller/ota_identity.h"
#include "controller/ota_partition.h"
#ifdef GROVA_SIGNED_OTA
#include "controller/ota_signature.h"
#endif
#include "modules/station_address.h"
#include "controller/operation.h"
#include "controller/storage_checksum.h"
#include "device_identity.h"
#else
#include "modules/pump.h"
#endif
#include "modules/rest_mode.h"

static std::atomic<unsigned> disconnectReason{0};
static int beginResult = -1;
static Preferences settings;
static DNSServer dns;
static WifiCredentials current = {}, candidate = {};
static bool storageReady = false, haveCurrent = false, needsSetup = true;
static bool directMode = false;
static bool apOpen = false, otaReady = false, trial = false, trialQueued = false;
enum class ApClosePolicy { None, Online, OfflineRecovery };
static ApClosePolicy closePolicy = ApClosePolicy::None;
static bool stable = false, closeRetry = false;
static uint32_t attemptAt = 0, offlineAt = 0, stableAt = 0, closeAt = 0, scanAt = 0;
static bool wasConnected = false, scanned = false, apAttempted = false;
static uint32_t apAttemptAt = 0;
#if defined(GROVA_FOUNDER_APP)
static constexpr unsigned SetupKeyLength = 8;
static constexpr uint32_t RecoveryWindowMs = 10 * 60 * 1000;
static bool automaticRecoveryUsed = false;
static stationIpv4::Station station;
static bool dhcpQueued = false;
static uint32_t trialIp = 0, advertisedIp = 0;
static constexpr uint32_t DirectRecordVersion = 2;
static const char* lastOtaError = nullptr;
static const char* rejectedTransfer = nullptr;
static bool connectFailed = false;
static uint32_t otaFailureCount = 0;
static OtaTransferProgress transferProgress, failedTransfer;
static bool usbProgress = false;
static unsigned nextProgressStep = 0;
static OtaObserver observer = nullptr;
static founderOta::ChannelSelection channelSelection;

void wifiOTA_cancelChannelSelection() { channelSelection.clear(); }

static bool canSelectRelease() {
  return wifiOTA_otaReady() && founderApp::stationChangeAllowed();
}

static void checkPendingSelection() {
  if (channelSelection.pending()) channelSelection.expire(millis(), canSelectRelease());
}

bool wifiOTA_selectChannelRelease(const char* version) {
  return channelSelection.select(GROVA_FIRMWARE_VERSION, canSelectRelease() ? version : nullptr, millis());
}

void wifiOTA_setObserver(OtaObserver value) { observer = value; }

void wifiOTA_setUsbProgress(bool enabled) { usbProgress = enabled; }

static uint32_t targetAddress = 0, targetSize = 0;

#ifdef GROVA_SIGNED_OTA
static founderOta::SignedTransfer signedTransfer;

// ArduinoOTA on the pinned S3 core calls UpdateClass::write(uint8_t*, size_t).
// A changed ABI or missing capture leaves the header incomplete and fails closed.
static_assert(ENCRYPTED_BLOCK_SIZE == 16, "Review Update header handling");
extern "C" size_t __real__ZN11UpdateClass5writeEPhj(UpdateClass*, uint8_t*, size_t);
extern "C" size_t __wrap__ZN11UpdateClass5writeEPhj(UpdateClass* self, uint8_t* data, size_t size) {
  if (self == &Update) signedTransfer.capture(data, size);
  return __real__ZN11UpdateClass5writeEPhj(self, data, size);
}
#endif

static size_t otaApplicationSize(size_t total) {
#ifdef GROVA_SIGNED_OTA
  return founderOta::applicationSize(total);
#else
  return founderOta::plausibleSize(total) ? total : 0;
#endif
}

static bool selectFounderTarget() {
  const auto* slot = esp_ota_get_next_update_partition(nullptr);
  if (!founderOta::separateSlots(esp_ota_get_running_partition(), slot)) return false;
  targetAddress = slot->address;
  targetSize = slot->size;
  return true;
}

static bool stagedFounderImage(unsigned bytes) {
  const auto* slot = esp_ota_get_next_update_partition(nullptr);
  const auto* running = esp_ota_get_running_partition();
  if (!founderOta::separateSlots(running, slot) ||
      slot->address != targetAddress || slot->size != targetSize ||
      bytes > targetSize || bytes != Update.size()) return false;
  auto read = [slot](size_t offset, uint8_t* out, size_t count) {
    return esp_partition_read(slot, offset, out, count) == ESP_OK;
  };
#ifdef GROVA_SIGNED_OTA
  if (!signedTransfer.verify(bytes, read)) return false;
#endif
  return founderOta::stagedRelease(otaApplicationSize(bytes), read, [running](size_t offset, uint8_t* out, size_t count) {
    return esp_partition_read(running, offset, out, count) == ESP_OK;
  }, channelSelection, GROVA_FIRMWARE_VERSION, founderApp::runningImageDigest(),
     founderApp::requiresExtendedPlanLedger());
}

static void updateTransferProgress(unsigned written, unsigned total) {
  if (rejectedTransfer) return;
  // ArduinoOTA signals the declared size before receiving bytes and
  // reports the final Update.write before calling Update.end().
  if ((!written && (!otaApplicationSize(total) || total != Update.size() || total > targetSize)) ||
      (written && written == total && (!Update.isFinished() || !stagedFounderImage(total)))) {
    rejectedTransfer = "IMAGE";
    transferProgress = written ? OtaTransferProgress{written, total} : OtaTransferProgress{};
    Update.abort();
    return;
  }
  transferProgress = total && written <= total ? OtaTransferProgress{written, total} : OtaTransferProgress{};
  if (!transferProgress.totalBytes) return;
  const unsigned step = uint64_t(written) * 10 / total;
  if (step < nextProgressStep) return;
  nextProgressStep = step + 1;
  if (observer) observer(OtaTransferEvent::Progress, transferProgress);
  if (!usbProgress) return;
  char line[64];
  const int count = snprintf(line, sizeof(line), "OTA written %u/%u bytes\n", written, total);
  if (Serial && count > 0 && size_t(count) < sizeof(line) && Serial.availableForWrite() >= count)
    Serial.write(reinterpret_cast<const uint8_t*>(line), size_t(count));
}
#else
static constexpr unsigned SetupKeyLength = 12;
#endif
static char setupName[20] = "", setupKey[13] = "";
static char credentialAttempt[17] = {};
static String ipText = "-";
static String setupIpText = "-";
static const char* state = "starting";
static const char* error = "";

#if defined(GROVA_FOUNDER_APP)
static constexpr size_t MaxHostnamePrefix = 24;
static char savedPrefix[MaxHostnamePrefix + 1] = {};
static char activeHostname[MaxHostnamePrefix + 1 + 12 + 1] = {};
static bool hostnameSettingOk = true, legacyHostname = false;
struct HostnameRecord {
  uint32_t version;
  char prefix[MaxHostnamePrefix + 1];
  uint8_t reserved[3];
  uint32_t checksum;
};
static_assert(offsetof(HostnameRecord, checksum) == 32 && sizeof(HostnameRecord) == 36, "Hostname record layout");

static bool validHostnamePrefix(const char* prefix, size_t length) {
  if (length > MaxHostnamePrefix || (length && (prefix[0] == '-' || prefix[length - 1] == '-'))) return false;
  for (size_t i = 0; i < length; ++i) {
    const char c = prefix[i];
    if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '-') return false;
  }
  return true;
}

static bool loadHostnamePrefix() {
  legacyHostname = false;
  savedPrefix[0] = 0;
  if (!storageReady) return false;
  const auto state = founderStorage::probeKey(settings, "ota-prefix");
  if (state != founderStorage::KeyState::Present) return state == founderStorage::KeyState::Missing;
  const size_t size = settings.getBytesLength("ota-prefix");
  if (size == sizeof(HostnameRecord)) {
    HostnameRecord record{};
    if (settings.getBytes("ota-prefix", &record, size) != size || record.version != 1 ||
        record.checksum != founderStorage::bytesChecksum(&record, offsetof(HostnameRecord, checksum)) ||
        !validHostnamePrefix(record.prefix, strnlen(record.prefix, sizeof(record.prefix)))) return false;
    strcpy(savedPrefix, record.prefix);
    return true;
  }
  char text[sizeof(savedPrefix)]{};
  if (!size || size > sizeof(text) || settings.getBytes("ota-prefix", text, size) != size ||
      text[size - 1] != 0 || !validHostnamePrefix(text, size - 1)) return false;
  strcpy(savedPrefix, text);
  legacyHostname = true;
  return true;
}

bool wifiOTA_hostnameSettingsOk() { return storageReady && hostnameSettingOk; }
const char* wifiOTA_hostname() { return activeHostname; }
const char* wifiOTA_savedHostnamePrefix() { return savedPrefix; }

bool wifiOTA_saveHostnamePrefix(const char* prefix) {
  if (!storageReady || !prefix || !restMode_isEnabled()) return false;
  const size_t length = strlen(prefix);
  if (!validHostnamePrefix(prefix, length)) return false;
  if (hostnameSettingOk && !legacyHostname && !strcmp(savedPrefix, prefix)) return true;
  HostnameRecord record{};
  record.version = 1;
  memcpy(record.prefix, prefix, length + 1);
  record.checksum = founderStorage::bytesChecksum(&record, offsetof(HostnameRecord, checksum));
  if (!founderStorage::saveFixed(settings, "ota-prefix", record, hostnameSettingOk)) {
    // An uncertain next-boot name must not be advertised as the saved one.
    // Keep the current session and the independently validated Wi-Fi record.
    if (!hostnameSettingOk) savedPrefix[0] = 0;
    return false;
  }
  legacyHostname = false;
  strcpy(savedPrefix, record.prefix);
  return true;
}

static void stopFounderOta() {
  channelSelection.clear();
  if (!otaReady) return;
  ArduinoOTA.end();
  advertisedIp = 0;
  transferProgress = {};
  otaReady = false;
}
#endif

static void connectTo(const WifiCredentials& credentials, bool replacement = false) {
  WiFi.scanDelete();
#if defined(GROVA_FOUNDER_APP)
  if (!station.associate(replacement)) {
    attemptAt = millis();
    stable = false;
    error = "address_driver";
    WiFi.disconnect(false, false);
    return;
  }
#else
  (void)replacement;
  WiFi.disconnect(false, false);
#endif
  // begin() handles network changes itself; do not race an extra disconnect.
#if defined(ARDUINO_ARCH_ESP32)
  beginResult = int(WiFi.begin(credentials.ssid, credentials.password));
#else
  WiFi.begin(credentials.ssid, credentials.password);
#endif
  attemptAt = millis();
  stable = false;
}

static bool openSetup() {
  if (apOpen) return true;
  if (apAttempted && millis() - apAttemptAt < 10000UL) return false;
  apAttempted = true; apAttemptAt = millis();
#if defined(GROVA_FOUNDER_APP)
  // ArduinoOTA listens on every enabled interface. Close it before enabling the setup AP.
  stopFounderOta();
#endif
  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(setupName, setupKey, 1, 0, 2)) {
#if defined(GROVA_FOUNDER_APP)
    WiFi.mode(WIFI_STA);
#endif
    error = "setup_ap_failed";
    return false;
  }
  apOpen = true;
  setupIpText = WiFi.softAPIP().toString();
  if (!directMode) dns.start(53, "*", WiFi.softAPIP());
  closePolicy = ApClosePolicy::None;
  return true;
}

static void closeSetupAfter(ApClosePolicy policy, uint32_t now, uint32_t delayMs) {
  if (closePolicy != policy) {
    closePolicy = policy;
    closeAt = now;
    closeRetry = false;
  }
  if (closeRetry && policy == ApClosePolicy::OfflineRecovery) delayMs = 10000;
  if (trial && policy == ApClosePolicy::OfflineRecovery) return;
  if (now - closeAt < delayMs) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
#if defined(GROVA_FOUNDER_APP)
  if (WiFi.getMode() != WIFI_STA) {
    closeAt = now;
    closeRetry = true;
    return;
  }
#endif
  dns.stop();
  apOpen = false;
  closePolicy = ApClosePolicy::None;
}

static void failTrial(const char* reason) {
  error = reason; state = "failed";
  trial = trialQueued = stable = false;
  memset(&candidate, 0, sizeof(candidate));
  if (haveCurrent) connectTo(current);
  else WiFi.disconnect(false, false);
}

static bool saveCredentials(const WifiCredentials& record) {
#if defined(GROVA_FOUNDER_APP)
  // A new WLAN is always qualified with DHCP. Retire any earlier
  // address first, even for a re-submission of identical credentials.
  if (!station.retire(settings, current.checksum)) return false;
#endif
  return storageReady && founderStorage::writeVerified(settings, "credentials", &record, sizeof(record), true) ==
      founderStorage::StorageWrite::Confirmed;
}

void wifiOTA_begin() {
  credentialAttempt[0] = 0;
#if defined(ARDUINO_ARCH_ESP32)
  static bool eventsRegistered = false;
  if (!eventsRegistered) {
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      // Ignore our deliberate disconnect; retain the radio failure for diagnosis.
      if (info.wifi_sta_disconnected.reason != 8)
        disconnectReason.store(info.wifi_sta_disconnected.reason, std::memory_order_relaxed);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    eventsRegistered = true;
  }
#endif
#if defined(GROVA_FOUNDER_APP)
  stopFounderOta();
#endif
  disconnectReason.store(0, std::memory_order_relaxed);
  current = {}; candidate = {};
  haveCurrent = apOpen = otaReady = trial = trialQueued = stable = false;
  closePolicy = ApClosePolicy::None;
#if defined(GROVA_FOUNDER_APP)
  automaticRecoveryUsed = false;
  station = {};
  dhcpQueued = false;
#endif
  directMode = false;
  wasConnected = scanned = apAttempted = false;
  error = ""; state = "starting"; ipText = setupIpText = "-";
  storageReady = settings.begin("grova-wifi", false);
  const bool storageReadable = storageReady;
#if defined(GROVA_FOUNDER_APP)
  // Configure STA before startup so ACK reception need not wait for a modem wake.
  WiFi.setSleep(false);
#endif
  WiFi.persistent(false); // Only validated credential blobs own persistence.
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
#if defined(GROVA_FOUNDER_APP)
  char suffix[13];
  grovaMacSuffix(ESP.getEfuseMac(), suffix);
  snprintf(setupName, sizeof(setupName), "GROVA-%s", suffix);
  hostnameSettingOk = loadHostnamePrefix();
  snprintf(activeHostname, sizeof(activeHostname), "%s-%s", *savedPrefix ? savedPrefix : "GROVA", suffix);
  lastOtaError = rejectedTransfer = nullptr;
  connectFailed = false;
  channelSelection.clear();
  otaFailureCount = 0;
  transferProgress = failedTransfer = {};
#else
  snprintf(setupName, sizeof(setupName), "GROVA-%06lX", static_cast<unsigned long>(ESP.getEfuseMac() & 0xffffff));
#endif
  memset(setupKey, 0, sizeof(setupKey));
  const auto keyState = storageReady ? founderStorage::probeKey(settings, "setup-key")
                                     : founderStorage::KeyState::Inconsistent;
  if (keyState == founderStorage::KeyState::Inconsistent) storageReady = false;
  const bool keyPresent = keyState == founderStorage::KeyState::Present;
  const size_t keyBytes = keyPresent ? settings.getBytesLength("setup-key") : 0;
  const bool keyRead = keyBytes == sizeof(setupKey) &&
      settings.getBytes("setup-key", setupKey, sizeof(setupKey)) == sizeof(setupKey);
  // Preserve a provisioned key if a temporary read failure hides its contents.
  if (keyPresent && (!keyBytes || (keyBytes == sizeof(setupKey) && !keyRead))) storageReady = false;
  bool keyValid = keyRead && setupKey[SetupKeyLength] == 0;
  const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  for (unsigned i = 0; i < SetupKeyLength && keyValid; ++i) keyValid = setupKey[i] && strchr(alphabet, setupKey[i]);
  if (!keyValid) {
    uint8_t random[12]; esp_fill_random(random, sizeof(random));
    for (unsigned i = 0; i < SetupKeyLength; ++i) setupKey[i] = alphabet[random[i] % (sizeof(alphabet) - 1)];
    setupKey[SetupKeyLength] = 0;
    if (!storageReady || founderStorage::writeVerified(settings, "setup-key", setupKey, sizeof(setupKey), true) !=
        founderStorage::StorageWrite::Confirmed) {
      storageReady = false; error = "storage_unavailable";
    }
  }
  // A compiled network is a fallback only for a confirmed first setup.
  const auto credentials = storageReadable ? founderStorage::probeKey(settings, "credentials")
                                           : founderStorage::KeyState::Inconsistent;
  if (credentials == founderStorage::KeyState::Inconsistent) {
    storageReady = false;
    error = "storage_unavailable";
  } else if (credentials == founderStorage::KeyState::Present) {
    const bool loaded = settings.getBytesLength("credentials") == sizeof(current) &&
      settings.getBytes("credentials", &current, sizeof(current)) == sizeof(current);
    haveCurrent = loaded && wifiCredentialsRecordValid(current);
#if defined(GROVA_FOUNDER_APP)
    directMode = loaded && storageReady && current.version == DirectRecordVersion &&
      current.ssid[0] == 0 && current.password[0] == 0 && current.checksum == wifiCredentialsChecksum(current);
#endif
    if (!haveCurrent && !directMode) { current = {}; error = "saved_credentials_invalid"; }
  } else if (wifiCredentialsValid(WIFI_SSID, WIFI_PASS)) {
    // Existing devices retain their compiled network until a web setup succeeds.
    current.version = 1;
    strcpy(current.ssid, WIFI_SSID); strcpy(current.password, WIFI_PASS);
    current.checksum = wifiCredentialsChecksum(current);
    haveCurrent = true;
  }
#if defined(GROVA_FOUNDER_APP)
  if (storageReady && haveCurrent) station.load(settings, current.checksum);
#endif
  needsSetup = !haveCurrent && !directMode;
  offlineAt = attemptAt = millis();
  if (haveCurrent) { state = "connecting"; connectTo(current); }
  else { state = directMode ? "direct" : "setup"; openSetup(); }
}

#if defined(GROVA_FOUNDER_APP)
unsigned wifiOTA_addressSeconds() { return station.remainingSeconds(millis()); }

bool wifiOTA_canStartAddress() {
  return storageReady && haveCurrent && !apOpen && !directMode && !wifiOTA_isTesting() &&
         wifiOTA_isConnected() && WiFi.getMode() == WIFI_STA && WiFi.SSID() == current.ssid &&
         WiFi.scanComplete() != WIFI_SCAN_RUNNING && founderApp::stationChangeAllowed();
}

bool wifiOTA_startAddress(const stationIpv4::Settings& network) {
  if (!wifiOTA_canStartAddress() || !station.start(network, millis())) return false;
  stopFounderOta();
  state = "address_testing";
  error = "";
  return true;
}

bool wifiOTA_canConfirmAddress() {
  return station.canConfirm(millis()) && !apOpen && WiFi.getMode() == WIFI_STA &&
         WiFi.SSID() == current.ssid && founderApp::stationChangeAllowed();
}

bool wifiOTA_confirmAddress(const char* token) {
  if (!wifiOTA_canConfirmAddress() || !station.confirm(settings, current.checksum, token, millis())) return false;
  state = "connected";
  error = "";
  return true;
}

bool wifiOTA_useDhcp() {
  if (!wifiOTA_canStartAddress() || (!station.fixed() && station.storageOk) ||
      !station.retire(settings, current.checksum)) return false;
  stopFounderOta();
  dhcpQueued = true;
  return true;
}

bool wifiOTA_savedStatic() { return station.fixed(); }
bool wifiOTA_addressSettingsOk() { return storageReady && station.storageOk; }
const char* wifiOTA_addressTrial() { return station.trialId(); }
#endif

void wifiOTA_loop() {
#if defined(GROVA_FOUNDER_APP)
  checkPendingSelection();
  if (station.testing()) {
    const char* failure = station.service(millis(), founderApp::stationChangeAllowed());
    if (!failure) {
      ipText = wifiOTA_isConnected() ? WiFi.localIP().toString() : String("-");
      return;
    }
    station.cancel();
    state = "failed";
    error = failure;
    connectTo(current);
  } else if (dhcpQueued) {
    dhcpQueued = false;
    state = "connecting";
    error = "";
    connectTo(current);
  }
#endif
  if (apOpen && !directMode) dns.processNextRequest();
  if (trialQueued) { trialQueued = false; connectTo(candidate, true); }
  // Starting the radio may consume time. Sample AFTER connectTo updates
  // attemptAt; an older timestamp would underflow the unsigned timeout delta.
  const uint32_t now = millis();
  if (trial) {
    const uint32_t currentIp = static_cast<uint32_t>(WiFi.localIP());
    const bool connected = WiFi.status() == WL_CONNECTED && currentIp != 0;
    if (connected && WiFi.SSID() == candidate.ssid) {
#if defined(GROVA_FOUNDER_APP)
      if (trialIp != currentIp) {
        stable = false;
        trialIp = currentIp;
      }
#endif
      if (!stable) { stable = true; stableAt = now; }
      if (now - stableAt >= 2000UL) {
        if (needsSetup && !restMode_setEnabled(true, true)) failTrial("rest_storage_failed");
        else if (!saveCredentials(candidate)) failTrial("storage_failed");
        else {
          current = candidate; memset(&candidate, 0, sizeof(candidate));
          haveCurrent = true; needsSetup = false; trial = false; directMode = false;
          state = "saved"; error = "";
        }
      }
    } else stable = false;
    if (trial && now - attemptAt >= 30000UL) failTrial("connection_failed");
  }
  const auto address = WiFi.localIP();
  const bool online = WiFi.status() == WL_CONNECTED && static_cast<uint32_t>(address) != 0;
  if (online && !trial && !directMode) {
#if defined(GROVA_FOUNDER_APP)
    automaticRecoveryUsed = false;
#endif
    ipText = address.toString();
    if (strcmp(state, "failed") && strcmp(state, "saved")) state = "connected";
    if (apOpen) closeSetupAfter(ApClosePolicy::Online, now, wifiOTA_setupCloseDelayMs());
#if defined(GROVA_FOUNDER_APP)
    // Update writes directly to the other slot, which may be needed for rollback.
    const bool otaAllowed = !apOpen && WiFi.getMode() == WIFI_STA && !founderApp::bootAcceptanceBlocksOperation();
    // DHCP can change a lease without a station disconnect. Drop the
    // old UDP listener and mDNS registration before serving the new IP.
    if (!otaAllowed || advertisedIp != static_cast<uint32_t>(address)) stopFounderOta();
#else
    constexpr bool otaAllowed = true;
#endif
    if (otaAllowed && !otaReady && !needsSetup) {
#if defined(GROVA_FOUNDER_APP)
      advertisedIp = static_cast<uint32_t>(address);
      ArduinoOTA.setHostname(activeHostname);
      ArduinoOTA.onProgress(updateTransferProgress);
      ArduinoOTA.onEnd([]() {
        channelSelection.clear();
        if (observer) observer(OtaTransferEvent::Finished, transferProgress);
        transferProgress = {};
      });
      ArduinoOTA.onError([](ota_error_t reason) {
        channelSelection.clear();
        if (otaFailureCount < UINT32_MAX) ++otaFailureCount;
        // ArduinoOTA still calls Update.end() after a failed connect. Count
        // both callbacks, but keep the first failure and its byte counts.
        const bool cleanup = connectFailed && reason == OTA_END_ERROR;
        connectFailed = reason == OTA_CONNECT_ERROR;
        if (cleanup) return;
        switch (reason) {
          case OTA_AUTH_ERROR: lastOtaError = "AUTH"; break;
          case OTA_BEGIN_ERROR: lastOtaError = "BEGIN"; break;
          case OTA_CONNECT_ERROR: lastOtaError = "CONNECT"; break;
          case OTA_RECEIVE_ERROR: lastOtaError = "RECEIVE"; break;
          case OTA_END_ERROR: lastOtaError = "END"; break;
          default: lastOtaError = "UNKNOWN"; break;
        }
        const bool started = reason == OTA_CONNECT_ERROR || reason == OTA_RECEIVE_ERROR || reason == OTA_END_ERROR;
        // ArduinoOTA reports a transport error after an application abort.
        if (started && rejectedTransfer) lastOtaError = rejectedTransfer;
        failedTransfer = started ? transferProgress : OtaTransferProgress{};
        if (observer) observer(OtaTransferEvent::Failed, failedTransfer);
        rejectedTransfer = nullptr;
        transferProgress = {};
      });
#else
      ArduinoOTA.setHostname(OTA_HOSTNAME);
#endif
      ArduinoOTA.onStart([]() {
#if defined(GROVA_FOUNDER_APP)
        checkPendingSelection();
        channelSelection.start();
#ifdef GROVA_SIGNED_OTA
        signedTransfer.reset();
#endif
        connectFailed = false;
        transferProgress = {};
        nextProgressStep = 0;
        // The pinned ArduinoOTA version calls onStart after Update.begin
        // and before the first block. abort() makes Update.end() fail.
        const bool paused = founderApp::prepareOtaTransfer();
        rejectedTransfer = !paused ? "PAUSE" : ArduinoOTA.getCommand() != U_FLASH ? "TARGET" : nullptr;
        if (!rejectedTransfer && !selectFounderTarget()) rejectedTransfer = "IMAGE";
        if (rejectedTransfer) Update.abort();
#else
        pump_inhibit();
#endif
      });
      ArduinoOTA.begin(); otaReady = true;
    }
    if (otaReady) ArduinoOTA.handle();
  } else {
#if defined(GROVA_FOUNDER_APP)
    stopFounderOta();
#endif
    ipText = "-";
    if (wasConnected) offlineAt = now;
    bool allowRecovery = now - offlineAt >= 60000UL;
#if defined(GROVA_FOUNDER_APP)
    allowRecovery = allowRecovery && !automaticRecoveryUsed;
#endif
    if (!apOpen && (needsSetup || directMode || allowRecovery)) openSetup();
#if defined(GROVA_FOUNDER_APP)
    if (apOpen && haveCurrent && !directMode) {
      automaticRecoveryUsed = true;
      closeSetupAfter(ApClosePolicy::OfflineRecovery, now, RecoveryWindowMs);
    } else {
      closePolicy = ApClosePolicy::None;
    }
#else
    closePolicy = ApClosePolicy::None;
#endif
    if (!trial && haveCurrent && WiFi.scanComplete() != WIFI_SCAN_RUNNING && millis() - attemptAt >= 30000UL) connectTo(current);
  }
  wasConnected = online;
}

#if defined(GROVA_FOUNDER_APP)
OtaTransferProgress wifiOTA_lastFailedTransfer() { return failedTransfer; }
const char* wifiOTA_lastError() { return lastOtaError; }
uint32_t wifiOTA_otaFailureCount() { return otaFailureCount; }

bool wifiOTA_useDirect() {
  if (!needsSetup || trial || !apOpen || !storageReady || WiFi.scanComplete() == WIFI_SCAN_RUNNING) return false;
  if (!restMode_setEnabled(true, true)) {
    error = "rest_storage_failed";
    return false;
  }
  WifiCredentials next{};
  next.version = DirectRecordVersion;
  next.checksum = wifiCredentialsChecksum(next);
  // The next successful WLAN trial replaces this record atomically.
  if (!saveCredentials(next)) {
    error = "storage_failed";
    return false;
  }
  directMode = true;
  needsSetup = false;
  state = "direct";
  error = "";
  dns.stop();
  return true;
}
#endif
bool wifiOTA_directMode() { return directMode; }
bool wifiOTA_otaReady() {
#if defined(GROVA_FOUNDER_APP)
  if (founderApp::bootAcceptanceBlocksOperation() || apOpen || WiFi.getMode() != WIFI_STA || !advertisedIp ||
      advertisedIp != static_cast<uint32_t>(WiFi.localIP())) return false;
  return otaReady && !needsSetup && !trial && !directMode && WiFi.status() == WL_CONNECTED;
#else
  return otaReady && !needsSetup && !trial && wifiOTA_isConnected();
#endif
}
bool wifiOTA_isConnected() {
  return !directMode && WiFi.status() == WL_CONNECTED && static_cast<uint32_t>(WiFi.localIP()) != 0;
}
int wifiOTA_signalStrengthDbm() {
  if (!wifiOTA_isConnected()) return 0;
  const int rssi = WiFi.RSSI();
  return rssi < 0 ? rssi : 0;
}
const char* wifiOTA_getIP() { return ipText.c_str(); }
bool wifiOTA_setupActive() { return apOpen; }
unsigned wifiOTA_setupCloseDelayMs() {
#if defined(GROVA_FOUNDER_APP)
  if (!strcmp(state, "saved")) return 5000;
#endif
  // Explicit recovery still gives time to edit an existing connection.
  return 60000;
}
bool wifiOTA_requiresSetup() { return needsSetup; }
bool wifiOTA_isTesting() {
#if defined(GROVA_FOUNDER_APP)
  if (station.testing() || dhcpQueued) return true;
#endif
  return trial;
}
bool wifiOTA_storageReady() { return storageReady; }
const char* wifiOTA_setupSSID() { return setupName; }
const char* wifiOTA_setupIP() { return setupIpText.c_str(); }
const char* wifiOTA_setupPassword() { return setupKey; }
const char* wifiOTA_setupState() { return state; }
const char* wifiOTA_setupError() { return error; }
int wifiOTA_beginResult() { return beginResult; }
unsigned wifiOTA_disconnectReason() { return disconnectReason.load(std::memory_order_relaxed); }
const char* wifiOTA_savedSSID() { return haveCurrent ? current.ssid : ""; }

const char* wifiOTA_credentialAttempt() { return credentialAttempt; }

bool wifiOTA_submit(const char* ssid, const char* password) {
  if (wifiOTA_isTesting() || WiFi.scanComplete() == WIFI_SCAN_RUNNING || !storageReady || !wifiCredentialsValid(ssid, password)) return false;
  disconnectReason.store(0, std::memory_order_relaxed);
  candidate = {}; candidate.version = 1;
  strcpy(candidate.ssid, ssid); strcpy(candidate.password, password);
  candidate.checksum = wifiCredentialsChecksum(candidate);
  if (!openSetup()) { memset(&candidate, 0, sizeof(candidate)); return false; }
  // Reusing the SSID does not identify which password trial was saved.
  uint8_t bytes[8];
  esp_fill_random(bytes, sizeof(bytes));
  constexpr char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    credentialAttempt[2 * i] = hex[bytes[i] >> 4];
    credentialAttempt[2 * i + 1] = hex[bytes[i] & 15];
  }
  trial = trialQueued = true;
  if (closePolicy == ApClosePolicy::Online) closePolicy = ApClosePolicy::None;
  state = "testing"; error = "";
  return true;
}

bool wifiOTA_startScan() {
  const uint32_t now = millis();
  if (wifiOTA_isTesting() || WiFi.scanComplete() == WIFI_SCAN_RUNNING || (scanned && now - scanAt < 10000UL)) return false;
  WiFi.scanDelete(); scanAt = now; scanned = true;
  const int result = WiFi.scanNetworks(true, true);
  return result == WIFI_SCAN_RUNNING || result >= 0;
}

bool wifiOTA_requestSetup() {
#if defined(GROVA_FOUNDER_APP)
  if (station.testing() || dhcpQueued) return false;
#endif
  const bool reopening = !apOpen;
  const bool opened = openSetup();
  if (opened) closePolicy = ApClosePolicy::None;
  if (opened && reopening && !trial && wifiOTA_isConnected()) state = "connected";
  return opened;
}
