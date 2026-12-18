#pragma once

namespace founderApp {
bool setRest(bool enabled);
bool stationChangeAllowed();
// A pending or failed boot must preserve the other application slot.
bool bootAcceptanceBlocksOperation();
// Inhibit every output before any persistent Pause write.
bool prepareOtaTransfer();
// Called only after Update.end() has successfully selected the next slot.
void rememberOtaTransfer();
// The digest is verified and cached once at boot. Empty means unavailable.
const char* runningImageDigest();
bool requiresExtendedPlanLedger();
}  // namespace founderApp
