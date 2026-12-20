#include <gtest/gtest.h>

#include <network_guardian/application/ConnectionTracker.hpp>

TEST(ConnectionTrackerTest, StartsEmpty) {
  ConnectionTracker tracker;

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 0u);
}

TEST(ConnectionTrackerTest, CreatesConnectionOnSyn) {
  ConnectionTracker tracker;

  Packet packet{};
  packet.src_ip = 1;
  packet.dst_ip = 2;
  packet.src_port = 1000;
  packet.dst_port = 80;
  packet.syn = true;

  tracker.processPacket(packet);

  const auto connection = tracker.getConnection({1, 2, 1000, 80});
  ASSERT_TRUE(connection);
  EXPECT_EQ(connection->state, ConnectionState::SYN_RECEIVED);
}

TEST(ConnectionTrackerTest, EstablishesHandshakeWithMatchingSequenceNumbers) {
  ConnectionTracker tracker;
  const ConnectionKey key{1, 2, 1000, 80};

  Packet syn{};
  syn.src_ip = 1;
  syn.dst_ip = 2;
  syn.src_port = 1000;
  syn.dst_port = 80;
  syn.syn = true;
  syn.seq = 100;

  Packet ack = syn;
  ack.syn = false;
  ack.ack_flag = true;
  ack.seq = 101;
  ack.ack = 501;

  tracker.processPacket(syn);
  tracker.processPacket(ack);
  ASSERT_TRUE(tracker.getConnection(key));
  EXPECT_EQ(tracker.getConnection(key)->state, ConnectionState::SYN_RECEIVED);

  Packet reply{};
  reply.src_ip = 2;
  reply.dst_ip = 1;
  reply.src_port = 80;
  reply.dst_port = 1000;
  reply.syn = reply.ack_flag = true;
  reply.seq = 500;
  reply.ack = 102; // The opening SYN requires ACK 101.
  tracker.processPacket(reply);
  tracker.processPacket(ack);
  ASSERT_TRUE(tracker.getConnection(key));
  EXPECT_EQ(tracker.getConnection(key)->state, ConnectionState::SYN_RECEIVED);

  reply.ack = 101;
  tracker.processPacket(reply);
  tracker.processPacket(reply); // Retransmission of the SYN-ACK.
  ASSERT_TRUE(tracker.getConnection(key));
  EXPECT_EQ(tracker.getConnection(key)->state, ConnectionState::SYN_RECEIVED);

  ack.ack = 502;
  tracker.processPacket(ack);
  ASSERT_TRUE(tracker.getConnection(key));
  EXPECT_EQ(tracker.getConnection(key)->state, ConnectionState::SYN_RECEIVED);

  ack.ack = 501;
  tracker.processPacket(ack);
  const auto connection = tracker.getConnection(key);
  ASSERT_TRUE(connection);
  EXPECT_EQ(connection->state, ConnectionState::ESTABLISHED);

  // Ordinary data after the handshake must keep the flow established.
  Packet data = ack;
  data.payloadBytes = 7;
  tracker.processPacket(data);

  const auto afterData = tracker.getConnection(key);
  ASSERT_TRUE(afterData);
  EXPECT_EQ(afterData->state, ConnectionState::ESTABLISHED);
  EXPECT_EQ(afterData->firstToSecond.payloadBytes, 7u);
}

TEST(ConnectionTrackerTest, RemovesRST) {
  ConnectionTracker tracker;

  Packet syn{};
  syn.src_ip = 1;
  syn.dst_ip = 2;
  syn.src_port = 1000;
  syn.dst_port = 80;
  syn.syn = true;

  Packet rst = syn;
  rst.syn = false;
  rst.rst = true;

  tracker.processPacket(syn);
  tracker.processPacket(rst);

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 0u);
}

TEST(ConnectionTrackerTest, CountsBothDirectionsInOneFlow) {
  ConnectionTracker tracker;

  Packet syn{};
  syn.src_ip = syn.dst_ip = 1;
  syn.src_port = 50000;
  syn.dst_port = 80;
  syn.syn = true;
  tracker.processPacket(syn);

  Packet reply{};
  reply.src_ip = reply.dst_ip = 1;
  reply.src_port = 80;
  reply.dst_port = 50000;
  reply.syn = reply.ack_flag = true;
  reply.ack = 1;
  reply.payloadBytes = 12;
  tracker.processPacket(reply);
  tracker.processPacket(reply); // Observed byte totals include retransmissions.

  const auto opening = tracker.getConnection({1, 1, 50000, 80});
  ASSERT_TRUE(opening);
  EXPECT_EQ(opening->state, ConnectionState::SYN_RECEIVED);

  Packet data = syn;
  data.syn = false;
  data.ack_flag = true;
  data.seq = 1;
  data.ack = 13;
  data.payloadBytes = 7;
  tracker.processPacket(data);

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 1u);
  const auto flow = tracker.getConnection({1, 1, 80, 50000});
  ASSERT_TRUE(flow);
  ASSERT_TRUE(flow->initiatorDirection);
  EXPECT_EQ(*flow->initiatorDirection, FlowDirection::SecondToFirst);
  EXPECT_EQ(flow->firstToSecond.segments, 2u);
  EXPECT_EQ(flow->firstToSecond.payloadBytes, 24u);
  EXPECT_EQ(flow->secondToFirst.segments, 2u);
  EXPECT_EQ(flow->secondToFirst.payloadBytes, 7u);
}

TEST(ConnectionTrackerTest, KeepsDifferentEndpointPairsSeparate) {
  ConnectionTracker tracker;

  Packet syn{};
  syn.src_ip = 2;
  syn.dst_ip = 1;
  syn.src_port = 50000;
  syn.dst_port = 80;
  syn.syn = true;
  tracker.processPacket(syn);

  // The same addresses and ports form different endpoint pairs here.
  syn.src_ip = 1;
  syn.dst_ip = 2;
  tracker.processPacket(syn);

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 2u);
  EXPECT_TRUE(tracker.getConnection({2, 1, 50000, 80}));
  EXPECT_TRUE(tracker.getConnection({1, 2, 50000, 80}));
}

TEST(ConnectionTrackerTest, KeepsHalfClosedMidstreamFlowUntilBothFinAcks) {
  ConnectionTracker tracker;
  const ConnectionKey key{1, 2, 1000, 80};

  Packet left{};
  left.src_ip = 1;
  left.dst_ip = 2;
  left.src_port = 1000;
  left.dst_port = 80;
  left.ack_flag = true;
  left.seq = 100;
  tracker.processPacket(left);

  const auto partial = tracker.getConnection(key);
  ASSERT_TRUE(partial);
  EXPECT_EQ(partial->state, ConnectionState::MIDSTREAM);
  EXPECT_FALSE(partial->initiatorDirection);

  left.fin = true;
  left.payloadBytes = 2;
  tracker.processPacket(left);

  Packet right{};
  right.src_ip = 2;
  right.dst_ip = 1;
  right.src_port = 80;
  right.dst_port = 1000;
  right.ack_flag = true;
  right.ack = 103;
  right.seq = 200;
  tracker.processPacket(right);

  const auto halfClosed = tracker.getConnection(key);
  ASSERT_TRUE(halfClosed);
  EXPECT_EQ(halfClosed->state, ConnectionState::FIN_WAIT);

  right.fin = true;
  tracker.processPacket(right);
  ASSERT_TRUE(tracker.getConnection(key));

  left.fin = false;
  left.payloadBytes = 0;
  left.seq = 103;
  left.ack = 200;
  tracker.processPacket(left);
  ASSERT_TRUE(tracker.getConnection(key));

  left.ack = 201;
  tracker.processPacket(left);
  EXPECT_FALSE(tracker.getConnection(key));
}

TEST(ConnectionTrackerTest, ReusesKeyForNewOpeningSequence) {
  ConnectionTracker tracker;
  const ConnectionKey key{1, 2, 1000, 80};

  Packet syn{};
  syn.src_ip = 1;
  syn.dst_ip = 2;
  syn.src_port = 1000;
  syn.dst_port = 80;
  syn.syn = true;
  syn.seq = 100;
  tracker.processPacket(syn);
  tracker.processPacket(syn);

  const auto retransmitted = tracker.getConnection(key);
  ASSERT_TRUE(retransmitted);
  EXPECT_EQ(retransmitted->firstToSecond.segments, 2u);

  syn.seq = 200;
  tracker.processPacket(syn);

  const auto replacement = tracker.getConnection(key);
  ASSERT_TRUE(replacement);
  EXPECT_EQ(replacement->firstToSecond.segments, 1u);
  EXPECT_EQ(replacement->initiatorNextSeq, 201u);
}

TEST(ConnectionTrackerTest, BoundsCapacityAndExpiresAtIdleDeadline) {
  using namespace std::chrono_literals;
  ConnectionTracker tracker{1, 10s};
  const auto start = ConnectionTracker::Clock::time_point{};

  Packet first{};
  first.src_ip = 1;
  first.dst_ip = 2;
  first.src_port = 1000;
  first.dst_port = 80;
  first.syn = true;

  Packet second = first;
  second.src_port = 1001;

  tracker.processPacket(first, start);
  tracker.processPacket(second, start + 1s);
  EXPECT_EQ(tracker.getActiveConnectionsCount(), 1u);
  EXPECT_FALSE(tracker.getConnection({1, 2, 1001, 80}));

  tracker.processPacket(first, start + 2s);
  EXPECT_EQ(tracker.expireInactive(start + 11s), 0u);
  EXPECT_EQ(tracker.expireInactive(start + 12s), 1u);

  tracker.processPacket(second, start + 12s);
  EXPECT_TRUE(tracker.getConnection({1, 2, 1001, 80}));
}