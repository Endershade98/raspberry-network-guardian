#pragma once

#include <cstdint>
#include <optional>

#include <network_guardian/domain/ConnectionKey.hpp>
#include <network_guardian/domain/ConnectionState.hpp>

enum class FlowDirection { FirstToSecond, SecondToFirst };

struct DirectionCounters {
  uint64_t segments{0};
  uint64_t payloadBytes{0};
};

struct FinObservation {
  std::optional<uint32_t> nextSeq{};
  bool acknowledged{false};
};

struct Connection {
  ConnectionKey key{};
  ConnectionState state{ConnectionState::CLOSED};

  uint32_t last_seq{0};
  uint32_t last_ack{0};

  std::optional<FlowDirection> initiatorDirection{};
  DirectionCounters firstToSecond{};
  DirectionCounters secondToFirst{};

  uint32_t openingSynSeq{0};
  uint32_t initiatorNextSeq{0};
  std::optional<uint32_t> responderNextSeq{};
  FinObservation firstFin{};
  FinObservation secondFin{};
};