#include <algorithm>
#include <cmath>
#include <numeric>

#include "export/glb_file.hpp"
#include "export/linear_color.hpp"
#include "formats/finish_name.hpp"
#include "formats/surface_layers_json.hpp"
#include "stagekit/import/gltf_nodes.hpp"
#include "stagekit/plugin/gltf_format.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using exporter::GlbFile;
using exporter::Json;
using Target = GlbFile::Target;

constexpr const char* kBrightGlow = "KHR_materials_emissive_strength";

bool isBright(const AssetMaterial& material) { return std::ranges::max(material.glow) > 1; }

Json number(float value) {
    constexpr float kLargestWhole = 1 << 24;
    return value == std::trunc(value) && std::abs(value) <= kLargestWhole
               ? Json(static_cast<std::int64_t>(value))
               : Json(value);
}

Json settingsOf(const AssetPart& part) {
    Json out = Json::object();
    if (!part.drawn && !importer::isSolidName(part.name)) {
        out["draw"] = false;
    }
    if (!part.solid) {
        out["solid"] = false;
    }
    if (part.distance) {
        out["distance"] = number(*part.distance);
    }
    return out;
}

std::string nodeName(const AssetPart& part) {
    if (part.level > 0 && importer::farLevelOf(part.name) != part.level) {
        return std::format("{}_lod{}", part.name, part.level);
    }
    return part.name;
}

bool countsUp(const std::vector<std::uint32_t>& triangles, std::size_t vertices) {
    std::vector<std::uint32_t> order(vertices);
    std::iota(order.begin(), order.end(), 0U);
    return triangles == order;
}

std::array<float, 4> unscaled(const Color& color) {
    constexpr float kFull = 255;
    std::array<float, 4> out{};
    std::ranges::transform(color, out.begin(), [](std::uint8_t channel) {
        return static_cast<float>(channel) / kFull;
    });
    return out;
}

class ModelWriter {
public:
    explicit ModelWriter(const ModelAsset& model) : model_(model) {}

    void save(const std::filesystem::path& file) {
        for (const AssetPicture& picture : model_.pictures) {
            const std::size_t image = file_.addImage(picture.image);
            if (!picture.name.empty()) {
                file_.root()["images"][image]["name"] = picture.name;
            }
            file_.add("textures", {{"source", image}});
        }
        for (const AssetMaterial& material : model_.materials) {
            file_.add("materials", materialJson(material));
        }
        if (std::ranges::any_of(model_.materials, isBright)) {
            file_.root()["extensionsUsed"] = {kBrightGlow};
        }
        for (const AssetPart& part : model_.parts) {
            addPart(part);
        }
        file_.root()["scenes"] = Json::array({{{"nodes", nodes_}}});
        file_.root()["scene"] = 0;
        file_.save(file);
    }

private:
    void addPicture(Json& owner, const char* name, std::optional<std::size_t> picture) const {
        if (picture) {
            owner[name] = {{"index", *picture}};
        }
    }

    [[nodiscard]] Json materialJson(const AssetMaterial& material) const {
        Json shading{{"metallicFactor", number(material.metal)},
                     {"roughnessFactor", number(material.rough)}};
        if (material.color != std::array<float, 4>{1, 1, 1, 1}) {
            shading["baseColorFactor"] = material.color;
        }
        addPicture(shading, "baseColorTexture", material.colorPicture);
        addPicture(shading, "metallicRoughnessTexture", material.surfacePicture);
        constexpr std::array kModes{"OPAQUE", "MASK", "BLEND"};
        Json out{{"name", material.name},
                 {"doubleSided", material.bothSides},
                 {"alphaMode", kModes.at(static_cast<std::size_t>(material.alpha))},
                 {"pbrMetallicRoughness", shading}};
        if (material.glow != std::array<float, 3>{}) {
            const float brightness = std::max(1.0F, std::ranges::max(material.glow));
            std::array<float, 3> glow = material.glow;
            std::ranges::for_each(glow, [&](float& channel) { channel /= brightness; });
            out["emissiveFactor"] = glow;
            if (isBright(material)) {
                out["extensions"][kBrightGlow] = {{"emissiveStrength", brightness}};
            }
        }
        addPicture(out, "normalTexture", material.normalPicture);
        addPicture(out, "emissiveTexture", material.glowPicture);
        if (material.finish != Finish::Plain) {
            out["extras"]["finish"] = finishName(material.finish);
        }
        if (material.palette) {
            Json palette{{"channel", material.palette->channel}};
            addPicture(palette, "picture", material.palette->picture);
            addPicture(palette, "mask", material.palette->mask);
            out["extras"]["palette"] = std::move(palette);
        }
        if (material.layers) {
            out["extras"]["layers"] = layersJson(*material.layers);
        }
        if (material.dirt) {
            out["extras"]["dirt"] = dirtJson(*material.dirt);
        }
        if (material.fade != SurfaceFade{}) {
            out["extras"]["fade"] = fadeJson(material.fade);
        }
        if (material.leafCut) {
            out["extras"]["leafCut"] = leafCutJson(*material.leafCut);
        }
        if (material.recolor != SurfaceRecolor{}) {
            out["extras"]["recolor"] = recolorJson(material.recolor);
        }
        if (material.through != SurfaceThrough{}) {
            out["extras"]["through"] = throughJson(material.through);
        }
        if (material.fadesByVertex) {
            out["extras"]["fadesByVertex"] = true;
        }
        return out;
    }

    void addPart(const AssetPart& part) {
        Json primitives = Json::array();
        for (const AssetMesh& mesh : part.meshes) {
            if (!mesh.triangles.empty()) {
                primitives.push_back(primitive(mesh));
            }
        }
        if (primitives.empty()) {
            return;
        }
        const std::string name = nodeName(part);
        Json node{{"name", name},
                  {"mesh", file_.add("meshes", {{"name", name}, {"primitives", primitives}})}};
        if (part.place.cells() != Matrix().cells()) {
            Json cells = Json::array();
            for (std::size_t column = 0; column < 4; ++column) {
                const Vec3 axis = part.place.column(column);
                cells.insert(cells.end(), {axis.x, axis.y, axis.z, column == 3 ? 1.0F : 0.0F});
            }
            node["matrix"] = cells;
        }
        if (Json settings = settingsOf(part); !settings.empty()) {
            node["extras"] = std::move(settings);
        }
        nodes_.push_back(file_.add("nodes", std::move(node)));
    }

    Json primitive(const AssetMesh& mesh) {
        if (mesh.material >= model_.materials.size()) {
            fail("a mesh uses material {} of {}", mesh.material, model_.materials.size());
        }
        const AssetMaterial& material = model_.materials[mesh.material];
        const bool keepsNumbers = material.palette || material.layers;
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> colors;
        for (const Vertex& vertex : mesh.vertices) {
            const auto& [x, y, z] = vertex.position;
            positions.insert(positions.end(), {x, y, z});
            normals.insert(normals.end(), {vertex.normal.x, vertex.normal.y, vertex.normal.z});
            const std::array<float, 4> color =
                keepsNumbers ? unscaled(vertex.colors[0]) : toLinear(vertex.colors[0]);
            colors.insert(colors.end(), color.begin(), color.end());
        }
        Json attributes{{"POSITION", file_.addFloats(positions, 3, Target::Vertices)}};
        const auto addUvs = [&](std::size_t set) {
            std::vector<float> uvs;
            for (const Vertex& vertex : mesh.vertices) {
                uvs.insert(uvs.end(), {vertex.uvs.at(set).u, vertex.uvs.at(set).v});
            }
            attributes[std::format("TEXCOORD_{}", set)] = file_.addFloats(uvs, 2, Target::Vertices);
        };
        if (mesh.uvSets > 0) {
            addUvs(0);
        }
        if (mesh.hasNormals) {
            attributes["NORMAL"] = file_.addFloats(normals, 3, Target::Vertices);
        }
        for (std::size_t set = 1; set < mesh.uvSets; ++set) {
            addUvs(set);
        }
        if (mesh.hasColors[0]) {
            attributes["COLOR_0"] = file_.addFloats(colors, 4, Target::Vertices);
        }
        if (mesh.hasColors[1] && (material.layers || material.dirt)) {
            std::vector<float> weights;
            for (const Vertex& vertex : mesh.vertices) {
                const std::array<float, 4> weight = unscaled(vertex.colors[1]);
                weights.insert(weights.end(), weight.begin(), weight.end());
            }
            attributes["COLOR_1"] = file_.addFloats(weights, 4, Target::Vertices);
        }
        Json out{{"attributes", attributes}, {"material", mesh.material}};
        if (!countsUp(mesh.triangles, mesh.vertices.size())) {
            out["indices"] = file_.addIndices(mesh.triangles);
        }
        return out;
    }

    const ModelAsset& model_;
    GlbFile file_;
    std::vector<std::size_t> nodes_;
};

}  // namespace

void writeGltf(const ModelAsset& model, const std::filesystem::path& file) {
    ModelWriter(model).save(file);
}

}  // namespace stagekit
