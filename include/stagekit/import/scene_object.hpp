#pragma once

#include <string>
#include <vector>

#include "stagekit/formats/lighting.hpp"
#include "stagekit/formats/model.hpp"

namespace stagekit {

struct SurfaceName {
    std::string name = "default";
    std::string steps;
};

struct SceneObject {
    std::string name;
    Matrix matrix;
    Model model;
    std::vector<SurfaceName> surfaces;
    unsigned slot = 0;
    bool drawn = true;
    bool solid = true;
};

}  // namespace stagekit
