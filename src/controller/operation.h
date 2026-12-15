#pragma once

namespace founderApp {
bool setRest(bool enabled);
bool stationChangeAllowed();
// Inhibit every output before any persistent Pause write.
bool prepareOtaTransfer();
}  // namespace founderApp
