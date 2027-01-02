#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <new>
#include "controller/history_number.h"

namespace founderMonitor {
// Loop task only. No flash writes, ISR access, browser dependency or internal RAM fallback.
struct Point {
  uint32_t up, heap, psram;
  int16_t chipTenths;  // INT16_MIN if unavailable.
  int8_t cpu[2];       // -1 if unavailable.
};

class Log {
 public:
  static constexpr unsigned Capacity = 288, Interval = 300;
  enum Warning : uint8_t {
    Heap = 1, Psram = 2, Cpu0 = 4, Cpu1 = 8, Chip = 16, Peak = 32, HeapTrend = 64, PsramTrend = 128
  };

  void observe(const Point& point, uint32_t peakUs) {
    while (count && point.up - oldest().up >= 86400) --count;
    if (!count || point.up - recent(0).up >= Interval) {
      rows[next] = point;
      next = (next + 1) % Capacity;
      if (count < Capacity) ++count;
      ++revision;
    }
    // Sustained notices require three successive, valid sampler windows.
    uint8_t flags = 0;
    if (point.heap < 128 * 1024) flags |= Heap;
    if (point.psram < 512 * 1024) flags |= Psram;
    const bool high[] = {point.cpu[0] >= 90, point.cpu[1] >= 90, point.chipTenths >= 750, peakUs >= 750000};
    for (unsigned i = 0; i < 4; ++i) {
      if (!high[i]) streak[i] = 0;
      else if (streak[i] < 3) ++streak[i];
      if (streak[i] == 3) flags |= Cpu0 << i;
    }
    if (decline(&Point::heap, 16384, point.heap)) flags |= HeapTrend;
    if (decline(&Point::psram, 131072, point.psram)) flags |= PsramTrend;
    // Freeze the onset and the lead-up, even if the five-minute ring later wraps.
    if (flags & ~active) {
      incident.flags = flags;
      incident.sample = point;
      incident.peakUs = peakUs;
      incident.count = 0;
      for (unsigned i = 0; i < count && incident.count < 7; ++i)
        if (recent(i).up != point.up) incident.before[incident.count++] = recent(i);
      ++revision;
    }
    active = flags;
  }

  void interrupted() { memset(streak, 0, sizeof(streak)); active = 0; }

  void append(JsonObject out) const {
    out["log_revision"] = revision;
    if (count) out["log_up"] = recent(0).up;
    out["log_warnings"] = active;
    if (incident.flags) out["incident_up"] = incident.sample.up;
  }

  bool write(String& out, const char* cube, const char* boot) const {
    // Both IDs come from the firmware, never from request parameters.
    const int64_t start = esp_timer_get_time();
    const size_t limit = 320 + (count + 8) * 52;
    static_assert(320 + (Capacity + 8) * 52 <= 16384, "One transfer chunk maximum");
    if (!cube || !*cube || strlen(cube) > 64 || !boot || strlen(boot) != 16 ||
        !out.reserve(limit) || !out.concat(R"({"version":1,"cube_id":")") ||
        !out.concat(cube) || !out.concat(R"(","boot_session_id":")") || !out.concat(boot) ||
        !out.concat(R"(","revision":)") || !out.concat(revision) || !out.concat(",\"rows\":[")) return false;
    for (unsigned i = 0; i < count; ++i) {
      if (!(i % 16) && esp_timer_get_time() - start >= 15000) return false;
      if ((i && !out.concat(',')) || !writePoint(out, recent(count - 1 - i))) return false;
    }
    if (!out.concat("],\"incident\":")) return false;
    if (!incident.flags) return out.concat("null}");
    if (!out.concat("{\"flags\":") || !out.concat(unsigned(incident.flags)) ||
        !out.concat(",\"peak_us\":") || !out.concat(incident.peakUs) ||
        !out.concat(",\"sample\":") || !writePoint(out, incident.sample) ||
        !out.concat(",\"before\":[")) return false;
    for (unsigned i = incident.count; i; --i)
      if ((i != incident.count && !out.concat(',')) || !writePoint(out, incident.before[i - 1])) return false;
    return out.concat("]}}");
  }

 private:
  uint32_t revision = 0;
  unsigned next = 0, count = 0;
  uint8_t streak[4]{}, active = 0;
  Point rows[Capacity];
  struct {
    uint8_t flags = 0, count = 0;
    uint32_t peakUs;
    Point sample, before[7];
  } incident;

  const Point& recent(unsigned ago) const { return rows[(next + Capacity - 1 - ago) % Capacity]; }
  const Point& oldest() const { return recent(count - 1); }

  // Mirror the browser trend check. Require a fall in both halves, not a single allocation.
  bool decline(uint32_t Point::*key, uint32_t threshold, uint32_t now) const {
    if (count < 7) return false;
    unsigned falls = 0;
    for (unsigned i = 6; i; --i) {
      const auto& a = recent(i);
      const auto& b = recent(i - 1);
      if (b.up - a.up > Interval + 12 || b.*key > a.*key + threshold / 8) return false;
      if (a.*key > b.*key) ++falls;
    }
    const auto first = recent(6).*key, mid = recent(3).*key, last = recent(0).*key;
    return falls >= 5 && first >= mid + threshold / 4 && mid >= last + threshold / 4 &&
           first >= last + threshold && now <= last + threshold / 4;
  }

  // Avoid a second full JSON tree or hundreds of temporary Strings. Maximum
  // [10 digits,null,null,-400,10 digits,10 digits] plus a terminator.
  static bool writePoint(String& output, const Point& p) {
    char row[52], digits[11];
    auto* cursor = row;
    const auto number = [&](uint32_t value) {
      const auto* end = digits + 10;
      const char* from = founderHistory::unsignedDigits(digits + 10, value);
      while (from != end) *cursor++ = *from++;
    };
    const auto measured = [&](int n, int missing) {
      *cursor++ = ',';
      if (n == missing) { memcpy(cursor, "null", 4); cursor += 4; }
      else {
        if (n < 0) { *cursor++ = '-'; n = -n; }
        number(n);
      }
    };
    *cursor++ = '[';
    number(p.up);
    measured(p.cpu[0], -1);
    measured(p.cpu[1], -1);
    measured(p.chipTenths, INT16_MIN);
    *cursor++ = ',';
    number(p.heap);
    *cursor++ = ',';
    number(p.psram);
    *cursor++ = ']';
    *cursor = 0;
    return output.concat(row, cursor - row);
  }
};
static_assert(sizeof(Log) <= 5 * 1024, "Monitor log exceeds PSRAM budget");

inline Log*& recorder() {
  static Log* instance = nullptr;
  return instance;
}

inline void allocateLog() {
  if (recorder()) return;
  auto* storage = heap_caps_malloc(sizeof(Log), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (storage) recorder() = new (storage) Log;
}

inline int historyJson(String& output, const char* cube, const char* boot) {
  output = "";
  if (recorder() && recorder()->write(output, cube, boot)) return 200;
  output = static_cast<const char*>(nullptr);  // Allow the standard 503 fallback, never a partial body.
  return 503;
}
}  // namespace founderMonitor
