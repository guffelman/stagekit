#pragma once

#include <cstdint>

namespace stagekit::nature {

[[nodiscard]] float smoothstep(float low, float high, float value);
[[nodiscard]] float mix(float a, float b, float amount);
[[nodiscard]] float noise(float x, float y, std::uint32_t seed = 0);
[[nodiscard]] float fractalNoise(float x, float y, int octaves, std::uint32_t seed = 0);

}  // namespace stagekit::nature
