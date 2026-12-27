#include "games/built_in.hpp"

#include "courage/import/gamecube_format.hpp"
#include "courage/port/courage_reborn.hpp"
#include "stagekit/plugin/gltf_format.hpp"
#include "stagekit/plugin/picture_format.hpp"

namespace stagekit {

Frameworks builtInFrameworks() {
    Frameworks out;
    out.push_back(std::make_unique<CourageReborn>());
    return out;
}

Formats builtInFormats() {
    Formats out;
    out.add({gltfFormat(), gameCubeFormat(), pictureFormat(drawAsset)});
    return out;
}

}  // namespace stagekit
