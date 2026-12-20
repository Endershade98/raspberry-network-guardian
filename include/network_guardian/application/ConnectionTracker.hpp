#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <unordered_map>

#include <network_guardian/domain/Connection.hpp>
#include <network_guardian/domain/Packet.hpp>
#include <network_guardian/domain/StateMachine.hpp>

class ConnectionTracker {
public:
  using Clock = std::chrono::steady_clock;

  explicit ConnectionTracker(std::size_t maxFlows = 4096,
                             Clock::duration idleTimeout = std::chrono::seconds{
                                 60});

  void processPacket(const Packet &packet,
                     Clock::time_point now = Clock::now());
  std::size_t expireInactive(Clock::time_point now = Clock::now());
  std::optional<Connection> getConnection(const ConnectionKey &key) const;
  std::size_t getActiveConnectionsCount() const;

private:
  struct Entry {
    Connection connection{};
    Clock::time_point lastSeen{};
  };

  std::unordered_map<ConnectionKey, Entry, ConnectionKeyHash> connections;
  StateMachine stateMachine;
  std::size_t maxFlows;
  Clock::duration idleTimeout;
  std::optional<Clock::time_point> nextSweep{};
};