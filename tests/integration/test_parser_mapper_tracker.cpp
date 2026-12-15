#include <gtest/gtest.h>

#include <network_guardian/application/ConnectionTracker.hpp>
#include <network_guardian/application/PacketMapper.hpp>
#include <network_guardian/application/PacketParser.hpp>

TEST(Pipeline, ParserToTracker) {
  PacketParser parser;
  PacketMapper mapper;
  ConnectionTracker tracker;

  uint8_t raw[64]{};
  raw[12] = 0x08; // EtherType IPv4 (0x0800).
  raw[14] = 0x45; // IPv4, header da 20 byte.
  raw[17] = 45;   // 20 byte IPv4 + 24 byte TCP + 1 byte di payload.
  raw[23] = 6;    // Protocollo TCP.
  raw[29] = 1;    // IP sorgente 0.0.0.1.
  raw[33] = 2;    // IP destinazione 0.0.0.2.
  raw[35] = 100;  // Porta sorgente 100.
  raw[37] = 80;   // Porta destinazione 80.
  raw[46] = 0x60; // TCP Data Offset di 6 parole, cioè 24 byte.
  raw[47] = 0x02; // SYN.

  const auto parsed = parser.parse(raw, sizeof(raw));
  ASSERT_TRUE(parsed);

  const Packet packet = mapper.map(*parsed);
  ASSERT_EQ(packet.src_ip, 1u);
  ASSERT_EQ(packet.dst_ip, 2u);
  ASSERT_EQ(packet.src_port, 100u);
  ASSERT_EQ(packet.dst_port, 80u);
  ASSERT_EQ(packet.payloadBytes, 1u);

  tracker.processPacket(packet);
  ASSERT_EQ(tracker.getActiveConnectionsCount(), 1u);

  const auto flow = tracker.getConnection({1, 2, 100, 80});
  ASSERT_TRUE(flow);
  EXPECT_EQ(flow->firstToSecond.segments, 1u);
  EXPECT_EQ(flow->firstToSecond.payloadBytes, 1u);
}