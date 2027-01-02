#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>

#include <initializer_list>
#include <memory>
#include <new>

// Founder serves one request per connection. Pointers into the completed
// frame remain valid until clear(). No socket reads occur in the parser.
namespace founderHttp {
class Request {
 public:
  static constexpr size_t HeaderBytes = 4096, BodyBytes = 16384;
  static constexpr unsigned HeaderCount = 40, ArgumentCount = 16;
  static constexpr uint32_t DeadlineMs = 5000;
  struct Field {
    const char* name;
    const char* value;
  };
  // An optional caller-owned BodyBytes + 1 buffer avoids per-POST allocation.
  explicit Request(char* storage = nullptr) : body(storage) {}
  Request(const Request&) = delete;
  Request& operator=(const Request&) = delete;

  bool post = false;
  uint8_t version = 1;
  const char* path = nullptr;
  Field headers[HeaderCount], args[ArgumentCount];
  unsigned headerCount = 0, argCount = 0;
  size_t length = 0;

  bool started() const { return used != 0; }

  void clear() {
    // Do not retain a previous setup key, form or command in a reusable slot.
    memset(head, 0, used);
    if (body) memset(body, 0, received);
    if (temporary) {
      temporary.reset();
      body = nullptr;
    }
    used = received = length = headerCount = argCount = 0;
    post = form = false;
    version = 1;
    path = nullptr;
  }

  const char* header(const char* name) const {
    for (unsigned i = 0; i < headerCount; ++i) {
      if (!strcasecmp(headers[i].name, name)) return headers[i].value;
    }
    return nullptr;
  }

  // 0 needs another chunk, 200 is ready for dispatch, all other results
  // terminate the request. No data after the declared body is dispatched.
  int feed(const char* bytes, size_t size) {
    if (memchr(bytes, 0, size)) return 400;
    while (!path && size) {
      const char c = *bytes++;
      --size;
      if (used == HeaderBytes) return 431;
      head[used++] = c;
      if (c != '\n' || used < 4 || memcmp(head + used - 4, "\r\n\r\n", 4)) continue;
      head[used] = 0;
      const int error = parseHead();
      if (error) return error;
      if (length && !body) {
        temporary.reset(new (std::nothrow) char[length + 1]);
        body = temporary.get();
        if (!body) return 503;
      }
    }
    if (!path) return used == HeaderBytes ? 431 : 0;
    if (size > length - received) return 400;
    if (size) {
      memcpy(body + received, bytes, size);
      received += size;
    }
    if (received != length) return 0;
    if (!length) return 200;
    body[length] = 0;
    if (form) return arguments(body) ? 200 : 400;
    if (argCount == ArgumentCount) return 400;
    args[argCount++] = {"plain", body};
    return 200;
  }

 private:
  char head[HeaderBytes + 1];
  size_t used = 0, received = 0;
  bool form = false;
  char* body;
  std::unique_ptr<char[]> temporary;

  static int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
  static bool decode(char* text) {
    char* out = text;
    while (*text) {
      char c = *text++;
      if (c == '%') {
        if (!text[0] || !text[1]) return false;
        int hi = digit(text[0]), lo = digit(text[1]);
        if (hi < 0 || lo < 0 || !(hi || lo)) return false;
        c = char(hi * 16 + lo);
        text += 2;
      } else if (c == '+') {
        c = ' ';
      }
      *out++ = c;
    }
    *out = 0;
    return true;
  }
  bool arguments(char* remaining) {
    while (remaining && *remaining) {
      if (argCount == ArgumentCount) return false;
      char* key = remaining;
      remaining = strchr(key, '&');
      if (remaining) *remaining++ = 0;
      char* value = strchr(key, '=');
      if (value) *value++ = 0;
      else value = key + strlen(key);
      if (!*key || !decode(key) || !decode(value) || !strcmp(key, "plain")) return false;
      if (form) {
        if (!strcmp(path, "/api/v1/wifi/address")) {
          if (strcmp(key, "action") && strcmp(key, "device") && strcmp(key, "ip") &&
              strcmp(key, "gateway") && strcmp(key, "mask") && strcmp(key, "dns") &&
              strcmp(key, "trial") && strcmp(key, "confirm")) return false;
        } else if (strcmp(key, "ssid") && strcmp(key, "password")) return false;
        for (unsigned i = 0; i < argCount; ++i) if (!strcmp(key, args[i].name)) return false;
      }
      args[argCount++] = {key, value};
    }
    return true;
  }

  int parseHead() {
    for (size_t i = 0; i < used; ++i) {
      const unsigned char c = head[i];
      if (c == '\r') {
        if (++i >= used || head[i] != '\n') return 400;
      } else if ((c < 32 && c != '\t') || c == 127) return 400;
    }
    char* next = strstr(head, "\r\n");
    *next = 0;
    next += 2;
    post = !strncmp(head, "POST ", 5);
    if (!post && strncmp(head, "GET ", 4)) return 405;
    char* target = head + (post ? 5 : 4);
    char* protocol = strchr(target, ' ');
    if (!protocol || *target != '/' || strchr(target, '\t') || strchr(target, '#')) return 400;
    *protocol++ = 0;
    if (!strcmp(protocol, "HTTP/1.0")) version = 0;
    else if (strcmp(protocol, "HTTP/1.1")) return 400;
    char* query = strchr(target, '?');
    if (query) *query++ = 0;
    path = target;
    while (*next != '\r') {
      if (headerCount == HeaderCount) return 431;
      char* name = next;
      next = strstr(name, "\r\n");
      *next = 0;
      next += 2;
      char* value = strchr(name, ':');
      if (!value || value == name) return 400;
      *value++ = 0;
      if (strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'*+-.^_|~`") != strlen(name) ||
          header(name)) return 400;
      value += strspn(value, " \t");
      char* end = value + strlen(value);
      while (end > value && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
      headers[headerCount++] = {name, value};
    }
    const char* host = header("Host");
    if ((version && !host) || (host && (!*host || strpbrk(host, " \t,/@")))) return 400;
    if (header("Transfer-Encoding")) return 400;
    if (header("Expect")) return 417;
    for (const char* key : {"Origin", "Sec-Fetch-Site", "X-GROVA-Core"}) {
      const char* value = header(key);
      if (value && !*value) return 400;
    }
    if (const char* n = header("Content-Length")) {
      if (!*n) return 400;
      for (; *n; ++n) {
        if (*n < '0' || *n > '9') return 400;
        length = length * 10 + (*n - '0');
        if (length > BodyBytes) return 413;
      }
    }
    if (!post && length) return 400;
    form = post && (!strcmp(path, "/api/v1/wifi") || !strcmp(path, "/api/v1/wifi/address"));
    if (form) {
      if (query) return 400;
      if (length > 512) return 413;
      constexpr char type[] = "application/x-www-form-urlencoded";
      const char* mime = header("Content-Type");
      if (!mime || strncasecmp(mime, type, sizeof(type)-1)) return 415;
      mime += sizeof(type)-1;
      mime += strspn(mime, " \t");
      if (*mime && *mime != ';') return 415;
    }
    return arguments(query) ? 0 : 400;
  }
};
}  // namespace founderHttp
