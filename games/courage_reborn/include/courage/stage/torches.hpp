#pragma once

#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace stagekit {

struct Torch {
    std::string_view actor;
    std::vector<unsigned> flames;
    float height = 0;
    unsigned turnedBits = 0;
    bool burnsAlone = false;

    [[nodiscard]] bool isLit(std::uint32_t params, const std::function<bool(unsigned)>& isOn) const;
};

[[nodiscard]] const Torch* findTorch(std::string_view actor);

}  // namespace stagekit
