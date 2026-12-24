#pragma once

#include <cstddef>
#include <cstdint>

namespace stagekit::field {

inline constexpr std::size_t kCullMode = 0x001;
inline constexpr std::size_t kColorChanNum = 0x002;
inline constexpr std::size_t kTexGenNum = 0x003;
inline constexpr std::size_t kTevStageNum = 0x004;
inline constexpr std::size_t kZCompLoc = 0x005;
inline constexpr std::size_t kZMode = 0x006;
inline constexpr std::size_t kDither = 0x007;
inline constexpr std::size_t kMatColor = 0x008;
inline constexpr std::size_t kColorChan = 0x00C;
inline constexpr std::size_t kAmbColor = 0x014;
inline constexpr std::size_t kLight = 0x018;
inline constexpr std::size_t kTexCoord = 0x028;
inline constexpr std::size_t kTexCoord2 = 0x038;
inline constexpr std::size_t kTexMtx = 0x048;
inline constexpr std::size_t kPostTexMtx = 0x05C;
inline constexpr std::size_t kTexNo = 0x084;
inline constexpr std::size_t kTevKColor = 0x094;
inline constexpr std::size_t kTevKColorSel = 0x09C;
inline constexpr std::size_t kTevKAlphaSel = 0x0AC;
inline constexpr std::size_t kTevOrder = 0x0BC;
inline constexpr std::size_t kTevColor = 0x0DC;
inline constexpr std::size_t kTevStage = 0x0E4;
inline constexpr std::size_t kTevSwap = 0x104;
inline constexpr std::size_t kTevSwapTable = 0x124;
inline constexpr std::size_t kFog = 0x144;
inline constexpr std::size_t kAlphaComp = 0x146;
inline constexpr std::size_t kBlend = 0x148;
inline constexpr std::size_t kNbtScale = 0x14A;

inline constexpr std::size_t kMostTevStages = 16;
inline constexpr std::uint8_t kFirstConstantColor = 0x0C;

inline constexpr std::uint8_t kCullNone = 0;
inline constexpr std::uint8_t kCullBack = 2;

}  // namespace stagekit::field
