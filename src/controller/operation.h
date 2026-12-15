#pragma once

namespace founderApp {
bool setRest(bool enabled);
// Inhibit every output before any persistent Pause write.
bool prepareOtaTransfer();
}  // namespace founderApp
