#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

inline constexpr std::uint16_t kFlowEnd = 0xFFFF;

struct MessageText {
    std::uint16_t id = 0;
    std::uint16_t flag = 0;
    std::uint8_t voice = 0;
    std::uint8_t window = 0;
    std::uint8_t reveal = 0;
    std::uint8_t place = 0;
    std::uint8_t item = 0xFF;
    std::uint8_t align = 0;
    std::uint8_t mood = 0;
    std::uint8_t camera = 0;
    std::uint8_t motion = 0;
    std::uint8_t face = 0;
    std::uint8_t lines = 4;
    std::uint8_t unused = 0;
    std::string text;
};

enum class FlowKind : std::uint8_t { Message = 1, Branch, Event };

struct FlowNode {
    FlowKind kind = FlowKind::Message;
    std::uint8_t detail = 0;
    std::array<std::uint16_t, 3> values{};
};

struct MessageFile {
    std::vector<MessageText> messages;
    std::vector<FlowNode> nodes;
    std::vector<std::uint16_t> branches;
    std::map<std::uint16_t, std::uint16_t> flows;

    [[nodiscard]] static MessageFile read(ByteView data);
    [[nodiscard]] Bytes write() const;
};

}  // namespace stagekit
