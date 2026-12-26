#pragma once

#include <string>

#include "stagekit/framework/screen_look.hpp"
#include "stagekit/level/scene.hpp"
#include "stagekit/stage/baked_light.hpp"
#include "stagekit/stage/daylight.hpp"

namespace stagekit::level {

struct StageLight {
    Daylight day;
    std::string sky;
    bool baked = false;
    std::string bakeQuality{kUsualBake};
    ScreenLook screen;
    std::string music;

    [[nodiscard]] LiveLight live() const { return baked ? liveLight(day) : LiveLight{}; }
    bool operator==(const StageLight&) const = default;
};

[[nodiscard]] Object newLight(StageLight light);
[[nodiscard]] Object newLamp();
[[nodiscard]] Lamp lampOf(const Object& object);
[[nodiscard]] const Object* findLight(const Scene& scene);

}  // namespace stagekit::level
