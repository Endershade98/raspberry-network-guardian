#pragma once

#include <cstddef>
#include <optional>

#include <network_guardian/domain/Connection.hpp>
#include <network_guardian/domain/Packet.hpp>
#include <network_guardian/domain/StateMachine.hpp>

class ConnectionTracker {

public:
  void processPacket(const Packet &packet);

  std::optional<Connection> getConnection(const ConnectionKey &) const;

  std::size_t getActiveConnectionsCount() const;

  private:
  std::unordered_map<ConnectionKey, Connection, ConnectionKeyHash> connections;
  StateMachine stateMachine;
};
