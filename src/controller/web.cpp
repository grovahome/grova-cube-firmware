#include "controller/web.h"

#include <Arduino.h>
#include <WebServer.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <esp32s3/rom/miniz.h>
#include <lwip/sockets.h>
#include <strings.h>

#include <cerrno>
#include <memory>

#include "controller/app.h"
#include "controller/access.h"
#include "controller/output_test.h"
#include "controller/automation.h"
#include "controller/dashboard_layout.h"
#include "controller/equipment.h"
#include "controller/devices.h"
#include "controller/event_log.h"
#include "controller/history.h"
#include "controller/monitor_log.h"
#include "controller/http_request.h"
#include "controller/https.h"
#include "controller/json_response.h"
#include "controller/profile_bindings.h"
#include "controller/virtual_sensors.h"
#include "modules/request_origin.h"
#include "modules/wifi_ota.h"
#include "modules/wifi_web.h"
namespace founderWeb {
namespace {
DashboardTiming dashboard;
InputTiming input;
constexpr char HistoryBusy[] = R"({"error":"HISTORY_BUSY"})";
void recordReadStep(int64_t started) {
  const auto elapsed = esp_timer_get_time() - started;
  if (elapsed > input.maxStepUs) input.maxStepUs = elapsed > UINT32_MAX ? UINT32_MAX : uint32_t(elapsed);
}
void increment(uint32_t& value) {
  if (value != UINT32_MAX) ++value;
}
#include "grova_dashboard.inc"
// Gzip clients use flash directly. Only an identity reader needs a rolling
// dictionary. Retain its bytes through partial sends and TLS WANT_WRITE.
struct DashboardDecoder {
  static constexpr size_t Header = 10, Trailer = 8;
  size_t input = Header, decoded = 0;
  tinfl_decompressor stream;
  uint8_t window[DashboardWindow];

  DashboardDecoder() { tinfl_init(&stream); }
  struct Free {
    void operator()(DashboardDecoder* decoder) const {
      decoder->~DashboardDecoder();
      heap_caps_free(decoder);
    }
  };
  static DashboardDecoder* create() {
    void* mem = heap_caps_malloc(sizeof(DashboardDecoder), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return mem ? new (mem) DashboardDecoder : nullptr;
  }

  const char* read(size_t offset, size_t& count) {
    if (offset == decoded) {
      size_t available = sizeof(DashboardGzip) - 1 - Trailer - input;
      size_t bytes = sizeof(window);
      const auto status = tinfl_decompress(&stream,
          reinterpret_cast<const uint8_t*>(DashboardGzip) + input, &available,
          window, window, &bytes, 0);
      input += available;
      const size_t expected = min(sizeof(window), DashboardBytes - decoded);
      if (bytes != expected || status != (decoded + bytes == DashboardBytes ?
                                         TINFL_STATUS_DONE : TINFL_STATUS_HAS_MORE_OUTPUT))
        return nullptr;
      decoded += bytes;
    }
    count = decoded - offset;
    return reinterpret_cast<const char*>(window) + offset % sizeof(window);
  }
};
static_assert(sizeof(DashboardDecoder) <= 32 * 1024, "Identity dashboard workspace exceeds 32 KiB");
const char BundledProfileCatalog[] PROGMEM =
#include "grova_profile_catalog.inc"
;
}

class FounderWebServer final : public WebServer {
 public:
  using WebServer::WebServer;

#ifdef GROVA_PAIRED_ACCESS
  founderAccess::Role requestRole = founderAccess::Role::None;
#endif
  void prepareRequests() {
    lastPrepareMs = millis();
    input.slots = input.externalSlots = 0;
    for (auto& slot : requests) {
      slot.prepare();
      if (slot.frame) ++input.slots;
      if (slot.external) ++input.externalSlots;
    }
  }

  // The framework's handleClient() reads to the end of the request in a
  // single call. Instead, accept at most one peer and service one slot per
  // pass. Each slot has an absolute deadline, including the first byte.
  void advanceRequest() {
    const auto started = esp_timer_get_time();
    // A transient allocation failure during startup must not require a
    // reboot. Revisit only missing receivers and retain partial requests.
    if (input.slots < RequestSlots && uint32_t(millis()) - lastPrepareMs >= PrepareRetryMs)
      prepareRequests();
    for (auto& pending : requests) {
#ifdef GROVA_PAIRED_ACCESS
      // The pinned SDK allocates TLS record buffers in internal RAM.
      // All requests and transfers share the same two-session limit.
      if (input.active + dashboard.active + historyActive() >= RequestSlots) break;
#endif
      if (pending.active || !pending.frame) continue;
      pending.client = _server.available();
      if (pending.client.fd() >= 0) {
#ifdef GROVA_PAIRED_ACCESS
        pending.tls.start(pending.client.fd());
#endif
        pending.active = true;
        pending.started = millis();
        if (++input.active > input.maxActive) input.maxActive = input.active;
      }
      break;
    }
    for (unsigned i = 0; i < RequestSlots; ++i) {
      auto& pending = requests[nextRequest];
      nextRequest = (nextRequest + 1) % RequestSlots;
      if (!pending.active) continue;
#ifdef GROVA_PAIRED_ACCESS
      // Do not release the socket or session while the worker still owns it.
      if (pending.tls.handshaking()) {
        recordReadStep(started);
        return;
      }
#endif
      int status = 0;
      const int socket = pending.client.fd();
      const auto elapsed = [&]() { return uint32_t(millis()) - pending.started; };
      if (socket < 0) {
        increment(input.errors);
      } else if (elapsed() >= founderHttp::Request::DeadlineMs) {
        increment(pending.frame->started() ? input.timeouts : input.idle);
      } else {
#ifdef GROVA_PAIRED_ACCESS
        const int count = pending.tls.read(incoming, sizeof(incoming));
#else
        const int count = lwip_recv(socket, incoming, sizeof(incoming), MSG_DONTWAIT);
#endif
        if (count < 0) {
          if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            recordReadStep(started);
            return;
          }
          increment(input.errors);
        } else if (!count) {
          increment(pending.frame->started() ? input.disconnected : input.idle);
        } else {
          if (!pending.frame->started()) pending.generation = founderApp::operationGeneration();
          status = pending.frame->feed(incoming, count);
          memset(incoming, 0, count);
          if (elapsed() >= founderHttp::Request::DeadlineMs) {
            increment(input.timeouts);
            status = 0;
          } else if (!status) {
            recordReadStep(started);
            return;
          } else {
            increment(status == 200 ? input.complete : input.rejected);
          }
        }
      }
      --input.active;
      const auto lifetime = elapsed();
      if (lifetime > input.maxElapsedMs) input.maxElapsedMs = lifetime;
      recordReadStep(started);
      if (status) {
        _currentClient = pending.client;
        dispatchGeneration = &pending.generation;
#ifdef GROVA_PAIRED_ACCESS
        activeTls = &pending.tls;
#endif
        dispatch(*pending.frame, status);
#ifdef GROVA_PAIRED_ACCESS
        activeTls = nullptr;
#endif
        dispatchGeneration = nullptr;
        _currentClient = {};
      }
#ifdef GROVA_PAIRED_ACCESS
      // A synchronous response cannot extend its send budget for an alert.
      if (status && pending.client.fd() >= 0) pending.tls.close();
      pending.tls = {};
#endif
      // A dashboard or history transfer may still own a copy of this client.
      pending.client = {};
      pending.frame->clear();
      pending.active = false;
      return;
    }
  }

  uint32_t commandGeneration() const {
    return dispatchGeneration ? *dispatchGeneration : founderApp::operationGeneration();
  }

  bool sendBoundedJson(int status, const String& body, const char* programBody = nullptr, size_t binaryLength = 0) {
    boundedSendActive = true;
    failure = {};
    headerSent = false;
    boundedSendStarted = millis();
    if (binaryLength) send_P(status, "application/json", programBody, binaryLength);
    else if (programBody) send_P(status, "application/json", programBody);
    else send(status, "application/json", body);
    boundedSendActive = false;
    return !failure.reason;
  }

  const founderApp::HttpWriteFailure& writeFailure() const { return failure; }

#ifdef GROVA_PAIRED_ACCESS
  // There is no ArduinoOTA listener in the paired build.
  void startOtaWatch() {
    sendHeader("Cache-Control", "no-store");
    sendBoundedJson(503, {}, R"({"error":"OTA_WATCH_UNAVAILABLE"})");
  }
  void advanceOtaWatch() {}
  void sendOtaEvent(OtaTransferEvent, OtaTransferProgress) {}
#else
  void startOtaWatch() {
    if (watch.active || !wifiOTA_otaReady()) {
      sendHeader("Cache-Control", "no-store");
      sendBoundedJson(503, {}, R"({"error":"OTA_WATCH_UNAVAILABLE"})");
      return;
    }
    // Close-delimited NDJSON. The first line binds the stream to this boot.
    char response[320];
    const int length = snprintf(response, sizeof(response),
        "HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\n"
        "Connection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Cross-Origin-Resource-Policy: same-origin\r\n\r\n"
        "{\"state\":\"ready\",\"boot\":\"%s\"}\n", founderApp::bootSession());
    const int fd = _currentClient.fd();
    if (fd < 0 || length <= 0 || size_t(length) >= sizeof(response) ||
        lwip_send(fd, response, length, MSG_DONTWAIT) != length) {
      _currentClient.stop();
      return;
    }
    watch.client = _currentClient;
    watch.started = watch.checked = millis();
    watch.active = true;
    watch.finished = false;
  }

  void advanceOtaWatch() {
    if (!watch.active) return;
    const uint32_t now = millis();
    const int fd = watch.client.fd();
    if (!watch.finished && fd >= 0 && wifiOTA_otaReady() && now - watch.started < WatchMs) {
      if (now - watch.checked < 250) return;
      watch.checked = now;
      // No pipelined commands. Also release a cancelled browser before the timeout.
      char extra;
      if (lwip_recv(fd, &extra, 1, MSG_DONTWAIT) < 0 &&
          (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return;
    }
    watch.client.stop();
    watch.active = false;
  }

  // ArduinoOTA owns the loop during the transfer. Never dispatch HTTP here.
  // One short or blocked write retires the observer without retrying or closing
  // a socket from inside Update. The main loop handles cleanup on return.
  void sendOtaEvent(OtaTransferEvent event, OtaTransferProgress progress) {
    if (!watch.active || watch.finished) return;
    const int fd = watch.client.fd();
    if (fd < 0 || uint32_t(millis()) - watch.started >= WatchMs) {
      watch.finished = true;
      return;
    }
    const char* state = event == OtaTransferEvent::Progress ? "progress" :
                        event == OtaTransferEvent::Finished ? "finished" : "failed";
    char line[100];
    const int length = snprintf(line, sizeof(line),
        "{\"state\":\"%s\",\"written\":%u,\"total\":%u}\n", state,
        unsigned(progress.writtenBytes), unsigned(progress.totalBytes));
    if (length <= 0 || size_t(length) >= sizeof(line) ||
        lwip_send(fd, line, length, MSG_DONTWAIT) != length || event != OtaTransferEvent::Progress)
      watch.finished = true;
  }

#endif
  void startDashboard(bool gzip) {
    for (auto& page : pages) {
      if (page.body) continue;
      if (!gzip) {
        page.decoder.reset(DashboardDecoder::create());
        if (!page.decoder) break;
      }
      founderHttp::protectPage(*this);
      sendHeader("Vary", "Accept-Encoding");
      if (gzip) sendHeader("Content-Encoding", "gzip");
      const size_t size = gzip ? sizeof(DashboardGzip) - 1 : DashboardBytes;
      if (!startTransfer(page, 200, "text/html; charset=utf-8", DashboardGzip, size)) {
        page.decoder.reset();
        increment(dashboard.errors);
        return;
      }
      ++dashboard.active;
      return;
    }
    increment(dashboard.busy);
    sendHeader("Retry-After", "1");
    sendHeader("Cache-Control", "no-store");
    sendBoundedJson(503, {}, R"({"error":"DASHBOARD_BUSY"})");
  }

  void advanceDashboard() {
    // At most one nonblocking send in total. A stalled client yields its turn.
    for (unsigned i = 0; i < PageSlots; ++i) {
      auto& page = pages[nextPage];
      nextPage = (nextPage + 1) % PageSlots;
      if (page.body) {
        const auto startUs = esp_timer_get_time();
        const auto result = page.step(PageBudgetMs);
        if (Transfer::finished(result)) {
          --dashboard.active;
          if (result == Step::Expired) increment(dashboard.timeouts);
          else if (result == Step::Complete) increment(dashboard.completed);
          else increment(dashboard.errors);
          const uint32_t elapsed = uint32_t(millis()) - page.started;
          if (elapsed > dashboard.maxElapsedMs) dashboard.maxElapsedMs = elapsed;
          page.release();
        }
        const auto step = esp_timer_get_time() - startUs;
        if (step > dashboard.maxStepUs)
          dashboard.maxStepUs = step > UINT32_MAX ? UINT32_MAX : uint32_t(step);
        return;
      }
    }
  }

  bool historyActive() const { return history.transfer.body != nullptr; }

  template<class Build>
  void startHistory(founderApp::HistoryRoute route, Build build) {
    if (historyActive()) {
      // One retained JSON buffer for all tiers. Never build a second large
      // response while the first client is still draining its snapshot.
      sendHeader("Retry-After", "1");
      const auto started = uint32_t(esp_timer_get_time());
      // A congested second reader must not block control either.
      failOnBackpressure = true;
      const bool sent = sendBoundedJson(503, {}, HistoryBusy);
      failOnBackpressure = false;
      founderApp::recordHistoryHttp(route, {503, sizeof(HistoryBusy) - 1, 0, uint32_t(esp_timer_get_time()) - started, !sent});
      return;
    }
    history.route = route;
    const auto started = uint32_t(esp_timer_get_time());
    const auto status = unsigned(build(history.output));
    history.sendStart = esp_timer_get_time();
    const char* fallback = nullptr;
    if (status == 503) {
      if (!history.output.length() || history.output == founderHistory::HistoryMemoryError)
        fallback = founderHistory::HistoryMemoryError;
      else if (history.output == HistoryBusy) fallback = HistoryBusy;
    }
    // Replacing a partial JSON document with a short error retains the
    // original allocation in Arduino String. Free it before a stalled send.
    if (fallback) history.output = static_cast<const char*>(nullptr);
    const char* data = fallback ? fallback : history.output.c_str();
    const size_t bytes = fallback ? strlen(fallback) : history.output.length();
    history.sample = {status, uint32_t(bytes), history.sendStart - started, 0, false};
    if (!data || !bytes || !startTransfer(history.transfer, status, "application/json", data, bytes)) {
      finishHistory(false);
      return;
    }
    history.lastProgress = history.transfer.started;
    advanceHistory();
  }

  void advanceHistory() {
    if (!historyActive()) return;
    // Bound each turn even on a writable socket. Backpressure always yields
    // immediately. A 5760-byte TCP window can take more than 250 ms to
    // drain a full history. Limit both idle time and total buffer lifetime.
    const auto started = uint32_t(esp_timer_get_time());
    for (unsigned i = 0; i < 4 && uint32_t(esp_timer_get_time()) - started < 2000; ++i) {
      founderOutputTest::loop();
      if (uint32_t(millis()) - history.lastProgress >= SendBudgetMs) {
        finishHistory(false);
        return;
      }
      const auto result = history.transfer.step(HistoryBudgetMs);
      if (result == Step::Wait) return;
      if (Transfer::finished(result)) {
        finishHistory(result == Step::Complete);
        return;
      }
      history.lastProgress = millis();
    }
  }

 protected:
  size_t _currentClientWrite(const char* bytes, size_t length) override {
#ifdef GROVA_PAIRED_ACCESS
    if (!boundedSendActive || !activeTls) return 0;
#else
    if (!boundedSendActive) return WebServer::_currentClientWrite(bytes, length);
#endif
    if (failure.reason) return 0;
    const int socket = _currentClient.fd();
    size_t written = 0;
    const char* reason = socket < 0 ? "no_socket" : "deadline";
    // Header and body share one budget. WebServer otherwise retries each
    // write independently, and ignores a short write when sending the body.
    while (socket >= 0 && written < length &&
           uint32_t(millis()) - boundedSendStarted < SendBudgetMs) {
      // This loop can span the end of a supervised OLED port test.
      founderOutputTest::loop();
#ifdef GROVA_PAIRED_ACCESS
      const auto sent = activeTls->write(bytes + written, length - written);
#else
      const auto sent = lwip_send(socket, bytes + written, length - written, MSG_DONTWAIT);
#endif
      if (sent > 0) {
        written += size_t(sent);
      } else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
        if (failOnBackpressure) { reason = "busy"; break; }
        delay(1);
      } else {
        reason = sent == 0 ? "zero_write" : "socket_error";
        break;
      }
    }
    founderOutputTest::loop();
    if (written != length) {
      failure = {reason, uint32_t(length), uint32_t(written), headerSent ? "body" : "header"};
#ifdef GROVA_PAIRED_ACCESS
      // A shared WiFiClient may still own the descriptor. After WANT_WRITE
      // either retry the original buffer or discard TLS without close_notify.
      *activeTls = {};
#endif
      _currentClient.stop();
    } else {
      headerSent = true;
    }
    return written;
  }

  size_t _currentClientWrite_P(const char* bytes, size_t length) override {
    // On the ESP32 the program-memory response is memory-mapped.
#ifndef GROVA_PAIRED_ACCESS
    if (!boundedSendActive) return WebServer::_currentClientWrite_P(bytes, length);
#endif
    return _currentClientWrite(bytes, length);
  }

 private:
  static constexpr unsigned RequestSlots = 2;
  static constexpr uint32_t PrepareRetryMs = 5000;
  uint32_t lastPrepareMs = 0;
#ifdef GROVA_PAIRED_ACCESS
  founderHttps::Session* activeTls = nullptr;
#endif
  struct PendingRequest {
#ifdef GROVA_PAIRED_ACCESS
    founderHttps::Session tls;
#endif
    decltype(_currentClient) client{};
    using Frame = founderHttp::Request;
    static_assert(sizeof(Frame) <= 5 * 1024, "HTTP input header budget");
    Frame* frame = nullptr;
    void* external = nullptr;

    void prepare() {
      if (frame) return;
      // Reserve one complete input frame per slot in PSRAM. Without PSRAM,
      // keep only the header and allocate an exact-sized POST body on demand.
      external = heap_caps_malloc(sizeof(Frame) + Frame::BodyBytes + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (external) frame = new (external) Frame(static_cast<char*>(external) + sizeof(Frame));
      else frame = new (std::nothrow) Frame;
    }
    ~PendingRequest() {
      if (external) {
        frame->~Frame();
        heap_caps_free(external);
      } else delete frame;
    }

    uint32_t started = 0, generation = 0;
    bool active = false;
  };
  const uint32_t* dispatchGeneration = nullptr;
  PendingRequest requests[RequestSlots];
  unsigned nextRequest = 0;
  char incoming[1024];
  RequestArgument arguments[founderHttp::Request::ArgumentCount];

  // Populate only the protected fields consumed by the pinned WebServer's
  // route, argument, header and response helpers. No unverified short copies.
  bool install(const founderHttp::Request& frame) {
    _currentMethod = frame.post ? HTTP_POST : HTTP_GET;
    _currentUri = frame.path;
    if (_currentUri.length() != strlen(frame.path)) return false;
    _clientContentLength = frame.length;
    for (int i = 0; i < _headerKeysCount; ++i) {
      auto& field = _currentHeaders[i];
      if (!field.key.length()) return false;
#ifdef GROVA_PAIRED_ACCESS
      // The bounded frame is cleared after dispatch. Do not copy credentials
      // to WebServer's dynamic header Strings.
      if (!strcasecmp(field.key.c_str(), "Authorization")) continue;
#endif
      const char* value = frame.header(field.key.c_str());
      if (!value) continue;
      field.value = value;
      if (field.value.length() != strlen(value)) return false;
    }
    for (unsigned i = 0; i < frame.argCount; ++i) {
      const auto& source = frame.args[i];
      auto& dest = arguments[i];
      dest.key = source.name;
      dest.value = source.value;
      if (dest.key.length() != strlen(source.name) || dest.value.length() != strlen(source.value)) return false;
    }
    _currentArgCount = frame.argCount;
    _currentArgs = arguments;
    _currentHandler = _firstHandler;
    while (_currentHandler && !_currentHandler->canHandle(_currentMethod, _currentUri))
      _currentHandler = _currentHandler->next();
    return true;
  }

  void dispatch(const founderHttp::Request& frame, int status) {
    _currentVersion = frame.version;
    _contentLength = CONTENT_LENGTH_NOT_SET;
    _chunked = false;
#ifdef GROVA_PAIRED_ACCESS
    if (status == 200) {
      requestRole = founderAccess::httpRole(frame.header("Authorization"));
      if (requestRole == founderAccess::Role::None) status = 401;
      else if (!founderAccess::mayRequest(requestRole, frame.post, frame.path)) status = 403;
    }
#endif
    if (status == 200 && !install(frame)) status = 503;
    if (status == 200) {
      // The shared setup handlers also use send()/send_P() directly.
      boundedSendActive = true;
      boundedSendStarted = millis();
      headerSent = false;
      failure = {};
      _handleRequest();
      boundedSendActive = false;
    } else {
      sendHeader("Cache-Control", "no-store");
#ifdef GROVA_PAIRED_ACCESS
      if (status == 401 || status == 403) {
        if (status == 401) sendHeader("WWW-Authenticate", "Basic realm=\"GROVA Core\"");
        sendBoundedJson(status, {}, status == 401 ? R"({"ok":false,"error":"ACCESS_REQUIRED"})"
                                                  : R"({"ok":false,"error":"ACCESS_ROLE"})");
      } else
#endif
      if (status == 413 && frame.path && !strcmp(frame.path, "/api/v1/control"))
        sendBoundedJson(400, {}, R"({"ok":false,"message":"Invalid command JSON","error":"REQUEST_BODY_TOO_LARGE"})");
      else
        sendBoundedJson(status, {}, R"({"ok":false,"error":"HTTP_REQUEST"})");
    }
#ifdef GROVA_PAIRED_ACCESS
    requestRole = founderAccess::Role::None;
#endif
    for (unsigned i = 0; i < frame.argCount; ++i) arguments[i] = {};
    for (int i = 0; i < _headerKeysCount; ++i) _currentHeaders[i].value = String();
    _currentHandler = nullptr;
    _currentArgs = nullptr;
    _currentArgCount = 0;
    _currentUri = String();
    _responseHeaders = String();
  }

#ifndef GROVA_PAIRED_ACCESS
  static constexpr uint32_t WatchMs = 120000;
  struct OtaWatch {
    decltype(_currentClient) client{};
    uint32_t started = 0, checked = 0;
    bool active = false, finished = false;
  };
  OtaWatch watch;
#endif
  static constexpr unsigned PageSlots = 2;
  static constexpr uint32_t PageBudgetMs = 5000;
  static constexpr size_t TransferChunk = 16 * 1024;
  static_assert(DashboardWindow <= TransferChunk, "Limit one decode window per turn");
  enum class Step { Progress, Wait, Complete, Expired, Failed };
  struct Transfer {
#ifdef GROVA_PAIRED_ACCESS
    founderHttps::Session tls;
#endif
    decltype(_currentClient) client{};
    String header;
    std::unique_ptr<DashboardDecoder, DashboardDecoder::Free> decoder;
    const char* body = nullptr;
    size_t offset = 0, length = 0;
    uint32_t started = 0;

    static bool finished(Step result) { return result != Step::Progress && result != Step::Wait; }

    Step step(uint32_t budgetMs) {
      if (uint32_t(millis()) - started >= budgetMs) return Step::Expired;
      const int socket = client.fd();
      if (socket < 0) return Step::Failed;
      const size_t total = header.length() + length;
      if (offset < total) {
        const bool inHeader = offset < header.length();
        const size_t remaining = (inHeader ? header.length() : total) - offset;
        size_t count = remaining < TransferChunk ? remaining : TransferChunk;
        const char* data = nullptr;
        if (inHeader) data = header.c_str() + offset;
        else if (decoder) data = decoder->read(offset - header.length(), count);
        else data = body + (offset - header.length());
        if (!data || !count || count > remaining) return Step::Failed;
#ifdef GROVA_PAIRED_ACCESS
        const auto sent = tls.write(data, count);
#else
        const auto sent = lwip_send(socket, data, count, MSG_DONTWAIT);
#endif
        if (sent < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return Step::Wait;
        if (sent <= 0) return Step::Failed;
        offset += size_t(sent);
#ifndef GROVA_PAIRED_ACCESS
        if (offset == total) return Step::Complete;
#endif
        return Step::Progress;
      }
#ifdef GROVA_PAIRED_ACCESS
      const auto result = tls.close();
      if (result == founderHttps::Session::Close::Pending) return Step::Wait;
      if (result != founderHttps::Session::Close::Complete) return Step::Failed;
#endif
      return Step::Complete;
    }

    void release() {
#ifdef GROVA_PAIRED_ACCESS
      tls = {};
#endif
      client.stop();
      decoder.reset();
      body = nullptr;
      header = "";
    }
  };
  Transfer pages[PageSlots];
  unsigned nextPage = 0;
  static constexpr uint32_t HistoryBudgetMs = 1000;
  struct HistoryTransfer {
    Transfer transfer;
    String output;
    founderApp::HistoryRoute route;
    founderApp::HttpResponseSample sample;
    uint32_t sendStart, lastProgress;
  } history{};

  bool startTransfer(Transfer& transfer, unsigned status, const char* type, const char* data, size_t length) {
    transfer.started = millis();
    _prepareHeader(transfer.header, status, type, length);
    if (transfer.header.length() < 4 ||
        memcmp(transfer.header.c_str() + transfer.header.length() - 4, "\r\n\r\n", 4)) {
      _currentClient.stop();
      transfer.header = "";
      return false;
    }
    // Keep data and the shared socket handle stable until completion,
    // including retries of the exact same TLS buffer after WANT_WRITE.
    transfer.client = _currentClient;
#ifdef GROVA_PAIRED_ACCESS
    transfer.tls = std::move(*activeTls);
#endif
    transfer.body = data;
    transfer.length = length;
    transfer.offset = 0;
    return true;
  }

  void finishHistory(bool complete) {
    history.sample.sendUs = uint32_t(esp_timer_get_time()) - history.sendStart;
    history.sample.sendFailed = !complete;
    founderApp::recordHistoryHttp(history.route, history.sample);
    if (historyActive()) history.transfer.release();
    history.output = static_cast<const char*>(nullptr);
  }

  static constexpr uint32_t SendBudgetMs = 250;
  uint32_t boundedSendStarted = 0;
  bool boundedSendActive = false;
  bool failOnBackpressure = false;
  bool headerSent = false;
  founderApp::HttpWriteFailure failure{};
};

DashboardTiming dashboardTiming() { return dashboard; }
InputTiming inputTiming() { return input; }

#ifdef GROVA_PAIRED_ACCESS
static FounderWebServer server(443);
static bool httpsEnabled = false;
#else
static FounderWebServer server(80);
#endif
using founderApp::HistoryRoute;
using founderApp::PreviewRoute;
using founderApp::SnapshotRoute;

static bool rejectSetupInterface(const char* body = R"({"message":"Setup network","error":"SETUP_INTERFACE"})") {
  if (!wifiWeb_setupRequest(server)) return false;
  server.sendHeader("Cache-Control", "no-store");
  server.sendBoundedJson(403, {}, body);
  return true;
}

static bool rejectForeignOrigin() {
  if (founderHttp::requestOriginAllowed(server)) return false;
  server.sendHeader("Cache-Control", "no-store");
  server.sendBoundedJson(403, {},
                R"({"ok":false,"message":"Request origin must match the controller","error":"REQUEST_ORIGIN"})");
  return true;
}

static bool hasJsonMediaType() {
  const String header = server.header("Content-Type");
  const char* value = header.c_str();
  if (!value) return false;
  while (*value == ' ' || *value == '\t') ++value;
  constexpr char mediaType[] = "application/json";
  for (size_t i = 0; i < sizeof(mediaType) - 1; ++i) {
    char c = *value;
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (c != mediaType[i]) return false;
    ++value;
  }
  while (*value == ' ' || *value == '\t') ++value;
  return *value == '\0' || *value == ';';
}

static bool readJsonBody(String& body) {
  const int length = server.clientContentLength();
  const int last = server.args() - 1;
  // WebServer appends the body as the final argument, after URL arguments.
  if (length > 0 && last >= 0 && server.argName(last) == "plain") {
    body = server.arg(last);
    if (body.length() == static_cast<size_t>(length)) return true;
  }
  server.sendBoundedJson(400, {},
                R"({"ok":false,"message":"Invalid JSON body length","error":"REQUEST_BODY_LENGTH"})");
  return false;
}

static bool rejectOversizedJsonBody(size_t maxBytes, int status, const char* error) {
  const int length = server.clientContentLength();
  if (length <= 0 || static_cast<size_t>(length) <= maxBytes) return false;
  server.sendBoundedJson(status, {}, error);
  return true;
}

// Keep the ROM encoder and wire buffer out of the control task stack and internal heap.
struct EncodedStatus {
  char* data = nullptr;
  size_t size = 0;
  ~EncodedStatus() { if (data) heap_caps_free(data); }

  const char* encode(const String& text, uint32_t started) {
    if (text.length() < 1024 || text.length() > 65536) return "input_limit";
    constexpr unsigned Caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    const size_t capacity = min(size_t(8192), text.length() / 2);
    auto* encoder = static_cast<tdefl_compressor*>(heap_caps_malloc(sizeof(tdefl_compressor), Caps));
    if (!encoder) return "workspace_unavailable";
    data = static_cast<char*>(heap_caps_malloc(capacity, Caps));
    const int flags = TDEFL_WRITE_ZLIB_HEADER | TDEFL_GREEDY_PARSING_FLAG | 1;
    const char* outcome = data ? "codec_error" : "buffer_unavailable";
    if (data && tdefl_init(encoder, nullptr, nullptr, flags) == TDEFL_STATUS_OKAY) {
      size_t consumed = 0, produced = 0;
      while (uint32_t(esp_timer_get_time()) - started < 25000 && produced < capacity) {
        size_t input = min(size_t(1024), text.length() - consumed);
        size_t output = capacity - produced;
        const auto flush = consumed + input == text.length() ? TDEFL_FINISH : TDEFL_NO_FLUSH;
        const auto result = tdefl_compress(encoder, text.c_str() + consumed, &input,
                                           data + produced, &output, flush);
        consumed += input;
        produced += output;
        if (result == TDEFL_STATUS_DONE && consumed == text.length() && produced) {
          size = produced;
          outcome = "compressed";
        }
        if (result != TDEFL_STATUS_OKAY || (!input && !output)) break;
      }
      if (uint32_t(esp_timer_get_time()) - started >= 25000) {
        size = 0;
        outcome = "deadline";
      } else if (!size && produced == capacity) {
        outcome = "wire_limit";
      }
    }
    heap_caps_free(encoder);
    return outcome;
  }
};

template<class Build>
static founderApp::HttpResponseSample sendTimedJson(Build build, const char* unavailableBody, bool deflate = false) {
  String output;
  const uint32_t buildStart = esp_timer_get_time();
  const unsigned status = build(output);
  EncodedStatus encoded;
  if (deflate && status == 200) {
    const uint32_t started = esp_timer_get_time();
    const char* outcome = encoded.encode(output, started);
    char duration[16];
    snprintf(duration, sizeof(duration), "%lu", static_cast<unsigned long>(uint32_t(esp_timer_get_time()) - started));
    server.sendHeader("X-GROVA-Status-Encoding", outcome);
    server.sendHeader("X-GROVA-Encode-Us", duration);
  }
  if (encoded.size) server.sendHeader("Content-Encoding", "deflate");
  const uint32_t buildUs = uint32_t(esp_timer_get_time()) - buildStart;
  const bool sendUnavailableBody = status == 503 && unavailableBody &&
                                   (!output.length() || output == unavailableBody);
  const uint32_t bytes = encoded.size ? encoded.size : (sendUnavailableBody ? strlen(unavailableBody) : output.length());
  if (sendUnavailableBody) output = static_cast<const char*>(nullptr);
  const uint32_t sendStart = esp_timer_get_time();
  const char* alternate = encoded.size ? encoded.data : (sendUnavailableBody ? unavailableBody : nullptr);
  const bool sendFailed = !server.sendBoundedJson(status, output, alternate, encoded.size);
  const uint32_t sendUs = uint32_t(esp_timer_get_time()) - sendStart;
  return {status, bytes, buildUs, sendUs, sendFailed};
}

template<class Build>
static void sendHistory(HistoryRoute route, Build build) {
  if (rejectSetupInterface()) return;
  server.sendHeader("Cache-Control", "no-store");
  server.startHistory(route, build);
}

static void sendHistoryTier(HistoryRoute route, int (*build)(const String&, const String&, String&)) {
  const String source = server.arg("source"), signal = server.arg("signal");
  sendHistory(route, [&](String& output) { return build(source, signal, output); });
}

template<class Build>
static void sendSnapshot(SnapshotRoute route, Build build, const char* unavailableBody) {
  if (rejectSetupInterface(R"({"ok":false,"message":"Setup network","error":"SETUP_INTERFACE"})")) return;
  server.sendHeader("Cache-Control", "no-store");
  founderApp::recordSnapshotHttp(route, sendTimedJson([&](String& output) {
    if (build(output)) return 200;
    output = static_cast<const char*>(nullptr);
    return 503;
  }, unavailableBody));
}

static bool positiveDecimal(const String& text, uint64_t& output) {
  if (!text.length() || text.length() > 20) return false;
  uint64_t value = 0;
  for (size_t i = 0; i < text.length(); ++i) {
    const char digit = text[i];
    if (digit < '0' || digit > '9' || value > (UINT64_MAX - (digit - '0')) / 10) return false;
    value = value * 10 + (digit - '0');
  }
  output = value;
  return value != 0;
}

static bool validBootSession(const String& text) {
  if (text.length() != 16) return false;
  for (size_t i = 0; i < text.length(); ++i) {
    const char ch = text[i];
    if ((ch < '0' || ch > '9') && (ch < 'a' || ch > 'f')) return false;
  }
  return true;
}

static void sendEventSnapshot() {
  constexpr auto route = SnapshotRoute::Events;
  constexpr auto unavailable = R"({"message":"Event log unavailable","error":"EVENTS_UNAVAILABLE"})";
  if (rejectSetupInterface(R"({"ok":false,"message":"Setup network","error":"SETUP_INTERFACE"})")) return;
  uint64_t limit = 0, before = 0;
  const auto bootSession = founderApp::bootSession();
  bool hasExpectedBoot = false, bootMatches = true;
  const auto queryError = [](int status, const char* body) {
    server.sendHeader("Cache-Control", "no-store");
    server.sendBoundedJson(status, {}, body);
  };
  constexpr auto invalid = R"({"message":"Invalid event page query","error":"EVENT_PAGE_QUERY"})";
  for (int i = 0; i < server.args(); ++i) {
    const auto name = server.argName(i);
    if (name == "boot_session_id") {
      const auto value = server.arg(i);
      if (hasExpectedBoot || !validBootSession(value)) {
        queryError(400, invalid);
        return;
      }
      hasExpectedBoot = true;
      bootMatches = value == bootSession;
      continue;
    }
    if (name != "limit" && name != "before_sequence") continue;
    auto& value = name == "limit" ? limit : before;
    if (value || !positiveDecimal(server.arg(i), value) || limit > founderEvents::Capacity) {
      queryError(400, invalid);
      return;
    }
  }
  if (!limit && !before && !hasExpectedBoot) {
    sendSnapshot(route, founderEvents::snapshot, unavailable);
    return;
  }
  if (!bootMatches) {
    queryError(409, R"({"message":"Event log boot session changed","error":"EVENT_PAGE_BOOT_SESSION"})");
    return;
  }
  const founderEvents::Page page{before, limit ? unsigned(limit) : founderEvents::Capacity, bootSession};
  sendSnapshot(route, [&](String& output) { return founderEvents::snapshotPage(output, page); }, unavailable);
}

static constexpr char AutomationUnavailable[] = R"({"message":"Automation preview unavailable","error":"AUTOMATION_UNAVAILABLE"})";

static void sendPostPreview(PreviewRoute route, int (*build)(const String&, String&),
                            size_t maxBodyBytes, const char* oversizedBody,
                            const char* unavailableBody) {
  if (rejectSetupInterface() || rejectForeignOrigin()) return;
  server.sendHeader("Cache-Control", "no-store");
  if (!hasJsonMediaType()) {
    server.sendBoundedJson(415, {}, R"({"message":"Use application/json","error":"JSON_MEDIA_TYPE"})");
    return;
  }
  if (rejectOversizedJsonBody(maxBodyBytes, 413, oversizedBody)) return;
  String body;
  if (!readJsonBody(body)) return;
  founderApp::recordPreviewHttp(route, sendTimedJson([&](String& output) {
    const int code = build(body, output);
    return output.length() ? code : 503;
  }, unavailableBody));
}

// Only opt in for an explicit, unweighted encoding token.
// Leave weighted negotiations on the identity path.
static bool offersEncoding(const String& header, const char* encoding) {
  const size_t size = strlen(encoding);
  if (strchr(header.c_str(), ';')) return false;
  const char* token = header.c_str();
  const char* end = token + header.length();
  while (token < end) {
    const char* comma = strchr(token, ',');
    const char* limit = comma ? comma : end;
    while (token < limit && (*token == ' ' || *token == '\t')) ++token;
    while (limit > token && (limit[-1] == ' ' || limit[-1] == '\t')) --limit;
    if (size_t(limit - token) == size && !strncasecmp(token, encoding, size)) return true;
    if (!comma) break;
    token = comma + 1;
  }
  return false;
}

void begin() {
#ifdef GROVA_PAIRED_ACCESS
  httpsEnabled = founderHttps::matchesCore(founderApp::deviceId());
  if (!httpsEnabled) {
    Serial.println("HTTPS board mismatch. Rebuild for this Core over USB.");
    return;
  }
  Serial.print("HTTPS certificate SHA-256 ");
  Serial.println(founderHttps::fingerprint());
  if (!founderAccess::begin(founderApp::deviceId())) Serial.println("Local access locked. Use USB recovery.");
#endif
  server.prepareRequests();
  wifiWeb_register(server);
  server.on("/", HTTP_GET, []() {
    if (wifiWeb_setupRequest(server)) {
      wifiWeb_page(server);
    } else {
      server.startDashboard(offersEncoding(server.header("Accept-Encoding"), "gzip"));
    }
  });
  auto status = []() {
    if (rejectSetupInterface()) return;
    server.sendHeader("Cache-Control", "no-store");
    const String encoding = server.header("Accept-Encoding");
    const bool deflate = server.arg("compression") == "deflate" && offersEncoding(encoding, "deflate");
    const auto response = sendTimedJson([](String& output) {
      output = founderApp::status();
#ifdef GROVA_PAIRED_ACCESS
      if (output.length()) {
        const auto role = server.requestRole;
        server.sendHeader("X-GROVA-Role", role == founderAccess::Role::Administrator ? "admin" :
                                              role == founderAccess::Role::Operator ? "operator" : "viewer");
      }
#endif
      return output.length() ? 200 : 503;
    }, founderApp::StatusMemoryError, deflate);
    founderApp::recordStatusHttp(response, server.writeFailure());
  };
  server.on("/api/v1/history", HTTP_GET, []() {
    const bool selected = server.arg("sample_ages") == "1";
    sendHistory(selected ? HistoryRoute::SensorSeries : HistoryRoute::Live, [selected](String& output) {
      if (selected) {
        unsigned sources = 0, signals = 0;
        for (int i = 0; i < server.args(); ++i) {
          const auto name = server.argName(i);
          if (name == "source") ++sources;
          if (name == "signal") ++signals;
        }
        if (sources != 1 || signals != 1) {
          output = R"({"error":"HISTORY_SERIES_QUERY"})";
          return 400;
        }
        const bool identified = server.arg("identity") == "1";
        return founderHistory::sensorSeriesJson(server.arg("source"), server.arg("signal"),
                                                identified ? founderApp::deviceId() : nullptr,
                                                identified ? founderApp::bootSession() : nullptr, output);
      }
      if (server.arg("identity") == "1") return founderHistory::liveJson(output, founderApp::deviceId(), founderApp::bootSession());
      return founderHistory::liveJson(output);
    });
  });
  server.on("/api/v1/history/system", HTTP_GET, []() {
    sendHistory(HistoryRoute::System, [](String& output) {
      return founderMonitor::historyJson(output, founderApp::deviceId(), founderApp::bootSession());
    });
  });
  server.on("/api/v1/history/daily", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Daily, founderHistory::dailyJson);
  });
  server.on("/api/v1/history/weekly", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Weekly, founderHistory::weeklyJson);
  });
  server.on("/api/v1/history/monthly", HTTP_GET, []() {
    sendHistoryTier(HistoryRoute::Monthly, founderHistory::monthlyJson);
  });
  server.on("/api/v1/history/summary", HTTP_GET, []() {
    const String source = server.arg("source"), signal = server.arg("signal");
    const String minutes = server.arg("minutes"), lower = server.arg("lower"), upper = server.arg("upper");
    const String lightThreshold = server.arg("light_threshold_lux"), spikeDelta = server.arg("spike_delta");
    sendHistory(HistoryRoute::Summary, [&](String& output) {
      const bool identified = server.arg("identity") == "1";
      return founderHistory::summaryJson(source, signal, minutes, lower, upper, output, lightThreshold, spikeDelta,
                                        server.arg("filter_samples"), identified ? founderApp::deviceId() : nullptr,
                                        identified ? founderApp::bootSession() : nullptr);
    });
  });
  server.on("/api/v1/history/climate-score", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::ClimateScore, founderHistory::climateScoreJson,
                    founderHistory::MaxClimateScoreRequestBytes, R"({"error":"CLIMATE_SCORE_SIZE"})",
                    founderHistory::HistoryMemoryError);
  });
  server.on("/api/v1/history/pid", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::Pid, [](const String& body, String& output) {
      return founderHistory::pidPreviewJson(body, output, founderApp::deviceId(), founderApp::bootSession());
    }, founderHistory::MaxPidRequestBytes, R"({"error":"PID_SIZE"})", founderHistory::HistoryMemoryError);
  });
  server.on("/api/v1/history/recipe", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::HistoryRecipe, [](const String& body, String& output) {
      return founderHistory::recipeJson(body, output, founderApp::deviceId(), founderApp::bootSession());
    }, founderHistory::MaxRecipeRequestBytes, R"({"error":"RECIPE_SIZE"})", founderHistory::HistoryMemoryError);
  });
  server.on("/api/v1/configuration", HTTP_GET, []() {
    sendSnapshot(SnapshotRoute::EquipmentConfig, founderEquipment::backup,
                 R"({"ok":false,"message":"Configuration unavailable","error":"CONFIGURATION_UNAVAILABLE"})");
  });
  server.on("/api/v1/sensors/descriptors", HTTP_GET, []() {
    sendSnapshot(SnapshotRoute::SensorDescriptors, [](String& output) {
      return founderDevices::descriptorJson(output, founderApp::deviceId(), founderApp::bootSession());
    },
                 R"({"error":"SENSOR_DESCRIPTOR_UNAVAILABLE","message":"Sensor descriptors unavailable"})");
  });
  server.on("/api/v1/diagnostics/memory", HTTP_GET, []() {
    sendSnapshot(SnapshotRoute::MemoryBlocks, [](String& output) {
      multi_heap_info_t internal{}, external{};
      heap_caps_get_info(&internal, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      heap_caps_get_info(&external, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      JsonDocument report;
      report["version"] = 1;
      const auto appendRegion = [&](const char* key, const multi_heap_info_t& info) {
        auto region = report[key].to<JsonObject>();
        region["free_bytes"] = info.total_free_bytes;
        region["largest_block_bytes"] = info.largest_free_block;
        region["free_blocks"] = info.free_blocks;
      };
      appendRegion("internal_8bit", internal);
      appendRegion("psram_8bit", external);
      founderHistory::appendStorageFootprint(report["history_storage"].to<JsonObject>());
#ifdef GROVA_PAIRED_ACCESS
      const auto metrics = founderHttps::timing();
      auto tls = report["https"].to<JsonObject>();
      tls["cube_id"] = founderApp::deviceId();
      tls["boot_session_id"] = founderApp::bootSession();
      tls["active"] = metrics.active;
      tls["max_active"] = metrics.maxActive;
      tls["established"] = metrics.established;
      tls["setup_errors"] = metrics.setupErrors;
      tls["failed"] = metrics.failed;
      tls["timeouts"] = metrics.timeouts;
      tls["max_handshake_ms"] = metrics.maxHandshakeMs;
      if (metrics.minWorkerStackBytes == UINT32_MAX) tls["min_worker_stack_bytes"] = nullptr;
      else tls["min_worker_stack_bytes"] = metrics.minWorkerStackBytes;
      return founderJson::writeBoundedObject(output, report, 1024);
#else
      return founderJson::writeBoundedObject(output, report, 512);
#endif
    }, R"({"error":"MEMORY_SNAPSHOT_UNAVAILABLE","message":"Memory snapshot unavailable"})");
  });
  server.on("/api/v1/dashboard/layout", HTTP_GET, []() {
    if (rejectSetupInterface()) return;
    server.sendHeader("Cache-Control", "no-store");
    founderApp::recordSnapshotHttp(SnapshotRoute::DashboardLayout,
      sendTimedJson(founderApp::dashboardLayout, founderDashboard::Unavailable));
  });
  server.on("/api/v1/virtual-sensors/configuration", HTTP_GET, []() {
    sendSnapshot(SnapshotRoute::VirtualSensorConfig, founderVirtualSensors::backup,
                 R"({"ok":false,"message":"Configuration unavailable","error":"CONFIGURATION_UNAVAILABLE"})");
  });
  server.on("/api/v1/events", HTTP_GET, []() {
    sendEventSnapshot();
  });
  server.on("/api/v1/signals", HTTP_GET, []() {
    constexpr auto unavailable = R"({"message":"Signal snapshot unavailable","error":"SIGNALS_UNAVAILABLE"})";
    unsigned sources = 0, signals = 0;
    for (int i = 0; i < server.args(); ++i) {
      const auto key = server.argName(i);
      if (key == "source") ++sources;
      if (key == "signal") ++signals;
    }
    if (!sources && !signals) {
      sendSnapshot(SnapshotRoute::Signals, founderApp::signalsStatus, unavailable);
      return;
    }
    if (rejectSetupInterface()) return;
    server.sendHeader("Cache-Control", "no-store");
    founderApp::recordSnapshotHttp(SnapshotRoute::Signals, sendTimedJson([&](String& output) {
      if (sources != 1 || signals != 1) {
        output = R"({"error":"SIGNAL_QUERY","message":"Provide one exact source and signal"})";
        return output.length() ? 400 : 503;
      }
      const int code = founderApp::exactSignal(server.arg("source"), server.arg("signal"), output);
      return output.length() ? code : 503;
    }, unavailable));
  });
  server.on("/api/v1/automation/preview", HTTP_GET, []() {
    if (rejectSetupInterface()) return;
    server.sendHeader("Cache-Control", "no-store");
    const auto slot = server.arg("slot");
    if (slot.length() != 1 || slot[0] < '0' || unsigned(slot[0] - '0') >= founderEquipment::LocalDeviceCount) {
      server.sendBoundedJson(400, {}, R"({"message":"Invalid equipment slot","error":"EQUIPMENT_SLOT"})");
      return;
    }
    founderApp::recordPreviewHttp(PreviewRoute::AutomationSaved, sendTimedJson([&](String& output) {
      const int code = founderEquipment::previewAutomation(unsigned(slot[0] - '0'), output);
      if (code == 503) output = static_cast<const char*>(nullptr);
      return output.length() ? code : 503;
    }, AutomationUnavailable));
  });
  server.on("/api/v1/automation/preview", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::AutomationDraft, founderEquipment::previewAutomationDraft,
                    founderAutomation::ConfigMaxBytes, R"({"message":"Draft exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})",
                    AutomationUnavailable);
  });
  server.on("/api/v1/profiles/catalog", HTTP_GET, []() {
    if (rejectSetupInterface()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.sendBoundedJson(200, {}, BundledProfileCatalog);
  });
  server.on("/api/v1/profiles/bindings/preview", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::ProfileBindings, founderProfile::previewBindings,
                    founderProfile::MaxProfileBytes, R"({"message":"Profile exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})",
                    founderProfile::BindingsUnavailable);
  });
  server.on("/api/v1/profiles/import/preview", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::ProfileImport, founderProfile::previewImport,
                    founderProfile::MaxImportBytes, R"({"message":"Profile request exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})",
                    founderProfile::ImportUnavailable);
  });
  server.on("/api/v1/sensors/redundancy/preview", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::SensorRedundancy, founderApp::previewSensorRedundancy, 1024,
                    R"({"message":"Sensor policy exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})",
                    R"({"message":"Sensor policy preview unavailable","error":"SENSOR_POLICY_UNAVAILABLE"})");
  });
  server.on("/api/v1/configuration/restore/preview", HTTP_POST, []() {
    sendPostPreview(PreviewRoute::Restore, founderApp::previewRestore, founderEquipment::BackupMaxBytes,
                    R"({"message":"Restore preview exceeds size limit","error":"REQUEST_BODY_TOO_LARGE"})",
                    R"({"message":"Restore preview unavailable","error":"RESTORE_PREVIEW_UNAVAILABLE"})");
  });
  wifiOTA_setObserver([](OtaTransferEvent event, OtaTransferProgress progress) {
    server.sendOtaEvent(event, progress);
  });
  server.on("/api/v1/ota/progress", HTTP_GET, []() {
    if (rejectSetupInterface() || rejectForeignOrigin()) return;
    if (!server.hasHeader("X-GROVA-Core") || server.header("X-GROVA-Core") != founderApp::deviceId()) {
      server.sendHeader("Cache-Control", "no-store");
      server.sendBoundedJson(409, {}, R"({"error":"CORE_CHANGED"})");
      return;
    }
    server.startOtaWatch();
  });
  server.on("/api/v1/status", HTTP_GET, status);
  server.on("/api/status", HTTP_GET, status);
  server.on("/api/v1/control", HTTP_POST, []() {
    if (rejectSetupInterface(R"({"ok":false,"message":"Setup network: controls disabled","error":"SETUP_INTERFACE"})") ||
        rejectForeignOrigin()) return;
    // A lease or hostname can point at another Core between a status
    // poll and a command. Unpinned clients retain local API compatibility.
    if (server.hasHeader("X-GROVA-Core") && server.header("X-GROVA-Core") != founderApp::deviceId()) {
      server.sendHeader("Cache-Control", "no-store");
      server.sendBoundedJson(409, {},
                    R"({"ok":false,"message":"Controller identity changed","error":"CORE_CHANGED"})");
      return;
    }
    if (wifiOTA_directMode() && server.header("X-GROVA-Local-Request") != "1") {
      server.sendHeader("Cache-Control", "no-store");
      server.sendBoundedJson(403, {},
                    R"({"ok":false,"message":"Direct control requires the local request header","error":"DIRECT_REQUEST_HEADER"})");
      return;
    }
    if (!hasJsonMediaType()) {
      server.sendBoundedJson(415, {}, R"({"ok":false,"message":"Use application/json","error":"JSON_MEDIA_TYPE"})");
      return;
    }
    if (rejectOversizedJsonBody(founderEquipment::BackupMaxBytes, 400,
                                R"({"ok":false,"message":"Invalid command JSON","error":"REQUEST_BODY_TOO_LARGE"})")) return;
    String body, response;
    if (!readJsonBody(body)) return;
    const uint32_t buildStart = esp_timer_get_time();
#ifdef GROVA_PAIRED_ACCESS
    bool forbidden = false;
    const bool ok = founderApp::authorizedCommand(body, response, false, nullptr, server.commandGeneration(),
                                                   server.requestRole, forbidden);
    const unsigned status = forbidden ? 403 : ok ? 200 : 400;
#else
    const bool ok = founderApp::httpCommand(body, response, server.commandGeneration());
    const unsigned status = ok ? 200 : 400;
#endif
    const uint32_t buildUs = uint32_t(esp_timer_get_time()) - buildStart;
    const bool usedFallback = !response.length();
    const char* fallback = ok ? R"({"ok":true,"message":"Command accepted"})"
                              : R"({"ok":false,"message":"Command rejected","error":"COMMAND_REJECTED"})";
    const uint32_t bytes = usedFallback ? strlen(fallback) : response.length();
    const uint32_t sendStart = esp_timer_get_time();
    const bool sendFailed = !server.sendBoundedJson(status, response, usedFallback ? fallback : nullptr);
    founderApp::recordControlHttp({status, bytes, buildUs, uint32_t(esp_timer_get_time()) - sendStart, sendFailed},
                                  usedFallback);
  });
  server.onNotFound([]() {
    if (wifiWeb_setupRequest(server) && server.method() == HTTP_GET) {
      wifiWeb_page(server);
    } else if (!strncmp(server.uri().c_str(), "/api/v1/", 8)) {
      server.sendBoundedJson(404, {}, R"({"message":"Not found","error":"API_NOT_FOUND"})");
    } else {
      server.send(404, "text/plain", "Not found");
    }
  });
  server.begin();
}
void loop() {
#ifdef GROVA_PAIRED_ACCESS
  if (!httpsEnabled) return;
#endif
  server.advanceOtaWatch();
  server.advanceHistory();
  server.advanceRequest();
  server.advanceDashboard();
}
}  // namespace founderWeb
