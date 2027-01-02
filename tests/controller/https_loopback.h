#pragma once

// Linux browser fixture. Only the socket transport and simulated clock change.
// The paired firmware still terminates TLS and dispatches each HTTP request.
#include <arpa/inet.h>
#include <unistd.h>

static std::shared_ptr<int> acceptLoopback() {
  const int peer = accept4(testSocket::listener, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
  if (peer < 0) {
    assert(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR || errno == ECONNABORTED);
    return {};
  }
  return std::shared_ptr<int>(new int(peer), [](int* fd) {
    close(*fd);
    delete fd;
  });
}

static int runPairedBrowser() {
  founderApp::finishBootAcceptance();
  founderWeb::begin();
  assert(testWeb::started && testWeb::started->port == 443);
  using founderAccess::Role;
  uint8_t seed[16];
  char password[founderAccess::PasswordChars + 1];
  memset(seed, 0xab, sizeof(seed));
  assert(founderAccess::pairHttp(1, Role::Viewer, seed, password));
  memset(seed, 0xcd, sizeof(seed));
  assert(founderAccess::pairHttp(2, Role::Administrator, seed, password));

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t length = sizeof(address);
  const int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  if (fd < 0 || bind(fd, reinterpret_cast<sockaddr*>(&address), length) || listen(fd, 16) ||
      getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length)) return 1;
  testSocket::listener = fd;
  testWeb::acceptSocket = acceptLoopback;
  testZlibStatus = true;
  std::cout << "READY " << ntohs(address.sin_port) << std::endl;
  for (;;) {
    // Both request slots advance, even when Chromium leaves a preconnect idle.
    // Also clear headers for early auth replies that skip the fake route handler.
    testWeb::started->responseHeaders.clear();
    founderWeb::loop();
    usleep(1000);
    ++nowMs;
  }
}
