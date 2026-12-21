#include <network_guardian/infrastructure/RawSocketSniffer.hpp>

#include <arpa/inet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <netpacket/packet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <chrono>

namespace {

constexpr std::size_t captureBufferSize = 65536;

} // namespace

RawSocketSniffer::RawSocketSniffer(const std::string &iface)
    : interface(iface) {}

RawSocketSniffer::~RawSocketSniffer() { stop(); }

bool RawSocketSniffer::start() {
  if (worker.joinable()) {
    // After a worker failure, stop() must join it before another start().
    return captureError() == 0;
  }

  receiveError.store(0);
  stopRequested.store(false);

  const unsigned int interfaceIndex = if_nametoindex(interface.c_str());
  if (interfaceIndex == 0) {
    std::perror("if_nametoindex");
    return false;
  }

  sockfd = socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, htons(ETH_P_ALL));
  if (sockfd < 0) {
    std::perror("socket");
    return false;
  }

  // With no traffic, the receive timeout lets the worker check for stop.
  const timeval timeout{1, 0};
  if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) <
      0) {
    std::perror("setsockopt(SO_RCVTIMEO)");
    stop();
    return false;
  }

  sockaddr_ll address{};
  address.sll_family = AF_PACKET;
  address.sll_protocol = htons(ETH_P_ALL);
  address.sll_ifindex = static_cast<int>(interfaceIndex);

  if (bind(sockfd, reinterpret_cast<const sockaddr *>(&address),
           sizeof(address)) < 0) {
    std::perror("bind");
    stop();
    return false;
  }

  try {
    worker = std::thread(&RawSocketSniffer::captureLoop, this);
  } catch (const std::system_error &error) {
    std::cerr << "Failed to create capture thread: " << error.what() << '\n';
    stop();
    return false;
  }

  return true;
}

void RawSocketSniffer::stop() {
  stopRequested.store(true);

  // The worker can still be inside recvfrom(), so keep the socket open
  // until it has returned and the thread has exited.
  if (worker.joinable()) {
    worker.join();
  }

  if (sockfd >= 0) {
    close(sockfd);
    sockfd = -1;
  }
}

void RawSocketSniffer::captureLoop() {
  uint8_t buffer[captureBufferSize];
  using Clock = std::chrono::steady_clock;
  auto nextTick = Clock::now() + std::chrono::seconds{1};
  while (!stopRequested.load()) {
    if (tickCallback) {
      const auto now = Clock::now();
      if (now >= nextTick) {
        nextTick = now + std::chrono::seconds{1};
        tickCallback();
      }
    }
    const ssize_t length =
        recvfrom(sockfd, buffer, sizeof(buffer), 0, nullptr, nullptr);

    if (length < 0) {
      const int error = errno;

      // A timeout or interrupted receive gives the loop another stop check.
      if (error == EAGAIN || error == EWOULDBLOCK || error == EINTR) {
        continue;
      }

      receiveError.store(error);
      return;
    }

    if (stopRequested.load()) {
      return;
    }

    if (length > 0 && callback) {
      // The buffer is borrowed by the callback and reused on the next read.
      callback(buffer, static_cast<std::size_t>(length));
    }
  }
}

void RawSocketSniffer::setCallback(PacketCallback cb) {
  if (worker.joinable()) {
    throw std::logic_error("Stop the sniffer before changing its callback");
  }

  callback = std::move(cb);
}
void RawSocketSniffer::setTickCallback(std::function<void()> cb) {
  if (worker.joinable()) {
    throw std::logic_error(
        "Stop the sniffer before changing its tick callback");
  }

  tickCallback = std::move(cb);
}
int RawSocketSniffer::captureError() const noexcept {
  return receiveError.load();
}