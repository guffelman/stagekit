#pragma once

#include <string>
#include <string_view>

#include "stagekit/formats/model.hpp"

namespace stagekit {

inline constexpr std::string_view kMaterialEffects = "materials/";

[[nodiscard]] std::string effectName(std::string_view material);
[[nodiscard]] std::string onlyMaterial(std::string_view effect, std::string_view shader);
[[nodiscard]] bool takesEffect(const Material& material);
[[nodiscard]] std::string shownEffect(const Model& model, const Mesh& mesh);
void addEffectMark(Model& model, std::size_t material);

}  // namespace stagekit
