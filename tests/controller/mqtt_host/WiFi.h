#pragma once
#include "Client.h"
#include <arpa/inet.h>
#include <cerrno>
#include <sys/ioctl.h>

struct WiFiClient : Client {
  int sock = -1;
  int fd() const { return sock; }
  void setTimeout(uint32_t) {}
  int connect(IPAddress ip, uint16_t port, int32_t) {
    if (uint32_t(ip) != htonl(INADDR_LOOPBACK)) return 0;
    sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = uint32_t(ip);
    if (sock >= 0 && ::connect(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) return 1;
    stop();
    return 0;
  }
  uint8_t connected() override {
    uint8_t byte;
    if (sock < 0) return false;
    int rc = recv(sock, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
    return rc > 0 || (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR));
  }
  int available() override {
    int bytes = 0;
    return sock >= 0 && ioctl(sock, FIONREAD, &bytes) == 0 ? bytes : 0;
  }
  int read() override {
    uint8_t byte;
    return read(&byte, 1) == 1 ? byte : -1;
  }
  int read(uint8_t* bytes, size_t count) { return recv(sock, bytes, count, MSG_DONTWAIT); }
  void stop() override {
    if (sock >= 0) close(sock);
    sock = -1;
  }
};
