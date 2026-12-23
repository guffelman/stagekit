#pragma once

#include <array>

#include "stagekit/formats/model.hpp"

namespace stagekit::tev {

inline constexpr std::uint8_t kPreviousColor = 0;
inline constexpr std::uint8_t kFirstColor = 2;
inline constexpr std::uint8_t kTexelColor = 8;
inline constexpr std::uint8_t kRasterColor = 0x0A;
inline constexpr std::uint8_t kRasterAlphaColor = 0x0B;
inline constexpr std::uint8_t kConstantColor = 0x0E;
inline constexpr std::uint8_t kNoColor = 0x0F;

inline constexpr std::uint8_t kPreviousAlpha = 0;
inline constexpr std::uint8_t kFirstAlpha = 1;
inline constexpr std::uint8_t kTexelAlpha = 4;
inline constexpr std::uint8_t kRasterAlpha = 5;
inline constexpr std::uint8_t kConstantAlpha = 6;
inline constexpr std::uint8_t kNoAlpha = 7;

inline constexpr std::uint8_t kFirstChannel = 4;
inline constexpr std::uint8_t kSecondChannel = 5;
inline constexpr std::uint8_t kScale1 = 0;
inline constexpr std::uint8_t kScale4 = 2;
inline constexpr std::uint8_t kNone = 0xFF;

struct Stage {
    std::array<std::uint8_t, 4> color;
    std::array<std::uint8_t, 4> alpha;
    std::uint8_t texture = kNone;
    std::uint8_t coordinate = kNone;
    std::uint8_t channel = kNone;
    std::uint8_t scale = kScale1;
    std::uint8_t swap = 0;
};

void setStage(Material& out, std::size_t index, const Stage& stage);

}  // namespace stagekit::tev
