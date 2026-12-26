#pragma once

#include <nlohmann/json.hpp>

#include "stagekit/level/scene.hpp"

namespace stagekit::level {

[[nodiscard]] nlohmann::json actorToJson(const Object& object);
[[nodiscard]] Object readActor(const nlohmann::json& in);
[[nodiscard]] nlohmann::json lampObjectToJson(const Object& object);
[[nodiscard]] Object readLampObject(const nlohmann::json& in);
[[nodiscard]] nlohmann::json savedObject(const Object& object);
[[nodiscard]] Object readSavedObject(const nlohmann::json& in);
[[nodiscard]] nlohmann::json modelToJson(const Object& object);
[[nodiscard]] Object readModel(const nlohmann::json& in);
[[nodiscard]] ScriptValues readScriptValues(const nlohmann::json& in);

}  // namespace stagekit::level
