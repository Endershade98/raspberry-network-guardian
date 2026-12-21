#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

#include <network_guardian/interfaces/RawSnifferInterface.hpp>

class RawSocketSniffer : public RawSocketSnifferInterface {
public:
  explicit RawSocketSniffer(const std::string &interface);
  ~RawSocketSniffer() override;

  bool start() override;
  void stop() override;

  // Configure while stopped. The callback runs on the capture thread.
  // It must return promptly and must not throw.
  void setCallback(PacketCallback cb) override;

  // Configure while stopped. Called periodically on the capture thread.
  void setTickCallback(std::function<void()> cb);

  // Zero until the capture worker encounters a fatal receive error.
  int captureError() const noexcept;

private:
  void captureLoop();

  int sockfd{-1};
  std::string interface;
  std::atomic<bool> stopRequested{false};
  std::atomic<int> receiveError{0};
  std::thread worker;
  PacketCallback callback;
  std::function<void()> tickCallback;
};