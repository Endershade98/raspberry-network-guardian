#include <network_guardian/infrastructure/RawSocketSniffer.hpp>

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
  RawSocketSniffer sniffer(interface);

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