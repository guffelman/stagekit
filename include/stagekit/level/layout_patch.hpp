#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "stagekit/level/scene.hpp"

namespace stagekit::level {

inline constexpr float kScaleStep = 0.1F;
inline constexpr float kMaxScale = 25.5F;

[[nodiscard]] std::size_t recordSize(std::string_view tag);
[[nodiscard]] bool hasScale(std::string_view tag);
[[nodiscard]] bool nameFits(const Object& object);
[[nodiscard]] Vec3 fitScale(const Object& object, const Vec3& scale);
[[nodiscard]] std::string everyLayerList(std::string_view tag);
[[nodiscard]] std::vector<Object> readObjects(ByteView layout);
[[nodiscard]] Bytes patchLayout(const Scene& scene, std::size_t file);

}  // namespace stagekit::level
