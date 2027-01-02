#pragma once
#ifdef ARDUINO
#error Host-only simulated LED qualification
#endif

namespace founder {
inline unsigned LedPwmHz = 0;
inline unsigned LedPwmQualifiedMask = 0;
}  // namespace founder
