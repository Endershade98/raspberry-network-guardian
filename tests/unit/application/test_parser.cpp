// tests/unit/test_connection_tracker.cpp

#include <gtest/gtest.h>

#include <network_guardian/application/PacketParser.hpp>

#include <vector>

class PacketParserTest : public ::testing::Test {
protected:
  PacketParser parser;

  std::vector<uint8_t> buildPacket(uint8_t version = 4, uint8_t ihl = 5,
                                   uint8_t protocol = 6, uint8_t flags = 0x02) {

    std::vector<uint8_t> buffer(14 + (ihl * 4) + 20, 0);

    // ethernet ipv4

    buffer[12] = 0x08;
    buffer[13] = 0x00;

    // IPv4 total length excludes Ethernet.
    buffer[17] = static_cast<uint8_t>(buffer.size() - 14);

    // ipv4

    buffer[14] = (version << 4) | ihl;

    buffer[23] = protocol;

    // tcp flags

    auto tcp = 14 + ihl * 4;

    buffer[tcp + 12] = 0x50;
    buffer[tcp + 13] = flags;

    return buffer;
  }
};

TEST_F(PacketParserTest, RejectsShortEthernet) {
  uint8_t buffer[5]{};

  auto result = parser.parse(buffer, 5);

  EXPECT_FALSE(result.has_value());
}

TEST_F(PacketParserTest, ParsesValidIPv4TCP) {
  auto raw = buildPacket();

  auto result = parser.parse(raw.data(), raw.size());

  EXPECT_TRUE(result.has_value());
}

TEST_F(PacketParserTest, RejectsIPv6) {
  auto raw = buildPacket(6);

  EXPECT_FALSE(parser.parse(raw.data(), raw.size()).has_value());
}

TEST_F(PacketParserTest, RejectsInvalidIHL) {
  auto raw = buildPacket(4, 4);

  EXPECT_FALSE(parser.parse(raw.data(), raw.size()).has_value());
}

TEST_F(PacketParserTest, RejectsUDP) {
  auto raw = buildPacket(4, 5, 17);

  EXPECT_FALSE(parser.parse(raw.data(), raw.size()).has_value());
}

TEST_F(PacketParserTest, ParsesSYN) {
  auto raw = buildPacket(4, 5, 6, 0x02);

  auto packet = parser.parse(raw.data(), raw.size());

  ASSERT_TRUE(packet);

  EXPECT_TRUE(packet->tcp.syn);
}

TEST_F(PacketParserTest, ParsesACK) {
  auto raw = buildPacket(4, 5, 6, 0x10);

  auto packet = parser.parse(raw.data(), raw.size());

  ASSERT_TRUE(packet);

  EXPECT_TRUE(packet->tcp.ack);
}

TEST_F(PacketParserTest, ParsesFIN) {
  auto raw = buildPacket(4, 5, 6, 0x01);

  auto packet = parser.parse(raw.data(), raw.size());

  ASSERT_TRUE(packet);

  EXPECT_TRUE(packet->tcp.fin);
}

TEST_F(PacketParserTest, ParsesRST) {
  auto raw = buildPacket(4, 5, 6, 0x04);

  auto packet = parser.parse(raw.data(), raw.size());

  ASSERT_TRUE(packet);

  EXPECT_TRUE(packet->tcp.rst);
}

TEST_F(PacketParserTest, RejectsEveryTruncatedPrefix) {
  const auto frame = buildPacket();
  for (std::size_t length = 0; length < frame.size(); ++length)
    EXPECT_FALSE(parser.parse(frame.data(), length)) << length;
}

TEST_F(PacketParserTest, ValidatesIPv4LengthAgainstHeaderAndCapture) {
  auto frame = buildPacket();
  for (const int ipLength : {0, 19, 39, 41}) {
    frame[17] = static_cast<uint8_t>(ipLength);
    EXPECT_FALSE(parser.parse(frame.data(), frame.size())) << ipLength;
  }
}

TEST_F(PacketParserTest, IgnoresPaddingButRejectsTCPHeaderExtendingIntoIt) {
  auto frame = buildPacket();
  frame.resize(frame.size() + 8, 0);
  ASSERT_TRUE(parser.parse(frame.data(), frame.size()));

  frame[46] = 0x60; // The declared TCP options would be in the padding.
  EXPECT_FALSE(parser.parse(frame.data(), frame.size()));

  frame[46] = 0x40; // Smaller than the minimum TCP header.
  EXPECT_FALSE(parser.parse(frame.data(), frame.size()));
}

TEST_F(PacketParserTest, RejectsIPv4FragmentsButAcceptsDontFragment) {
  auto frame = buildPacket();
  frame[20] = 0x40; // Don't Fragment.
  EXPECT_TRUE(parser.parse(frame.data(), frame.size()));

  frame[20] = 0x20; // More Fragments, offset zero.
  EXPECT_FALSE(parser.parse(frame.data(), frame.size()));

  frame[20] = 0;
  frame[21] = 1; // Nonzero fragment offset.
  EXPECT_FALSE(parser.parse(frame.data(), frame.size()));
}

TEST_F(PacketParserTest, ParsesOptionsAndBigEndianFieldsFromAnUnalignedBuffer) {
  auto frame = buildPacket(4, 6);
  frame.resize(frame.size() + 4, 0);
  frame[17] = 48;
  frame[26] = 192;
  frame[28] = 2;
  frame[29] = 1;
  frame[38] = 0xc3;
  frame[39] = 0x50;
  frame[42] = 0x89;
  frame[43] = 0xab;
  frame[44] = 0xcd;
  frame[45] = 0xef;
  frame[50] = 0x60;

  frame.insert(frame.begin(), 0);
  const auto packet = parser.parse(frame.data() + 1, frame.size() - 1);
  ASSERT_TRUE(packet);
  EXPECT_EQ(packet->ipv4.sourceAddress, 0xc0000201u);
  EXPECT_EQ(packet->tcp.sourcePort, 50000);
  EXPECT_EQ(packet->tcp.sequenceNumber, 0x89abcdefu);
  EXPECT_TRUE(packet->tcp.syn);
}
