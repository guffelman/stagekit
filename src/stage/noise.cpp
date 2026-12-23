#include "stagekit/stage/noise.hpp"

#include <algorithm>
#include <cmath>

namespace stagekit::nature {
namespace {

float gridValue(int x, int y, std::uint32_t seed) {
    std::uint32_t value = static_cast<std::uint32_t>(x) * 374761393U +
                          static_cast<std::uint32_t>(y) * 668265263U + seed * 2246822519U;
    value = (value ^ value >> 13U) * 1274126177U;
    value ^= value >> 16U;
    return static_cast<float>(value >> 8U) / 0x1p23F - 1.0F;
}

}  // namespace

float smoothstep(float low, float high, float value) {
    const float t = std::clamp((value - low) / (high - low), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

float mix(float a, float b, float amount) { return a + (b - a) * amount; }

float noise(float x, float y, std::uint32_t seed) {
    const float left = std::floor(x);
    const float top = std::floor(y);
    const int column = static_cast<int>(left);
    const int row = static_cast<int>(top);
    const float u = smoothstep(0, 1, x - left);
    const float v = smoothstep(0, 1, y - top);
    return mix(mix(gridValue(column, row, seed), gridValue(column + 1, row, seed), u),
               mix(gridValue(column, row + 1, seed), gridValue(column + 1, row + 1, seed), u), v);
}

float fractalNoise(float x, float y, int octaves, std::uint32_t seed) {
    float total = 0;
    float weight = 0;
    float size = 1;
    for (int octave = 0; octave < octaves; ++octave) {
        total += noise(x / size, y / size, seed + static_cast<std::uint32_t>(octave)) * size;
        weight += size;
        size /= 2;
    }
    return total / weight;
}

}  // namespace stagekit::nature
