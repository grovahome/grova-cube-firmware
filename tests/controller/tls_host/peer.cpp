// Exercise the production TLS backend against a loopback TLS listener.
#include "controller/mqtt_tls.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <chrono>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <iostream>
#include <string>

unsigned long millis() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void delay(unsigned long ms) { usleep(ms * 1000); }

int main(int argc, char** argv) {
  if (argc != 5) return 1;
  std::ifstream file(argv[1]);
  const std::string ca(std::istreambuf_iterator<char>(file), {});
  if (!founderNetwork::BrokerTls::validAuthority(ca.c_str())) return 2;
  int sock = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(std::stoi(argv[3]));
  if (sock < 0 || connect(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address))) return 1;
  founderNetwork::BrokerTls tls;
  const auto result = tls.connect(sock, argv[2], ca.c_str(), std::stoul(argv[4]));
  if (result != founderNetwork::TlsResult::Ok) {
    std::cout << founderNetwork::tlsErrorName(result) << '\n';
    return 3;
  }
  const std::string payload(24576, 'x');
  std::string echoed(payload.size(), ' ');
  size_t sent = 0, received = 0;
  const auto started = millis();
  while (received < payload.size() && millis() - started < 4000) {
    if (sent < payload.size()) {
      const int n = tls.write(reinterpret_cast<const uint8_t*>(payload.data() + sent), payload.size() - sent);
      if (n > 0) sent += n;
      else if (errno != EAGAIN) return 4;
    } else {
      const int n = tls.read(reinterpret_cast<uint8_t*>(&echoed[received]), echoed.size() - received);
      if (n > 0) received += n;
      else if (errno != EAGAIN) return 4;
    }
    delay(1);
  }
  close(sock);
  return echoed == payload ? 0 : 4;
}
