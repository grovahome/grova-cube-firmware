#include <esp_ota_ops.h>
#include "controller/operation.h"
#include "modules/rest_mode.h"

bool otaOutputsInhibited = false;
bool otaFansStopped = false;
bool otaBootBlocked = false;

bool founderApp::bootAcceptanceBlocksOperation() { return otaBootBlocked; }
const char* founderApp::runningImageDigest() { return testOta::digest; }
bool founderApp::requiresExtendedPlanLedger() { return false; }
unsigned otaCompletedTransfers = 0;
void founderApp::rememberOtaTransfer() { ++otaCompletedTransfers; }

bool founderApp::stationChangeAllowed() {
  return restMode_isEnabled() && restMode_settingsReady() && !otaOutputsInhibited;
}

bool founderApp::prepareOtaTransfer() {
  otaOutputsInhibited = true;
  otaFansStopped = true;
  return restMode_setEnabled(true, true);
}
