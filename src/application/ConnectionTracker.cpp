#include <network_guardian/application/ConnectionTracker.hpp>


void ConnectionTracker::processPacket(const Packet &packet) {
  const ConnectionKey key{packet.src_ip, packet.dst_ip, packet.src_port,
                          packet.dst_port};
  const Endpoint source{packet.src_ip, packet.src_port};
  const auto direction = source == key.first() ? FlowDirection::FirstToSecond
                                               : FlowDirection::SecondToFirst;

  auto it = connections.find(key);
  if (it == connections.end()) {
    if (!(packet.syn && !packet.ack_flag)) {
      return;
    }

    it = connections.try_emplace(key).first;
    it->second.key = key;
    it->second.initiatorDirection = direction;
  }

  Connection &conn = it->second;
  auto &counters = direction == FlowDirection::FirstToSecond
                       ? conn.firstToSecond
                       : conn.secondToFirst;
  ++counters.segments;
  counters.payloadBytes += packet.payloadBytes;

  // Keep the existing opening transition tied to the initiating direction.
  // The full handshake rules are handled separately.
  stateMachine.observe(conn, packet, direction);

  conn.last_seq = packet.seq;
  conn.last_ack = packet.ack;

  if (conn.state == ConnectionState::CLOSED) {
    connections.erase(it);
  }
}

std::optional<Connection>
ConnectionTracker::getConnection(const ConnectionKey &key) const {
  auto it = connections.find(key);
  if (it != connections.end()) {
    return it->second;
  }
  return std::nullopt;
}

std::size_t ConnectionTracker::getActiveConnectionsCount() const {
  return connections.size();
}