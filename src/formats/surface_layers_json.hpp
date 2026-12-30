#pragma once

#include <cstddef>
#include <functional>
#include <optional>

#include "stagekit/import/gltf_file.hpp"
#include "stagekit/plugin/asset.hpp"
#include "stagekit/plugin/surface_layers.hpp"

namespace stagekit {

using PictureFinder =
    std::function<std::optional<std::size_t>(const importer::Json& owner, const char* name)>;

[[nodiscard]] importer::Json layersJson(const SurfaceLayers& layers);
[[nodiscard]] SurfaceLayers layersIn(const importer::Json& entry, const PictureFinder& pictureOf);
[[nodiscard]] importer::Json dirtJson(const SurfaceDirt& dirt);
[[nodiscard]] SurfaceDirt dirtIn(const importer::Json& entry, const PictureFinder& pictureOf);
[[nodiscard]] importer::Json fadeJson(const SurfaceFade& fade);
[[nodiscard]] SurfaceFade fadeIn(const importer::Json& entry, const PictureFinder& pictureOf);
[[nodiscard]] SurfaceRecolor recolorIn(const importer::Json& entry);
[[nodiscard]] importer::Json recolorJson(const SurfaceRecolor& recolor);
[[nodiscard]] importer::Json throughJson(const SurfaceThrough& through);
[[nodiscard]] SurfaceThrough throughIn(const importer::Json& entry);
[[nodiscard]] importer::Json leafCutJson(const LeafCut& cut);
[[nodiscard]] LeafCut leafCutIn(const importer::Json& entry);

}  // namespace stagekit
