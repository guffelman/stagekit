#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "formats/finish_name.hpp"
#include "formats/surface_layers_json.hpp"
#include "stagekit/import/gltf_nodes.hpp"
#include "stagekit/import/gltf_shapes.hpp"
#include "stagekit/plugin/gltf_format.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit {
namespace {

using namespace importer;

constexpr std::size_t kMaxDepth = 256;
constexpr float kUsualCutoff = 0.5F;
constexpr const char* kBrightGlow = "KHR_materials_emissive_strength";
constexpr std::array<std::string_view, 3> kKept{"KHR_texture_transform", "KHR_mesh_quantization",
                                                kBrightGlow};

constexpr std::array<std::string_view, 3> kKeptSettings{"draw", "solid", "distance"};
constexpr std::array<std::string_view, 9> kKeptMaterialSettings{
    "finish",        "palette", "layers",  "dirt",   "fade",
    "fadesByVertex", "leafCut", "recolor", "through"};

AlphaMode alphaModeOf(const std::string& mode) {
    if (mode == "BLEND") {
        return AlphaMode::Blend;
    }
    return mode == "MASK" ? AlphaMode::Mask : AlphaMode::Opaque;
}

Color bytesOf(const Vec4& color) {
    return {toByte(color[0]), toByte(color[1]), toByte(color[2]), toByte(color[3])};
}

class AssetReader {
public:
    AssetReader(const GltfFile& file, std::vector<std::string>& lost) : file_(file), lost_(lost) {}

    ModelAsset read() {
        const Json& root = file_.root();
        for (const Json& name : list(root, "extensionsUsed")) {
            if (std::ranges::find(kKept, name.get<std::string>()) == kKept.end()) {
                lose(name.get<std::string>());
            }
        }
        if (!list(root, "animations").empty()) {
            lose("animations");
        }
        for (std::size_t index = 0; index < list(root, "materials").size(); ++index) {
            readMaterial(root["materials"][index], index);
        }
        for (const std::size_t node : topNodes()) {
            findPlaces(node, Matrix(), 0);
        }
        for (const auto& [node, place] : places_) {
            if (file_.item("nodes", node).contains("mesh")) {
                addPart(node, place);
            }
        }
        if (out_.parts.empty()) {
            fail("it holds nothing to show");
        }
        if (pictures_.size() < list(root, "images").size()) {
            lose("pictures no material shows");
        }
        if (!list(root, "cameras").empty()) {
            lose("cameras");
        }
        if (list(root, "scenes").size() > 1) {
            lose("all scenes but one");
        }
        loseEmptyObjects();
        return std::move(out_);
    }

private:
    void lose(const std::string& what) {
        if (std::ranges::find(lost_, what) == lost_.end()) {
            lost_.push_back(what);
        }
    }

    [[nodiscard]] std::vector<std::size_t> topNodes() const {
        const Json& root = file_.root();
        if (!list(root, "scenes").empty()) {
            const Json& scene = file_.item("scenes", root.value("scene", std::size_t{0}));
            return scene.value("nodes", std::vector<std::size_t>{});
        }
        const Json& nodes = list(root, "nodes");
        std::set<std::size_t> top;
        for (std::size_t index = 0; index < nodes.size(); ++index) {
            top.insert(top.end(), index);
        }
        for (const Json& node : nodes) {
            for (const Json& child : list(node, "children")) {
                top.erase(child.get<std::size_t>());
            }
        }
        return {top.begin(), top.end()};
    }

    void loseEmptyObjects() {
        std::set<std::size_t> joints;
        for (const Json& skin : list(file_.root(), "skins")) {
            for (const Json& joint : skin.at("joints")) {
                joints.insert(joint.get<std::size_t>());
            }
        }
        for (const auto& [index, place] : places_) {
            const Json& node = file_.item("nodes", index);
            const bool isUsed = node.contains("mesh") || node.contains("camera") ||
                                node.contains("extensions") || !list(node, "children").empty();
            if (!isUsed && !joints.contains(index)) {
                lose("empty objects");
            }
        }
    }

    void findPlaces(std::size_t index, const Matrix& parent, std::size_t depth) {
        if (depth > kMaxDepth) {
            fail("the scene has more than {} objects inside each other", kMaxDepth);
        }
        const Json& node = file_.item("nodes", index);
        const Matrix place = parent * localMatrix(node);
        if (!places_.emplace(index, place).second) {
            fail("the scene has an object with two parents");
        }
        for (const Json& child : list(node, "children")) {
            findPlaces(child.get<std::size_t>(), place, depth + 1);
        }
    }

    bool setsRepeat(const Json& use) const {
        const Json& texture = file_.item("textures", use.at("index").get<std::size_t>());
        if (!texture.contains("sampler")) {
            return false;
        }
        const Json& sampler = file_.item("samplers", texture["sampler"].get<std::size_t>());
        return sampler.contains("wrapS") || sampler.contains("wrapT");
    }

    std::optional<std::size_t> pictureOf(const Json& owner, const char* name) {
        const auto found = owner.find(name);
        if (found == owner.end()) {
            return std::nullopt;
        }
        const Json& texture = file_.item("textures", found->at("index").get<std::size_t>());
        if (!texture.contains("source")) {
            lose("pictures that are not PNG or JPEG");
            return std::nullopt;
        }
        const auto source = texture["source"].get<std::size_t>();
        const auto [known, isNew] = pictures_.emplace(source, out_.pictures.size());
        if (isNew) {
            const Json& entry = file_.item("images", source);
            const auto key = entry.value("extras", Json::object()).value("key", "");
            const bool isElsewhere =
                !key.empty() && !entry.contains("bufferView") && !entry.contains("uri");
            out_.pictures.push_back({.name = entry.value("name", ""),
                                     .image = isElsewhere ? Image{} : file_.image(source),
                                     .key = key});
        }
        return known->second;
    }

    void readMaterial(const Json& entry, std::size_t index) {
        const Json base = entry.value("pbrMetallicRoughness", Json::object());
        AssetMaterial out;
        out.name = entry.value("name", std::format("material{}", index));
        out.color = base.value("baseColorFactor", out.color);
        out.glow = entry.value("emissiveFactor", out.glow);
        const float brightness = entry.value("extensions", Json::object())
                                     .value(kBrightGlow, Json::object())
                                     .value("emissiveStrength", 1.0F);
        std::ranges::for_each(out.glow, [&](float& channel) { channel *= brightness; });
        out.rough = base.value("roughnessFactor", 1.0F);
        out.metal = base.value("metallicFactor", 1.0F);
        out.alpha = alphaModeOf(entry.value("alphaMode", "OPAQUE"));
        out.bothSides = entry.value("doubleSided", false);

        Json first;
        const auto read = [&](const Json& owner, const char* name) -> std::optional<std::size_t> {
            if (!owner.contains(name)) {
                return std::nullopt;
            }
            if (first.is_null()) {
                first = owner[name];
            } else if (!shareUvs(first, owner[name])) {
                lose("pictures with a layout of their own");
                return std::nullopt;
            }
            if (setsRepeat(owner[name])) {
                lose("how pictures repeat at their edges");
            }
            return pictureOf(owner, name);
        };
        out.colorPicture = read(base, "baseColorTexture");
        out.normalPicture = read(entry, "normalTexture");
        out.surfacePicture = read(base, "metallicRoughnessTexture");
        out.glowPicture = read(entry, "emissiveTexture");
        if (entry.value("alphaCutoff", kUsualCutoff) != kUsualCutoff) {
            lose("where holes of a material begin");
        }
        if (entry.value("normalTexture", Json::object()).value("scale", 1.0F) != 1) {
            lose("how strong a normal picture is");
        }
        if (entry.contains("occlusionTexture")) {
            lose("pictures of crevices");
        }
        const Json extras = entry.value("extras", Json::object());
        for (const auto& [name, value] : extras.items()) {
            if (std::ranges::find(kKeptMaterialSettings, name) == kKeptMaterialSettings.end()) {
                lose("settings of materials");
            }
        }
        if (const auto finish = extras.find("finish"); finish != extras.end()) {
            out.finish = finishNamed(finish->get<std::string>());
        }
        if (const auto palette = extras.find("palette"); palette != extras.end()) {
            if (const auto picture = pictureOf(*palette, "picture")) {
                out.palette = {.picture = *picture,
                               .channel = palette->at("channel").get<std::size_t>(),
                               .mask = read(*palette, "mask")};
                if (out.palette->channel >= kColorChannels) {
                    fail("a palette reads color channel {} of {}", out.palette->channel,
                         kColorChannels);
                }
            }
        }
        const auto find = [this](const Json& owner, const char* name) {
            return pictureOf(owner, name);
        };
        if (const auto layers = extras.find("layers"); layers != extras.end()) {
            out.layers = layersIn(*layers, find);
        }
        if (const auto dirt = extras.find("dirt"); dirt != extras.end()) {
            out.dirt = dirtIn(*dirt, find);
        }
        out.fade = fadeIn(extras.value("fade", Json::object()), find);
        out.fadesByVertex = extras.value("fadesByVertex", false);
        out.recolor = recolorIn(extras.value("recolor", Json::object()));
        out.through = throughIn(extras.value("through", Json::object()));
        if (const auto cut = extras.find("leafCut"); cut != extras.end()) {
            out.leafCut = leafCutIn(*cut);
        }
        uvs_.push_back(first.is_null() ? UvPlace() : uvPlaceOf(first));
        out_.materials.push_back(std::move(out));
    }

    std::size_t materialOf(const Json& primitive) {
        if (primitive.contains("material")) {
            const auto index = primitive["material"].get<std::size_t>();
            if (index >= uvs_.size()) {
                fail("a mesh uses material {}, which does not exist", index);
            }
            return index;
        }
        if (!blank_) {
            blank_ = out_.materials.size();
            out_.materials.push_back({.name = "blank"});
            uvs_.emplace_back();
        }
        return *blank_;
    }

    std::vector<Matrix> bonesOf(const Json& node) {
        std::vector<Matrix> out;
        if (!node.contains("skin")) {
            return out;
        }
        lose("the skeleton");
        const Json& skin = file_.item("skins", node["skin"].get<std::size_t>());
        std::vector<Matrix> binds;
        if (skin.contains("inverseBindMatrices")) {
            binds = file_.matrices(skin["inverseBindMatrices"].get<std::size_t>());
        }
        for (const Json& joint : skin.at("joints")) {
            const auto place = places_.find(joint.get<std::size_t>());
            const Matrix bind = out.size() < binds.size() ? binds[out.size()] : Matrix();
            out.push_back(place != places_.end() ? place->second * bind : bind);
        }
        return out;
    }

    void addPart(std::size_t index, const Matrix& place) {
        const Json& node = file_.item("nodes", index);
        const Json extras = node.value("extras", Json::object());
        AssetPart part;
        part.name = node.value("name", std::format("object{}", index));
        part.level = farLevelOf(part.name);
        part.drawn = isEnabled(extras, "draw") && !isSolidName(part.name);
        part.solid = isEnabled(extras, "solid");
        if (const auto distance = extras.find("distance"); distance != extras.end()) {
            part.distance = distance->get<float>();
        }
        for (const auto& [name, value] : extras.items()) {
            if (std::ranges::find(kKeptSettings, name) == kKeptSettings.end()) {
                lose("settings of objects");
            }
        }
        const std::vector<Matrix> bones = bonesOf(node);
        part.place = bones.empty() ? place : Matrix();
        const Json& mesh = file_.item("meshes", node["mesh"].get<std::size_t>());
        const auto shapes = mesh.value("weights", std::vector<float>{});
        for (const Json& primitive : mesh.at("primitives")) {
            if (!list(primitive, "targets").empty()) {
                lose("shape keys");
            }
            part.meshes.push_back(readMesh(primitive, shapes, bones));
        }
        out_.parts.push_back(std::move(part));
    }

    std::vector<Vec4> rows(const Json& attributes, const std::string& name,
                           std::size_t count) const {
        if (!attributes.contains(name)) {
            return {};
        }
        std::vector<Vec4> out = file_.vectors(attributes[name].get<std::size_t>());
        if (out.size() != count) {
            fail("a mesh has lists of different lengths");
        }
        return out;
    }

    AssetMesh readMesh(const Json& primitive, const std::vector<float>& shapes,
                       const std::vector<Matrix>& bones) {
        const Json& attributes = primitive.at("attributes");
        AssetMesh out;
        out.material = materialOf(primitive);
        const AssetMaterial& material = out_.materials[out.material];
        const bool hasLayers = material.layers.has_value();
        const bool keepsNumbers = hasLayers || material.palette.has_value();
        const auto positions = file_.vectors(attributes.at("POSITION").get<std::size_t>());
        const std::size_t count = positions.size();
        const auto normals = rows(attributes, "NORMAL", count);
        const auto colors = rows(attributes, "COLOR_0", count);
        const bool hasSecond = hasLayers || material.dirt.has_value();
        const auto weights = hasSecond ? rows(attributes, "COLOR_1", count) : std::vector<Vec4>{};
        if (!hasSecond && attributes.contains("COLOR_1")) {
            lose("all colors of corners but the first set");
        }
        out.hasNormals = !normals.empty();
        out.hasColors = {!colors.empty(), !weights.empty()};
        out.vertices.resize(count);
        for (std::size_t index = 0; index < count; ++index) {
            Vertex& vertex = out.vertices[index];
            vertex.position = toVec3(positions[index]);
            vertex.normal = out.hasNormals ? toVec3(normals[index]) : Vec3{};
            const Vec4 color = out.hasColors[0] ? colors[index] : Vec4{1, 1, 1, 1};
            vertex.colors.fill(keepsNumbers ? bytesOf(color)
                                            : Color{toSrgb(color[0]), toSrgb(color[1]),
                                                    toSrgb(color[2]), toByte(color[3])});
            if (out.hasColors[1]) {
                vertex.colors[1] = bytesOf(weights[index]);
            }
        }
        readUvs(out, attributes);
        addShapeKeys(file_, out.vertices, primitive, shapes);
        if (!bones.empty()) {
            pose(out.vertices, readInfluences(file_, attributes, count), bones);
        }
        for (const std::size_t corner : cornersOf(file_, primitive, count)) {
            out.triangles.push_back(static_cast<std::uint32_t>(corner));
        }
        return out;
    }

    void readUvs(AssetMesh& mesh, const Json& attributes) const {
        const UvPlace& place = uvs_[mesh.material];
        for (std::size_t set = 0; set < kUvSets; ++set) {
            const std::string name = set == 0 ? place.name : std::format("TEXCOORD_{}", set);
            const auto uvs = rows(attributes, name, mesh.vertices.size());
            for (std::size_t index = 0; index < uvs.size(); ++index) {
                mesh.vertices[index].uvs[set] =
                    set == 0 ? place.moved(uvs[index]) : Vec2{uvs[index][0], uvs[index][1]};
            }
            if (!uvs.empty()) {
                mesh.uvSets = set + 1;
            }
        }
    }

    static void pose(std::vector<Vertex>& vertices, const std::vector<Influence>& influences,
                     const std::vector<Matrix>& bones) {
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            const auto& [joints, amounts] = influences[index];
            Vec3 position;
            Vec3 normal;
            for (std::size_t slot = 0; slot < joints.size(); ++slot) {
                if (amounts[slot] == 0) {
                    continue;
                }
                if (joints[slot] >= bones.size()) {
                    fail("a mesh uses bone {} of {}", joints[slot], bones.size());
                }
                const Matrix& bone = bones[joints[slot]];
                position = position + bone.point(vertices[index].position) * amounts[slot];
                normal = normal + normalized(bone.normal(vertices[index].normal)) * amounts[slot];
            }
            vertices[index].position = position;
            vertices[index].normal = normalized(normal);
        }
    }

    const GltfFile& file_;
    std::vector<std::string>& lost_;
    ModelAsset out_;
    std::map<std::size_t, Matrix> places_;
    std::map<std::size_t, std::size_t> pictures_;
    std::vector<UvPlace> uvs_;
    std::optional<std::size_t> blank_;
};

}  // namespace

ModelAsset readGltf(const std::filesystem::path& file, std::vector<std::string>& lost) {
    try {
        const GltfFile gltf(file);
        return AssetReader(gltf, lost).read();
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not a usable glTF file: {}", file.string(), error.what());
    } catch (const Error& error) {
        fail("{}: {}", file.filename().string(), error.what());
    }
}

ModelAsset readGltf(Bytes data, const std::string& name, std::vector<std::string>& lost) {
    try {
        const GltfFile gltf(std::move(data), name);
        return AssetReader(gltf, lost).read();
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not a usable glTF scene: {}", name, error.what());
    } catch (const Error& error) {
        fail("{}: {}", name, error.what());
    }
}

}  // namespace stagekit
