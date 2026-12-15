#include "controller/operation.h"
#include "modules/rest_mode.h"

bool otaOutputsInhibited = false;
bool otaFansStopped = false;

bool founderApp::stationChangeAllowed() {
  return restMode_isEnabled() && restMode_settingsReady() && !otaOutputsInhibited;
}

bool founderApp::prepareOtaTransfer() {
  otaOutputsInhibited = true;
  otaFansStopped = true;
  return restMode_setEnabled(true, true);
}
