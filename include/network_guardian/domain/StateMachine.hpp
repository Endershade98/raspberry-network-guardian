#pragma once

#include <network_guardian/domain/Connection.hpp>
#include <network_guardian/domain/Packet.hpp>

class StateMachine {
public:
  void observe(Connection &connection, const Packet &packet,
               FlowDirection direction) const;
};