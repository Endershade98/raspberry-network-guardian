// tests/unit/test_connection_tracker.cpp

#include <gtest/gtest.h>

#include <network_guardian/application/ConnectionTracker.hpp>

TEST(ConnectionTrackerTest, StartsEmpty) {
  ConnectionTracker tracker;

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 0);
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

  auto result = tracker.getConnection({1, 2, 1000, 80});

  ASSERT_TRUE(result);

  EXPECT_EQ(result->state, ConnectionState::SYN_RECEIVED);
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
  reply.ack = 102; // Incorrect acknowledgement of the opening SYN.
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

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 0);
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
  reply.payloadBytes = 12;
  reply.ack=1;
  tracker.processPacket(reply);
  tracker.processPacket(reply); // Count observed bytes, including duplicates.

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

  // The same addresses and ports with different IP/port pairings.
  syn.src_ip = 1;
  syn.dst_ip = 2;
  tracker.processPacket(syn);

  EXPECT_EQ(tracker.getActiveConnectionsCount(), 2u);
  EXPECT_TRUE(tracker.getConnection({2, 1, 50000, 80}));
  EXPECT_TRUE(tracker.getConnection({1, 2, 50000, 80}));
}