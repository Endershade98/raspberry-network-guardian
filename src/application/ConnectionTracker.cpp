#include <network_guardian/application/ConnectionTracker.hpp>

ConnectionTracker::ConnectionTracker(std::size_t flowLimit,
                                     Clock::duration timeout)
    : maxFlows(flowLimit), idleTimeout(timeout) {}

void ConnectionTracker::processPacket(const Packet &packet,
                                      Clock::time_point now) {
  // Amortize the table scan across packets. A runtime tick handles quiet
  // periods.
  if (!nextSweep || now >= *nextSweep) {
    expireInactive(now);
  }

  const ConnectionKey key{packet.src_ip, packet.dst_ip, packet.src_port,
                          packet.dst_port};
  const Endpoint source{packet.src_ip, packet.src_port};
  const auto direction = source == key.first() ? FlowDirection::FirstToSecond
                                               : FlowDirection::SecondToFirst;
  const bool openingSyn =
      packet.syn && !packet.ack_flag && !packet.rst && !packet.fin;

  auto it = connections.find(key);
  if (it != connections.end() && now - it->second.lastSeen >= idleTimeout) {
    connections.erase(it);
    it = connections.end();
  }

  if (it == connections.end()) {
    if (packet.rst || (!openingSyn && !packet.ack_flag) ||
        connections.size() >= maxFlows) {
      return;
    }
    it = connections.try_emplace(key).first;
    it->second.connection.key = key;
    it->second.connection.state = ConnectionState::MIDSTREAM;
  }

  auto &entry = it->second;
  auto &connection = entry.connection;

  // Same direction and opening sequence identify a SYN retransmission.
  if (openingSyn && (connection.initiatorDirection != direction ||
                     connection.openingSynSeq != packet.seq)) {
    connection = Connection{};
    connection.key = key;
    connection.initiatorDirection = direction;
  }

  entry.lastSeen = now;
  auto &counters = direction == FlowDirection::FirstToSecond
                       ? connection.firstToSecond
                       : connection.secondToFirst;
  ++counters.segments;
  counters.payloadBytes += packet.payloadBytes;
  stateMachine.observe(connection, packet, direction);
  connection.last_seq = packet.seq;
  connection.last_ack = packet.ack;

  if (connection.state == ConnectionState::CLOSED) {
    connections.erase(it);
  }
}

std::size_t ConnectionTracker::expireInactive(Clock::time_point now) {
  const auto before = connections.size();
  for (auto it = connections.begin(); it != connections.end();) {
    if (now - it->second.lastSeen >= idleTimeout) {
      it = connections.erase(it);
    } else {
      ++it;
    }
  }
  nextSweep = now + std::chrono::seconds{1};
  return before - connections.size();
}

std::optional<Connection>
ConnectionTracker::getConnection(const ConnectionKey &key) const {
  const auto it = connections.find(key);
  if (it != connections.end()) {
    return it->second.connection;
  }
  return std::nullopt;
}

std::size_t ConnectionTracker::getActiveConnectionsCount() const {
  return connections.size();
}