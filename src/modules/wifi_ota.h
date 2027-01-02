#pragma once

#include <stdint.h>

void wifiOTA_begin();
void wifiOTA_loop();

bool wifiOTA_isConnected();
bool wifiOTA_directMode();
#if defined(GROVA_FOUNDER_APP)
#include "modules/station_ipv4.h"
bool wifiOTA_useDirect();
bool wifiOTA_startAddress(const stationIpv4::Settings& network);
bool wifiOTA_confirmAddress(const char* token);
bool wifiOTA_useDhcp();
bool wifiOTA_savedStatic();
bool wifiOTA_addressSettingsOk();
bool wifiOTA_canStartAddress();
unsigned wifiOTA_addressSeconds();
bool wifiOTA_canConfirmAddress();
const char* wifiOTA_addressTrial();
struct OtaTransferProgress {
  uint32_t writtenBytes;
  uint32_t totalBytes;
};
OtaTransferProgress wifiOTA_lastFailedTransfer();
enum class OtaTransferEvent { Progress, Finished, Failed };
using OtaObserver = void (*)(OtaTransferEvent, OtaTransferProgress);
void wifiOTA_setObserver(OtaObserver observer);
void wifiOTA_setUsbProgress(bool enabled);
bool wifiOTA_selectChannelRelease(const char* version);
void wifiOTA_cancelChannelSelection();
const char* wifiOTA_hostname();
const char* wifiOTA_savedHostnamePrefix();
bool wifiOTA_hostnameSettingsOk();
bool wifiOTA_saveHostnamePrefix(const char* prefix);
#endif
// Returns the negative station RSSI in dBm, or zero when unavailable.
int wifiOTA_signalStrengthDbm();
// Coordinator has initialized OTA and is servicing it on a validated WLAN.
bool wifiOTA_otaReady();
// Founder only. Last ArduinoOTA error this boot, or nullptr before an error.
const char* wifiOTA_lastError();
uint32_t wifiOTA_otaFailureCount();
const char* wifiOTA_getIP();
bool wifiOTA_setupActive();
unsigned wifiOTA_setupCloseDelayMs();
bool wifiOTA_requiresSetup();
bool wifiOTA_isTesting();
inline bool wifiOTA_provisioningActive() {
  return wifiOTA_setupActive() && (!wifiOTA_directMode() || wifiOTA_isTesting());
}
bool wifiOTA_storageReady();
const char* wifiOTA_setupSSID();
const char* wifiOTA_setupIP();
const char* wifiOTA_setupPassword();
const char* wifiOTA_setupState();
const char* wifiOTA_setupError();
unsigned wifiOTA_disconnectReason();
int wifiOTA_beginResult();
const char* wifiOTA_savedSSID();
bool wifiOTA_submit(const char* ssid, const char* password);
// Volatile receipt for the last accepted credential trial. No authorization value.
const char* wifiOTA_credentialAttempt();
bool wifiOTA_startScan();

// Open credential recovery without erasing the last validated network.
bool wifiOTA_requestSetup();
