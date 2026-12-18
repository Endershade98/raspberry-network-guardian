#include <network_guardian/domain/StateMachine.hpp>

namespace {
uint32_t nextSequenceAfterSyn(const Packet &packet) {
  // SYN consumes one sequence number in addition to its payload bytes.
  return packet.seq + uint32_t{1} + packet.payloadBytes;
}
}

void StateMachine::observe(Connection &connection, const Packet &packet,
                           FlowDirection direction) const {
  if (packet.rst) {
    connection.state = ConnectionState::CLOSED;
    return;
  }

  // Evaluate this segment against the state that preceded its arrival.
  switch (connection.state) {
  case ConnectionState::CLOSED:
    if (packet.syn && !packet.ack_flag) {
      connection.initiatorNextSeq = nextSequenceAfterSyn(packet);
      connection.responderNextSeq.reset();
      connection.state = ConnectionState::SYN_RECEIVED;
    }
    break;

  case ConnectionState::SYN_RECEIVED: {
    const bool fromInitiator = connection.initiatorDirection == direction;

    // Keep the first SYN-ACK that acknowledges the observed opening SYN.
    if (!fromInitiator && packet.syn && packet.ack_flag &&
        packet.ack == connection.initiatorNextSeq &&
        !connection.responderNextSeq) {
      connection.responderNextSeq = nextSequenceAfterSyn(packet);
    }

    if (fromInitiator && !packet.syn && packet.ack_flag &&
        connection.responderNextSeq &&
        packet.seq == connection.initiatorNextSeq &&
        packet.ack == *connection.responderNextSeq) {
      connection.state = ConnectionState::ESTABLISHED;
    }
    break;
  }

  case ConnectionState::ESTABLISHED:
    if (packet.fin) {
      connection.state = ConnectionState::FIN_WAIT;
    }
    break;

  case ConnectionState::FIN_WAIT:
    if (packet.ack_flag) {
      connection.state = ConnectionState::CLOSED;
    }
    break;

  case ConnectionState::TIME_WAIT:
    connection.state = ConnectionState::CLOSED;
    break;
  }
}