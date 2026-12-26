#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "courage/stage/stage.hpp"
#include "stagekit/formats/lighting.hpp"
#include "stagekit/import/scene_object.hpp"

namespace stagekit {

struct Scene {
    std::vector<SceneObject> objects;
    std::vector<Spawn> spawns;
    std::vector<Actor> actors;
    std::vector<Lamp> lamps;

    [[nodiscard]] static Scene read(const std::filesystem::path& path,
                                    Lighting lighting = Lighting::Plain);
    void addTo(Room& room, const std::map<std::string, Surface>& surfaces = {}) const;
};

[[nodiscard]] std::vector<std::filesystem::path> modelParts(const std::filesystem::path& path);

}  // namespace stagekit
