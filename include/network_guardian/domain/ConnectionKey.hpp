#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

struct Endpoint {
  uint32_t ip{0};
  uint16_t port{0};

  bool operator==(const Endpoint &other) const {
    return ip == other.ip && port == other.port;
  }

  bool operator<(const Endpoint &other) const {
    return ip < other.ip || (ip == other.ip && port < other.port);
  }
};

struct ConnectionKey {
  ConnectionKey() = default;

  ConnectionKey(uint32_t srcIp, uint32_t dstIp, uint16_t srcPort,
                uint16_t dstPort)
      : first_{srcIp, srcPort}, second_{dstIp, dstPort} {
    if (second_ < first_) {
      std::swap(first_, second_);
    }
  }

  Endpoint first() const { return first_; }
  Endpoint second() const { return second_; }

  bool operator==(const ConnectionKey &other) const {
    return first_ == other.first_ && second_ == other.second_;
  }

private:
  Endpoint first_{};
  Endpoint second_{};
};

struct ConnectionKeyHash {
  std::size_t operator()(const ConnectionKey &key) const {
    const auto first = key.first();
    const auto second = key.second();
    return std::hash<uint64_t>()((uint64_t{first.ip} << 32) | second.ip) ^
           std::hash<uint32_t>()((uint32_t{first.port} << 16) | second.port);
  }
};