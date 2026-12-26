#pragma once

#include <map>
#include <string>

#include "stagekit/formats/surface.hpp"

namespace stagekit {

struct SurfaceKind {
    std::string title;
    Surface surface;
};

struct SurfaceKinds {
    std::map<std::string, SurfaceKind> kinds;
    std::map<std::string, unsigned> steps;

    [[nodiscard]] static const SurfaceKinds& known();
};

[[nodiscard]] std::string surfaceTitles();

}  // namespace stagekit
