#include "stagekit/level/stage_light.hpp"

#include <algorithm>
#include <memory>
#include <utility>

namespace stagekit::level {

Object newLight(StageLight light) {
    Object out;
    out.tag = kLightList;
    out.name = "Light, sky and music";
    out.light = std::make_shared<const StageLight>(std::move(light));
    return out;
}

Object newLamp() {
    Object out;
    out.tag = kLampList;
    out.name = "Lamp";
    out.lamp.emplace();
    return out;
}

Lamp lampOf(const Object& object) {
    const auto& [color, reach, cone] = *object.lamp;
    return {.position = object.position,
            .color = color,
            .reach = reach,
            .direction = object.placement().matrix().direction({0, -1, 0}),
            .cone = cone,
            .onSwitch = static_cast<std::uint8_t>(object.params)};
}

const Object* findLight(const Scene& scene) {
    const auto found = std::ranges::find_if(
        scene.objects(), [](const auto& entry) { return entry.second.isLight(); });
    return found != scene.objects().end() ? &found->second : nullptr;
}

}  // namespace stagekit::level
