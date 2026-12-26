#pragma once

#include <vector>

#include "stagekit/preview/emitter.hpp"

namespace stagekit {

struct ParticleVertex {
    Vec3 position;
    Vec2 uv;
    Vec2 coverUv;
    Color primary{};
    Color secondary{};
};

struct ParticleRun {
    std::size_t texture = 0;
    std::vector<ParticleVertex> corners;
};

struct ParticleView {
    Vec3 right{1, 0, 0};
    Vec3 up{0, 1, 0};
    Vec3 back{0, 0, 1};
};

[[nodiscard]] std::vector<ParticleRun> particleFaces(const Emitter& emitter, const Matrix& place,
                                                     const ParticleView& view);

}  // namespace stagekit
