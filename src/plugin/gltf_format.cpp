#include "stagekit/plugin/gltf_format.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

#include "stagekit/import/blender.hpp"
#include "stagekit/import/file_kinds.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr std::array<std::string_view, 10> kStarts{
    "glTF",     "BLENDER", "\x1F\x8B", "\x28\xB5\x2F\xFD", "Kaydara", "ply", "solid",
    "PXR-USDC", "#usda",   "PK"};
const std::string kSize = "--size";

bool isText(ByteView start) {
    return std::ranges::none_of(start,
                                [](std::uint8_t one) { return one < ' ' && !std::isspace(one); });
}

ModelAsset scaled(ModelAsset model, float size) {
    Bounds bounds;
    for (const AssetPart& part : model.parts) {
        for (const AssetMesh& mesh : part.meshes) {
            for (const Vertex& vertex : mesh.vertices) {
                bounds.add(part.place.point(vertex.position));
            }
        }
    }
    const Vec3 wide = bounds.size();
    const float longest = std::max({wide.x, wide.y, wide.z});
    if (longest <= 0) {
        return model;
    }
    const float scale = size / kUnitsPerMeter / longest;
    const Vec3 middle = bounds.center();
    const Matrix change = Placement{
        .position = Vec3{middle.x, bounds.low.y, middle.z} * -scale,
        .scale = {scale, scale,
                  scale}}.matrix();
    for (AssetPart& part : model.parts) {
        part.place = change * part.place;
    }
    return model;
}

ModelAsset readWithBlender(const fs::path& file, std::vector<std::string>& lost) {
    const TemporaryFolder work;
    fs::path blend = file;
    if (lowerExtension(file) != ".blend") {
        blend = work.path() / "scene.blend";
        convertToBlend(file, blend);
    }
    const fs::path exported = work.path() / "scene.glb";
    exportBlend(blend, exported);
    return readGltf(exported, lost);
}

std::vector<std::string> writeBlend(const Asset& asset, const ModelAsset& model,
                                    const fs::path& file, bool keepsSource) {
    if (keepsSource && isModelFile(asset.source) && lowerExtension(asset.source) != ".blend") {
        convertToBlend(asset.source, file);
        return {};
    }
    const TemporaryFolder work;
    const fs::path exported = work.path() / "models.glb";
    writeGltf(model, exported);
    convertToBlend(exported, file);
    return asset.lost;
}

class GltfFormat final : public IFormat {
public:
    FormatInfo info() const override {
        return {.id = "gltf",
                .title = "glTF and Blender",
                .reads = modelEndings(),
                .writes = {".glb", ".blend"},
                .options = {{kSize, "how many units the longest side gets, 100 to a metre"}}};
    }

    bool recognises(ByteView start) const override {
        const std::string_view text(reinterpret_cast<const char*>(start.data()), start.size());
        return isText(start) ||
               std::ranges::any_of(kStarts, [&](auto one) { return text.starts_with(one); });
    }

    Asset read(const fs::path& file, const OptionValues&) const override {
        const std::string kind = lowerExtension(file);
        std::vector<std::string> lost;
        ModelAsset model =
            kind == ".glb" || kind == ".gltf" ? readGltf(file, lost) : readWithBlender(file, lost);
        return {file, std::move(model), std::move(lost)};
    }

    std::vector<std::string> write(const Asset& asset, const fs::path& file,
                                   const OptionValues& options) const override {
        const auto* found = std::get_if<ModelAsset>(&asset.content);
        if (found == nullptr) {
            fail("a picture cannot become a model like {}", file.filename().string());
        }
        const int size = numberIn(options, kSize, 0);
        const ModelAsset model = size > 0 ? scaled(*found, static_cast<float>(size)) : *found;
        if (lowerExtension(file) == ".blend") {
            return writeBlend(asset, model, file, size == 0);
        }
        writeGltf(model, file);
        return asset.lost;
    }
};

}  // namespace

std::shared_ptr<const IFormat> gltfFormat() { return std::make_shared<GltfFormat>(); }

}  // namespace stagekit
