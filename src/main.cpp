#include <network_guardian/application/ConnectionTracker.hpp>
#include <network_guardian/application/PacketMapper.hpp>
#include <network_guardian/application/PacketParser.hpp>
#include <network_guardian/infrastructure/RawSocketSniffer.hpp>

#include <cstddef>
#include <cstdint>
#include <pthread.h>
#include <signal.h>
#include <time.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

int main(int argc, char *argv[]) {
  sigset_t stopSignals;
  sigemptyset(&stopSignals);
  sigaddset(&stopSignals, SIGINT);
  sigaddset(&stopSignals, SIGTERM);

  // Block before starting the capture thread so it inherits the mask.
  const int maskError = pthread_sigmask(SIG_BLOCK, &stopSignals, nullptr);
  if (maskError != 0) {
    std::cerr << "[ERROR] Failed to block stop signals: "
              << std::strerror(maskError) << '\n';
    return EXIT_FAILURE;
  }

  const std::string interface = argc > 1 ? argv[1] : "eth0";
  PacketParser parser;
  PacketMapper mapper;
  ConnectionTracker tracker;
  std::uint64_t parsedTcpSegments = 0;
  std::size_t periodicallyExpiredFlows = 0;

  // Declare the sniffer last so its worker stops before these objects die.
  RawSocketSniffer sniffer(interface);

  sniffer.setCallback([&](const std::uint8_t *frame, std::size_t length) {
    const auto parsed = parser.parse(frame, length);
    if (!parsed) {
      return;
    }

    tracker.processPacket(mapper.map(*parsed));
    ++parsedTcpSegments;
  });

  sniffer.setTickCallback(
      [&] { periodicallyExpiredFlows += tracker.expireInactive(); });

  if (!sniffer.start()) {
    std::cerr << "[ERROR] Failed to start capture on " << interface << '\n';
    return EXIT_FAILURE;
  }

  std::cout << "[INFO] Capture started on " << interface << std::endl;

  int waitError = 0;
  while (sniffer.captureError() == 0) {
    // Wake periodically to notice a worker failure without an external signal.
    const timespec waitTimeout{0, 200'000'000};
    const int signal = sigtimedwait(&stopSignals, nullptr, &waitTimeout);

    if (signal >= 0) {
      std::cout << "[INFO] Stop signal received: " << signal << '\n';
      break;
    }

    const int error = errno;
    if (error != EAGAIN && error != EINTR) {
      waitError = error;
      break;
    }
  }

  sniffer.stop();

  // stop() joins the worker, so these reads have no concurrent writers.
  std::cout << "[INFO] Parsed TCP segments: " << parsedTcpSegments << '\n'
            << "[INFO] Flows expired by periodic sweep: "
            << periodicallyExpiredFlows << '\n'
            << "[INFO] Active flows at shutdown: "
            << tracker.getActiveConnectionsCount() << '\n';

  // Read after join so a receive error during shutdown is also visible.
  const int receiveError = sniffer.captureError();
  if (receiveError != 0) {
    std::cerr << "[ERROR] Capture receive failed: "
              << std::strerror(receiveError) << '\n';
    return EXIT_FAILURE;
  }

  if (waitError != 0) {
    std::cerr << "[ERROR] Signal wait failed: " << std::strerror(waitError)
              << '\n';
    return EXIT_FAILURE;
  }

  std::cout << "[INFO] Shutdown completed\n";
  return EXIT_SUCCESS;
}