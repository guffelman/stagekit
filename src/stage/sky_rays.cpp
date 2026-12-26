#include "stage/sky_rays.hpp"

#include <cmath>
#include <numbers>

namespace stagekit {

SkyRays::SkyRays(int count, float reach) : reach_(reach) {
    for (int index = 0; index < count; ++index) {
        const float height = (static_cast<float>(index) + 0.5F) / static_cast<float>(count);
        const float angle =
            static_cast<float>(index) * std::numbers::pi_v<float> * (3 - std::sqrt(5.0F));
        const float radius = std::sqrt(height);
        rays_.push_back(
            {radius * std::cos(angle), std::sqrt(1 - height), radius * std::sin(angle)});
    }
}

float SkyRays::openness(const Bvh& tree, const Vec3& point, const Vec3& normal) const {
    const Vec3 aside =
        normalized(std::abs(normal.y) < 0.9F ? cross(normal, {0, 1, 0}) : cross(normal, {1, 0, 0}));
    const Vec3 ahead = cross(aside, normal);
    const Vec3 from = point + normal * kRayOffset;
    float total = 0;
    for (const Vec3& ray : rays_) {
        total += tree.visibility(from, aside * ray.x + normal * ray.y + ahead * ray.z, reach_);
    }
    return total / static_cast<float>(rays_.size());
}

}  // namespace stagekit
