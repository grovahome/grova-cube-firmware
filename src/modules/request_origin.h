#pragma once

#include <WebServer.h>
#include <strings.h>

namespace founderHttp {
// Browser requests made by an embedded controller page carry its own
// origin. Keep the page out of frames controlled by unrelated sites.
inline void protectPage(WebServer& server) {
  server.sendHeader("Content-Security-Policy", "frame-ancestors 'self'");
  server.sendHeader("X-Frame-Options", "SAMEORIGIN");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Referrer-Policy", "no-referrer");
}

#ifdef GROVA_PAIRED_ACCESS
constexpr char Scheme[] = "https://";
constexpr char DefaultPort[] = ":443";
#else
constexpr char Scheme[] = "http://";
constexpr char DefaultPort[] = ":80";
#endif

inline size_t httpAuthorityLength(const char* authority, size_t length) {
  constexpr size_t suffix = sizeof(DefaultPort) - 1;
  if (length >= suffix && memcmp(authority + length - suffix, DefaultPort, suffix) == 0) return length - suffix;
  return length;
}

inline bool requestOriginAllowed(WebServer& server) {
  // A browser can supply Fetch Metadata even when Origin is absent.
  if (server.hasHeader("Sec-Fetch-Site") && server.header("Sec-Fetch-Site") != "same-origin") {
    return false;
  }
  if (!server.hasHeader("Origin")) return true;
  constexpr size_t SchemeLength = sizeof(Scheme) - 1;
  const String origin = server.header("Origin");
  const String host = server.header("Host");
  const size_t hostLength = httpAuthorityLength(host.c_str(), host.length());
  if (hostLength && origin.length() > SchemeLength &&
      memcmp(origin.c_str(), Scheme, SchemeLength) == 0) {
    const char* authority = origin.c_str() + SchemeLength;
    if (httpAuthorityLength(authority, origin.length() - SchemeLength) == hostLength &&
        strncasecmp(authority, host.c_str(), hostLength) == 0) return true;
  }
  return false;
}
}  // namespace founderHttp
