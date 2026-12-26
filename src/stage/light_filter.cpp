#include "stage/light_filter.hpp"

#include <algorithm>
#include <cmath>

namespace stagekit {
namespace {

constexpr int kNoTexel = -1;
constexpr int kSoftReach = 3;
constexpr int kSharpReach = 1;
constexpr int kFarthestReach = 12;

class Neighborhood {
public:
    Neighborhood(const FlatPart& part, const std::vector<Texel>& texels,
                 const std::vector<TexelLight>& lights)
        : part_(part),
          lights_(lights),
          slots_(static_cast<std::size_t>(part.width) * static_cast<std::size_t>(part.height),
                 kNoTexel) {
        for (std::size_t index = 0; index < texels.size(); ++index) {
            slots_[slotOf(texels[index].x - part.left, texels[index].y - part.top)] =
                static_cast<int>(index);
        }
    }

    [[nodiscard]] Vec3 average(const Texel& texel, int reach, Vec3 TexelLight::* value) const {
        const float softness = 2 / static_cast<float>(reach * reach + 1);
        const int middleX = texel.x - part_.left;
        const int middleY = texel.y - part_.top;
        Vec3 total;
        float weights = 0;
        for (int y = std::max(0, middleY - reach); y <= std::min(part_.height - 1, middleY + reach);
             ++y) {
            for (int x = std::max(0, middleX - reach);
                 x <= std::min(part_.width - 1, middleX + reach); ++x) {
                const int index = slots_[slotOf(x, y)];
                if (index == kNoTexel) {
                    continue;
                }
                const TexelLight& light = lights_[static_cast<std::size_t>(index)];
                if (light.isBuried || (value == &TexelLight::bounced && !light.hasBounce)) {
                    continue;
                }
                const auto apart = static_cast<float>((x - middleX) * (x - middleX) +
                                                      (y - middleY) * (y - middleY));
                const float weight = std::exp(-apart * softness);
                total = total + light.*value * weight;
                weights += weight;
            }
        }
        if (weights > 0) {
            return total * (1 / weights);
        }
        return reach < kFarthestReach ? average(texel, reach * 2, value) : Vec3{};
    }

private:
    [[nodiscard]] std::size_t slotOf(int x, int y) const {
        return static_cast<std::size_t>(y * part_.width + x);
    }

    const FlatPart& part_;
    const std::vector<TexelLight>& lights_;
    std::vector<int> slots_;
};

}  // namespace

std::vector<Vec3> smoothed(const FlatPart& part, const std::vector<Texel>& texels,
                           const std::vector<TexelLight>& lights) {
    const Neighborhood near(part, texels, lights);
    std::vector<Vec3> out(texels.size());
    std::ranges::transform(texels, out.begin(), [&](const Texel& texel) {
        return near.average(texel, kSharpReach, &TexelLight::direct) +
               near.average(texel, kSoftReach, &TexelLight::bounced);
    });
    return out;
}

}  // namespace stagekit
