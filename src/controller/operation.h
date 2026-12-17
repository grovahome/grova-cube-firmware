#pragma once

namespace founderApp {
bool setRest(bool enabled);
bool stationChangeAllowed();
// Inhibit every output before any persistent Pause write.
bool prepareOtaTransfer();
// The digest is verified and cached once at boot. Empty means unavailable.
const char* runningImageDigest();
bool requiresExtendedPlanLedger();
}  // namespace founderApp
