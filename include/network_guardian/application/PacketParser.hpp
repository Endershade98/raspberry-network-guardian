// include/network_guardian/application/PacketParser.hpp

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <network_guardian/domain/Packet.hpp>

class PacketParser {
public:
  // The buffer is borrowed for this call. Accepts Ethernet II carrying
  // a complete, unfragmented IPv4 datagram with a TCP header.
  std::optional<ParsedPacket> parse(const uint8_t *buffer,
                                    std::size_t length) const;

private:
  bool parseEthernet(const uint8_t *buffer, std::size_t length,
                     EthernetHeader &header) const;

  bool parseIPv4(const uint8_t *buffer, std::size_t length, IPv4Header &header,
                 std::size_t &tcpOffset) const;

  bool parseTCP(const uint8_t *buffer, std::size_t ipv4End, std::size_t offset,
                TCPHeader &header) const;
};
