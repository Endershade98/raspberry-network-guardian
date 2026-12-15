#include <network_guardian/application/PacketParser.hpp>

#include <cstring>

namespace {
constexpr std::size_t ethernetHeaderSize = 14;
constexpr std::size_t ipv4MinHeaderSize = 20;
constexpr std::size_t tcpMinHeaderSize = 20;
constexpr uint16_t etherTypeIPv4 = 0x0800;
constexpr uint8_t tcpProtocol = 6;
constexpr uint16_t ipv4FragmentMask =
    0x3fff; // More Fragments and fragment offset.

uint16_t readBigEndian16(const uint8_t *bytes) {
  return static_cast<uint16_t>((uint32_t{bytes[0]} << 8) | bytes[1]);
}

uint32_t readBigEndian32(const uint8_t *bytes) {
  return (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) |
         (uint32_t{bytes[2]} << 8) | bytes[3];
}
} // namespace

std::optional<ParsedPacket> PacketParser::parse(const uint8_t *buffer,
                                                std::size_t length) const {
  if (buffer == nullptr)
    return std::nullopt;

  ParsedPacket packet{};
  std::size_t tcpOffset = 0;
  if (!parseEthernet(buffer, length, packet.ethernet) ||
      !parseIPv4(buffer, length, packet.ipv4, tcpOffset)) {
    return std::nullopt;
  }

  // Ethernet padding is outside the IPv4 datagram.
  const std::size_t ipv4End = ethernetHeaderSize + packet.ipv4.totalLength;
  if (!parseTCP(buffer, ipv4End, tcpOffset, packet.tcp))
    return std::nullopt;

  return packet;
}

bool PacketParser::parseEthernet(const uint8_t *buffer, std::size_t length,
                                 EthernetHeader &header) const {
  if (length < ethernetHeaderSize)
    return false;

  std::memcpy(header.destination, buffer, sizeof(header.destination));
  std::memcpy(header.source, buffer + 6, sizeof(header.source));
  header.etherType = readBigEndian16(buffer + 12);
  return header.etherType == etherTypeIPv4;
}

bool PacketParser::parseIPv4(const uint8_t *buffer, std::size_t length,
                             IPv4Header &header, std::size_t &tcpOffset) const {
  if (length < ethernetHeaderSize + ipv4MinHeaderSize)
    return false;

  const uint8_t *ip = buffer + ethernetHeaderSize;
  header.version = ip[0] >> 4;
  header.ihl = ip[0] & 0x0f;
  if (header.version != 4 || header.ihl < 5)
    return false;

  const std::size_t headerSize = header.ihl * 4;
  header.totalLength = readBigEndian16(ip + 2);
  if (header.totalLength < headerSize ||
      header.totalLength > length - ethernetHeaderSize) {
    return false;
  }

  header.protocol = ip[9];
  const uint16_t fragmentField = readBigEndian16(ip + 6);
  if (header.protocol != tcpProtocol || (fragmentField & ipv4FragmentMask) != 0)
    return false;

  header.sourceAddress = readBigEndian32(ip + 12);
  header.destinationAddress = readBigEndian32(ip + 16);
  tcpOffset = ethernetHeaderSize + headerSize;
  return true;
}

bool PacketParser::parseTCP(const uint8_t *buffer, std::size_t ipv4End,
                            std::size_t offset, TCPHeader &header) const {
  const std::size_t tcpLength = ipv4End - offset;
  if (tcpLength < tcpMinHeaderSize)
    return false;

  const uint8_t *tcp = buffer + offset;
  const std::size_t headerSize = (tcp[12] >> 4) * 4;
  if (headerSize < tcpMinHeaderSize || headerSize > tcpLength)
    return false;
  
  header.payloadBytes = static_cast<uint16_t>(tcpLength - headerSize);
  header.sourcePort = readBigEndian16(tcp);
  header.destinationPort = readBigEndian16(tcp + 2);
  header.sequenceNumber = readBigEndian32(tcp + 4);
  header.acknowledgementNumber = readBigEndian32(tcp + 8);

  const uint8_t flags = tcp[13];
  header.fin = (flags & 0x01) != 0;
  header.syn = (flags & 0x02) != 0;
  header.rst = (flags & 0x04) != 0;
  header.ack = (flags & 0x10) != 0;
  return true;
}
