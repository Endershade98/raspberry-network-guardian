#include <network_guardian/domain/StateMachine.hpp>

namespace {

uint32_t nextSequenceAfterSyn(const Packet &packet) {
  // SYN consumes one sequence number in addition to its payload bytes.
  return packet.seq + uint32_t{1} + packet.payloadBytes;
}

} // namespace

void StateMachine::observe(Connection &connection, const Packet &packet,
                           FlowDirection direction) const {
  if (packet.rst) {
    connection.state = ConnectionState::CLOSED;
    return;
  }

  // Evaluate the segment against the state at the start of this call.
  switch (connection.state) {
  case ConnectionState::CLOSED:
    if (packet.syn && !packet.ack_flag) {
      connection.openingSynSeq = packet.seq;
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

    // The final ACK must come from the initiator and match both sequences.
    if (fromInitiator && !packet.syn && packet.ack_flag &&
        connection.responderNextSeq &&
        packet.seq == connection.initiatorNextSeq &&
        packet.ack == *connection.responderNextSeq) {
      connection.state = ConnectionState::ESTABLISHED;
    }
    break;
  }

  case ConnectionState::ESTABLISHED:
  case ConnectionState::MIDSTREAM:
  case ConnectionState::FIN_WAIT: {
    const bool fromFirst = direction == FlowDirection::FirstToSecond;
    auto &senderFin = fromFirst ? connection.firstFin : connection.secondFin;
    auto &peerFin = fromFirst ? connection.secondFin : connection.firstFin;

    // The sender's ACK can acknowledge a FIN previously sent by the peer.
    if (packet.ack_flag && peerFin.nextSeq && packet.ack == *peerFin.nextSeq) {
      peerFin.acknowledged = true;
    }

    // FIN follows any payload in this segment and consumes one sequence number.
    // Keep the original observation when the sender retransmits the FIN.
    if (packet.fin && !senderFin.nextSeq) {
      senderFin.nextSeq = packet.seq + uint32_t{1} + packet.payloadBytes;
      connection.state = ConnectionState::FIN_WAIT;
    }

    // Close only after observing both directions' FIN acknowledgments.
    if (connection.firstFin.acknowledged && connection.secondFin.acknowledged) {
      connection.state = ConnectionState::CLOSED;
    }
    break;
  }

  case ConnectionState::TIME_WAIT:
    connection.state = ConnectionState::CLOSED;
    break;
  }
}