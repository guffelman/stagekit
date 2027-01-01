#include "stagekit/import/gltf_meshes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <numeric>

#include "formats/gltf.hpp"
#include "formats/reflections.hpp"
#include "stagekit/formats/material_effect.hpp"
#include "stagekit/formats/picture_moves.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/import/painted_detail.hpp"
#include "stagekit/utility/lists.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit::importer {
namespace {

constexpr std::uint8_t kGlowUvs = 1;
constexpr std::size_t kNoMaterial = static_cast<std::size_t>(-1);
constexpr int kBlankSize = 8;
constexpr float kHalfTurn = 32768;
constexpr const char* kColor = "color";
constexpr const char* kLight = "light";
constexpr const char* kStrength = "KHR_materials_emissive_strength";

Wrap toWrap(int code) {
    switch (code) {
        case gltf::kClampToEdge: return Wrap::Clamp;
        case gltf::kMirroredRepeat: return Wrap::Mirror;
        default: return Wrap::Repeat;
    }
}

AlphaMode toAlphaMode(const std::string& mode) {
    if (mode == "BLEND") {
        return AlphaMode::Blend;
    }
    return mode == "MASK" ? AlphaMode::Mask : AlphaMode::Opaque;
}

Texture whiteTexture() {
    return encodeTexture("blank", Image(kBlankSize, kBlankSize, {255, 255, 255, 255}), {});
}

Color vertexColor(const Vec4& color, const Vec4& factor) {
    Color out{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        out[channel] = toSrgb(color[channel] * factor[channel]);
    }
    out[3] = toByte(color[3] * factor[3]);
    return out;
}

struct Paint {
    Vec4 color{1, 1, 1, 1};
    Json picture;
    bool glows = false;
    bool isLight = false;
    std::array<float, 3> light{};
    Json lightPicture;
};

const Json& member(const Json& owner, const char* name) {
    static const Json kNothing;
    const auto found = owner.find(name);
    return found == owner.end() ? kNothing : *found;
}

Json detailPicture(const Json& material) {
    const Json base = material.value("pbrMetallicRoughness", Json::object());
    for (const Json& found :
         {material.value("normalTexture", Json()), material.value("occlusionTexture", Json()),
          base.value("metallicRoughnessTexture", Json())}) {
        if (!found.is_null()) {
            return found;
        }
    }
    return {};
}

Paint paintOf(const Json& material) {
    const Json base = material.value("pbrMetallicRoughness", Json::object());
    const Json light = material.value("emissiveTexture", Json());
    const std::array<float, 3> none{};
    const auto shine = material.value("emissiveFactor", none);
    Paint out;
    out.color = base.value("baseColorFactor", out.color);
    out.picture = base.value("baseColorTexture", Json());
    if (material.value("extensions", Json::object()).contains("KHR_materials_unlit")) {
        out.glows = true;
        return out;
    }
    const bool isDark = out.color[0] + out.color[1] + out.color[2] == 0;
    const bool isPlain = isDark || (out.picture.is_null() && light.is_null());
    const bool isSame =
        !light.is_null() && !out.picture.is_null() && light.at("index") == out.picture.at("index");
    out.glows = shine != none && (isPlain || isSame);
    if (out.glows) {
        for (std::size_t channel = 0; channel < shine.size(); ++channel) {
            out.color[channel] += shine[channel];
        }
        out.picture = light;
        out.isLight = true;
        return out;
    }
    const Json& strength =
        member(member(member(material, "extensions"), kStrength), "emissiveStrength");
    for (std::size_t channel = 0; channel < shine.size(); ++channel) {
        out.light[channel] = shine[channel] * (strength.is_null() ? 1 : strength.get<float>());
    }
    out.lightPicture = light;
    return out;
}

std::vector<TextureTransform> movesOf(const Json& material, const char* picture) {
    constexpr std::size_t kNumbers = 5;
    const auto rows = member(member(member(material, "extras"), "moves"), picture);
    const auto numbers = rows.is_null() ? std::vector<float>{} : rows.get<std::vector<float>>();
    std::vector<TextureTransform> out;
    for (std::size_t at = 0; at + kNumbers <= numbers.size(); at += kNumbers) {
        const float* const row = &numbers[at];
        const Vec2 scale{row[3], row[4]};
        const float a = scale.u * std::cos(row[2]);
        const float b = -scale.u * std::sin(row[2]);
        const float c = -scale.v * std::sin(row[2]);
        const float d = scale.v * std::cos(row[2]);
        out.push_back({scale,
                       -row[2] * kHalfTurn / std::numbers::pi_v<float>,
                       {row[0] + b + (a - b - 1) * kPictureCenter,
                        1 - row[1] - d + (c + d - 1) * kPictureCenter}});
    }
    return out;
}

constexpr float kNormalSteps = 128;
constexpr float kUvSteps = 8192;

float rounded(float value, float steps) { return std::round(value * steps) / steps; }

Vec3 roundedNormal(const Vec3& normal) {
    return normalized(Vec3{rounded(normal.x, kNormalSteps), rounded(normal.y, kNormalSteps),
                           rounded(normal.z, kNormalSteps)});
}

Vec2 roundedUv(const Vec2& uv) { return {rounded(uv.u, kUvSteps), rounded(uv.v, kUvSteps)}; }

TextureFormat formatFor(AlphaMode mode, bool glows) {
    if (mode != AlphaMode::Blend) {
        return TextureFormat::CMPR;
    }
    return glows ? TextureFormat::RGBA8 : TextureFormat::RGB5A3;
}

void addFlatNormals(std::vector<Vertex>& corners) {
    for (std::size_t at = 0; at + 2 < corners.size(); at += 3) {
        const Vec3& a = corners[at].position;
        const Vec3 normal =
            normalized(cross(corners[at + 2].position - a, corners[at + 1].position - a));
        for (std::size_t corner = 0; corner < 3; ++corner) {
            corners[at + corner].normal = normal;
        }
    }
}

}  // namespace

std::filesystem::path textureListFile(const std::filesystem::path& model) {
    return std::filesystem::path(model).replace_extension(".tex.json");
}

const Json& GltfMeshes::textureOf(const Json& reference) const {
    const Json& texture = file_.item("textures", reference.at("index").get<std::size_t>());
    if (!texture.contains("source")) {
        fail("a material uses an image format that is not PNG or JPEG");
    }
    return texture;
}

std::string GltfMeshes::imageName(std::size_t source) const {
    return file_.item("images", source).value("name", std::format("image{}", source));
}

Image GltfMeshes::paintedImage(const Json& reference) const {
    const auto source = textureOf(reference)["source"].get<std::size_t>();
    if (const std::string name = imageName(source); list_.donors.contains(name)) {
        fail(
            "{} gives {} a texture of the game, which cannot show the model's normal, occlusion "
            "or roughness map. Remove the map or the donor",
            list_.file, name);
    }
    return file_.image(source);
}

SurfaceDetail GltfMeshes::readDetail(const Json& material, const Json& reference) const {
    const Json base = material.value("pbrMetallicRoughness", Json::object());
    const auto picture = [&](const Json& owner, const char* name) -> std::optional<Image> {
        const auto found = owner.find(name);
        if (found == owner.end() || !shareUvs(*found, reference)) {
            return std::nullopt;
        }
        return paintedImage(*found);
    };
    return {.normals = picture(material, "normalTexture"),
            .crevices = picture(material, "occlusionTexture"),
            .gloss = picture(base, "metallicRoughnessTexture"),
            .bumps = material.value("normalTexture", Json::object()).value("scale", 1.0F),
            .depth = material.value("occlusionTexture", Json::object()).value("strength", 1.0F),
            .roughness = base.value("roughnessFactor", 1.0F),
            .metal = base.value("metallicFactor", 1.0F)};
}

std::optional<Texture> GltfMeshes::readShine(const Json& material, const Json& reference) const {
    const Json& found = member(member(material, "extensions"), "KHR_materials_specular");
    const Json& picture = member(found, "specularColorTexture");
    if (picture.is_null() || !shareUvs(picture, reference)) {
        return std::nullopt;
    }
    const auto source = textureOf(picture)["source"].get<std::size_t>();
    return readTextureRef(picture, file_.image(source), TextureFormat::CMPR).texture;
}

GltfMeshes::TextureRef GltfMeshes::readTextureRef(const Json& reference, const Image& image,
                                                  TextureFormat format) const {
    const Json& texture = textureOf(reference);
    Sampling sampling;
    sampling.format = format;
    if (texture.contains("sampler")) {
        const Json& sampler = file_.item("samplers", texture["sampler"].get<std::size_t>());
        sampling.wrapS = toWrap(sampler.value("wrapS", gltf::kRepeat));
        sampling.wrapT = toWrap(sampler.value("wrapT", gltf::kRepeat));
    }
    const auto source = texture["source"].get<std::size_t>();
    const std::string name = imageName(source);
    TextureRef out;
    out.picture = source;
    out.texture = encodeTexture(name, image, sampling);
    if (const auto found = list_.donors.find(name); found != list_.donors.end()) {
        out.texture.donor = found->second;
    }
    out.uvs = uvPlaceOf(reference);
    return out;
}

void GltfMeshes::addLight(const Json& entry, const Json& picture, MeshMaterial& out) const {
    const Paint paint = paintOf(entry);
    if (paint.light == std::array<float, 3>{}) {
        return;
    }
    const Json& shown = paint.lightPicture;
    if (shown.is_null()) {
        addGlow(out.material, paint.light);
        return;
    }
    const Image image = file_.image(textureOf(shown)["source"].get<std::size_t>());
    out.glow = readTextureRef(shown, image, TextureFormat::CMPR);
    out.glowSlot = out.shine ? kSurroundingsSlot + 1 : kShineSlot;
    const std::vector<TextureTransform> moves = movesOf(entry, kLight);
    if (!picture.is_null() && shareUvs(shown, picture) && moves == movesOf(entry, kColor)) {
        addGlow(out.material, paint.light, GlowPicture{out.glowSlot, 0});
        return;
    }
    const std::uint8_t coordinate = addCoordinate(out.material, kGlowUvs);
    addGlow(out.material, paint.light, GlowPicture{out.glowSlot, coordinate});
    if (!moves.empty()) {
        addMove(out.material, coordinate, moves);
    }
}

GltfMeshes::MeshMaterial GltfMeshes::readMaterial(std::size_t index) const {
    MeshMaterial out;
    MaterialStyle style;
    style.lighting = lighting_;
    if (index == kNoMaterial) {
        out.material = plainMaterial("blank", style);
        out.texture.texture = whiteTexture();
        return out;
    }
    const Json& entry = file_.item("materials", index);
    style.alphaMode = toAlphaMode(entry.value("alphaMode", "OPAQUE"));
    style.doubleSided = entry.value("doubleSided", false);
    const Paint paint = paintOf(entry);
    if (paint.glows) {
        style.lighting = Lighting::Plain;
    }
    out.color = paint.color;
    out.material = plainMaterial(entry.value("name", std::format("material{}", index)), style);
    const Json extras = entry.value("extras", Json::object());
    out.surface = {extras.value("surface", "default"), extras.value("steps", "")};
    const bool isPlain = paint.picture.is_null();
    const Json picture = isPlain && !paint.glows ? detailPicture(entry) : paint.picture;
    const bool isShaded = extras.contains("strands");
    const StrandLayer layer = extras.value("edge", false) ? StrandLayer::Edge : StrandLayer::Core;
    if (picture.is_null()) {
        out.texture.texture = whiteTexture();
        if (isShaded) {
            out.texture.uvs = {};
            addStrands(out.material, layer);
        } else {
            addLight(entry, picture, out);
        }
        return out;
    }
    std::optional<Image> color;
    if (!isPlain) {
        color = file_.image(textureOf(picture)["source"].get<std::size_t>());
    }
    if (const SurfaceDetail detail = readDetail(entry, picture); !paint.glows && !detail.empty()) {
        color = paintDetail(isPlain ? color : paintedImage(picture), detail);
    }
    out.texture = readTextureRef(picture, *color, formatFor(style.alphaMode, paint.glows));
    if (isPlain) {
        out.texture.picture.reset();
    }
    if (!paint.glows) {
        out.shine = readShine(entry, picture);
    }
    if (isShaded) {
        addStrands(out.material, layer);
        return out;
    }
    if (out.shine) {
        addReflections(out.material);
    }
    if (auto moves = movesOf(entry, paint.isLight ? kLight : kColor); !moves.empty()) {
        addMove(out.material, 0, std::move(moves));
    }
    addLight(entry, picture, out);
    return out;
}

const GltfMeshes::MeshMaterial& GltfMeshes::material(const Json& primitive) {
    const std::size_t index = primitive.value("material", kNoMaterial);
    if (const auto found = materials_.find(index); found != materials_.end()) {
        return found->second;
    }
    return materials_.emplace(index, readMaterial(index)).first->second;
}

std::vector<Vertex> GltfMeshes::readVertices(const Json& attributes,
                                             const MeshMaterial& material) const {
    const auto rows = [&](const std::string& name) {
        return attributes.contains(name) ? file_.vectors(attributes[name].get<std::size_t>())
                                         : std::vector<Vec4>{};
    };
    const std::vector<Vec4> positions = rows("POSITION");
    const std::vector<Vec4> normals = rows("NORMAL");
    const std::vector<Vec4> colors = rows("COLOR_0");
    const std::vector<Vec4> uvs = rows(material.texture.uvs.name);
    for (const std::vector<Vec4>* list : {&normals, &colors, &uvs}) {
        if (!list->empty() && list->size() != positions.size()) {
            fail("a mesh has lists of different lengths");
        }
    }
    std::vector<Vertex> out(positions.size());
    for (std::size_t index = 0; index < out.size(); ++index) {
        Vertex& vertex = out[index];
        vertex.position = toVec3(positions[index]);
        if (!normals.empty()) {
            vertex.normal = roundedNormal(toVec3(normals[index]));
        }
        vertex.colors.fill(
            vertexColor(colors.empty() ? Vec4{1, 1, 1, 1} : colors[index], material.color));
        if (!uvs.empty()) {
            vertex.uvs.fill(roundedUv(material.texture.uvs.moved(uvs[index])));
        }
    }
    for (std::size_t set = 1; set < kUvSets; ++set) {
        const std::vector<Vec4> more = rows(std::format("TEXCOORD_{}", set));
        for (std::size_t index = 0; index < std::min(more.size(), out.size()); ++index) {
            out[index].uvs[set] = {more[index][0], more[index][1]};
        }
    }
    if (material.glow) {
        const std::vector<Vec4> places = rows(material.glow->uvs.name);
        for (std::size_t index = 0; index < std::min(places.size(), out.size()); ++index) {
            out[index].uvs[kGlowUvs] = roundedUv(material.glow->uvs.moved(places[index]));
        }
    }
    return out;
}

MeshParts GltfMeshes::read(const Json& node) {
    const Json& mesh = file_.item("meshes", node.at("mesh").get<std::size_t>());
    return read(mesh, shapeAmounts(node, mesh));
}

MeshParts GltfMeshes::read(std::size_t mesh) {
    const Json& entry = file_.item("meshes", mesh);
    return read(entry, shapeAmounts(Json::object(), entry));
}

MeshParts GltfMeshes::read(const Json& mesh, const std::vector<float>& shapes) {
    MeshParts out;
    for (const Json& primitive : mesh.at("primitives")) {
        const MeshMaterial& source = material(primitive);
        out.model.materials.push_back(source.material);
        out.model.materials.back().textures[0] = out.model.textures.size();
        out.model.textures.push_back(source.texture.texture);
        if (source.shine) {
            auto& slots = out.model.materials.back().textures;
            slots[kShineSlot] = findOrAdd(out.model.textures, *source.shine);
            slots[kSurroundingsSlot] = findOrAdd(out.model.textures, surroundings());
        }
        if (source.glow) {
            out.model.materials.back().textures[source.glowSlot] =
                findOrAdd(out.model.textures, source.glow->texture);
        }
        out.pictures.push_back(source.texture.picture);
        out.surfaces.push_back(source.surface);
        const Json& attributes = primitive.at("attributes");
        std::vector<Vertex> vertices = readVertices(attributes, source);
        addShapeKeys(file_, vertices, primitive, shapes);
        std::vector<std::size_t> corners = cornersOf(file_, primitive, vertices.size());
        if (corners.empty()) {
            continue;
        }
        for (std::size_t at = 0; at < corners.size(); at += 3) {
            std::swap(corners[at + 1], corners[at + 2]);
        }
        const std::vector<Influence> influences =
            readInfluences(file_, attributes, vertices.size());
        Mesh part;
        part.material = out.model.materials.size() - 1;
        part.hasNormals = true;
        part.hasColors[0] = true;
        part.hasUvs[0] = true;
        part.hasUvs[kGlowUvs] = source.glow.has_value();
        part.hasUvMatrices[1] = source.shine.has_value();
        std::vector<Influence>& moved = out.influences.emplace_back();
        for (const std::size_t corner : corners) {
            part.vertices.push_back(vertices[corner]);
            moved.push_back(influences[corner]);
        }
        if (!attributes.contains("NORMAL")) {
            addFlatNormals(part.vertices);
        }
        out.model.meshes.push_back(std::move(part));
        addEffectMark(out.model, out.model.meshes.back().material);
    }
    return out;
}

}  // namespace stagekit::importer
