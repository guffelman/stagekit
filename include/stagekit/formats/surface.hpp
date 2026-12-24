#pragma once

#include <array>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

inline constexpr unsigned kNoExit = 0x3F;

enum class PassFlag : std::uint32_t {
    Object = 1U << 14U,
    Camera = 1U << 15U,
    Link = 1U << 16U,
    Arrow = 1U << 17U,
    Boomerang = 1U << 19U,
    Rope = 1U << 20U,
    Shadow = 1U << 22U,
    Bomb = 1U << 23U,
};

enum class SurfaceFlag : std::uint32_t {
    Hookshot = 1U << 18U,
    NoHorse = 1U << 21U,
    MonkeyBars = 1U << 31U,
};

inline constexpr unsigned kFootstepVariants = 8;

struct Surface {
    std::array<std::uint32_t, 4> codes{0x00003FFF, 0x000050FF, 0xFFFFFF00, 0};
    bool water = false;

    [[nodiscard]] unsigned exit() const { return codes[0] & kNoExit; }
    [[nodiscard]] Surface withExit(unsigned index) const;
    [[nodiscard]] Surface withMaterial(unsigned material, unsigned variant = 0) const;
    [[nodiscard]] unsigned ground() const;
    [[nodiscard]] Surface withGround(unsigned code) const;
    [[nodiscard]] Surface withWall(unsigned code) const;
    [[nodiscard]] bool passes(PassFlag flag) const;
    [[nodiscard]] Surface withPass(PassFlag flag) const;
    [[nodiscard]] Surface withFlag(SurfaceFlag flag) const;
    [[nodiscard]] Surface withSpecial(unsigned code) const;
    [[nodiscard]] Surface withMagnet(unsigned code) const;
    [[nodiscard]] Surface withCamera(unsigned code) const;
    [[nodiscard]] Surface asWater() const;
    [[nodiscard]] Surface withoutLinks() const;

    bool operator==(const Surface&) const = default;
    auto operator<=>(const Surface&) const = default;
};

struct SurfaceTable {
    std::vector<Surface> rows;

    [[nodiscard]] static SurfaceTable read(ByteView data);
    [[nodiscard]] Bytes write(unsigned room) const;
};

[[nodiscard]] Bytes defaultFootsteps();

}  // namespace stagekit
