#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "stagekit/formats/lighting.hpp"
#include "stagekit/stage/stage.hpp"

namespace stagekit {

struct SceneObject {
    std::string name;
    Matrix matrix;
    Model model;
    std::vector<std::string> surfaces;
    unsigned slot = 0;
    bool drawn = true;
    bool solid = true;
};

struct Scene {
    std::vector<SceneObject> objects;
    std::vector<Spawn> spawns;
    std::vector<Actor> actors;

    [[nodiscard]] static Scene read(const std::filesystem::path& path,
                                    Lighting lighting = Lighting::Plain);
    void addTo(Room& room, const std::map<std::string, Surface>& surfaces = {}) const;
};

[[nodiscard]] std::vector<std::filesystem::path> modelParts(const std::filesystem::path& path);

}  // namespace stagekit
