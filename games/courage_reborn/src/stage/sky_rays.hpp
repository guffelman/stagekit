#pragma once

#include <vector>

#include "stage/bvh.hpp"

namespace stagekit {

inline constexpr float kRayOffset = 6;

class SkyRays {
public:
    SkyRays(int count, float reach);

    [[nodiscard]] float openness(const Bvh& tree, const Vec3& point, const Vec3& normal) const;

private:
    std::vector<Vec3> rays_;
    float reach_;
};

}  // namespace stagekit
