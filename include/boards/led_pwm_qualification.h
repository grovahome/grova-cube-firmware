#pragma once

namespace founder {
// LED-001. No fitted Core S3 revision has a qualified load/frequency yet.
// Channel numbers are OUTPUTS indices. Neither configuration nor API can opt in.
constexpr unsigned LedPwmHz = 0;
constexpr unsigned LedPwmQualifiedMask = 0;
}  // namespace founder
