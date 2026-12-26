#pragma once

#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr std::string_view kProbesFile = "light_probes.dat";

struct LightProbe {
    Vec3 position;
    Vec3 light;
    float lamps = 1;
};

struct ProbeGrid {
    float spacing = 0;
    Vec3 shade;
    float ambient = 1;
    float groundLight = 1;
    std::vector<LightProbe> probes;

    [[nodiscard]] Bytes write() const;
    [[nodiscard]] static ProbeGrid read(ByteView data);
};

}  // namespace stagekit
