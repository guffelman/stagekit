#include "stagekit/import/gltf_meshes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

#include "formats/gltf.hpp"
#include "formats/reflections.hpp"
#include "stagekit/formats/material_effect.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/import/painted_detail.hpp"
#include "stagekit/utility/lists.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit::importer {
namespace {

constexpr std::size_t kNoMaterial = static_cast<std::size_t>(-1);
constexpr int kBlankSize = 8;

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

bool shareUvs(const Json& one, const Json& other) {
    return one.value("texCoord", 0) == other.value("texCoord", 0) &&
           one.value("extensions", Json::object()) == other.value("extensions", Json::object());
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

std::vector<std::size_t> triangles(std::vector<std::size_t> in, int mode) {
    if (mode == gltf::kTriangles) {
        in.resize(in.size() / 3 * 3);
        return in;
    }
    if (mode != gltf::kTriangleStrip && mode != gltf::kTriangleFan) {
        fail("a mesh is made of points or lines, only faces can be used");
    }
    std::vector<std::size_t> out;
    for (std::size_t at = 0; at + 2 < in.size(); ++at) {
        if (mode == gltf::kTriangleFan) {
            out.insert(out.end(), {in[0], in[at + 1], in[at + 2]});
        } else {
            out.insert(out.end(), {in[at + at % 2], in[at + 1 - at % 2], in[at + 2]});
        }
    }
    return out;
}

}  // namespace

const Json& GltfMeshes::textureOf(const Json& reference) const {
    const Json& texture = file_.item("textures", reference.at("index").get<std::size_t>());
    if (!texture.contains("source")) {
        fail("a material uses an image format that is not PNG or JPEG");
    }
    return texture;
}

SurfaceDetail GltfMeshes::readDetail(const Json& material, const Json& reference) const {
    const Json base = material.value("pbrMetallicRoughness", Json::object());
    const auto picture = [&](const Json& owner, const char* name) -> std::optional<Image> {
        const auto found = owner.find(name);
        if (found == owner.end() || !shareUvs(*found, reference)) {
            return std::nullopt;
        }
        return file_.image(textureOf(*found)["source"].get<std::size_t>());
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
    const std::string name =
        file_.item("images", source).value("name", std::format("image{}", source));
    TextureRef out;
    out.picture = source;
    out.texture = encodeTexture(name, image, sampling);
    int uvSet = reference.value("texCoord", 0);
    const Json extensions = reference.value("extensions", Json::object());
    if (const auto found = extensions.find("KHR_texture_transform"); found != extensions.end()) {
        const auto offset = found->value("offset", std::array<float, 2>{0, 0});
        const auto scale = found->value("scale", std::array<float, 2>{1, 1});
        out.offset = {offset[0], offset[1]};
        out.scale = {scale[0], scale[1]};
        out.rotation = found->value("rotation", 0.0F);
        uvSet = found->value("texCoord", uvSet);
    }
    out.uvs = std::format("TEXCOORD_{}", uvSet);
    return out;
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
            out.texture.uvs = "TEXCOORD_0";
            addStrands(out.material, layer);
        }
        return out;
    }
    std::optional<Image> color;
    if (!isPlain) {
        color = file_.image(textureOf(picture)["source"].get<std::size_t>());
    }
    if (const SurfaceDetail detail = readDetail(entry, picture); !paint.glows && !detail.empty()) {
        color = paintDetail(color, detail);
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
    } else if (out.shine) {
        addReflections(out.material);
    }
    return out;
}

const GltfMeshes::MeshMaterial& GltfMeshes::material(const Json& primitive) {
    const std::size_t index = primitive.value("material", kNoMaterial);
    if (const auto found = materials_.find(index); found != materials_.end()) {
        return found->second;
    }
    return materials_.emplace(index, readMaterial(index)).first->second;
}

void GltfMeshes::addShapeKeys(std::vector<Vertex>& vertices, const Json& primitive,
                              const std::vector<float>& amounts) const {
    const Json& targets = list(primitive, "targets");
    for (std::size_t key = 0; key < std::min(amounts.size(), targets.size()); ++key) {
        if (amounts[key] == 0) {
            continue;
        }
        const auto add = [&](const char* name, Vec3 Vertex::* field) {
            if (!targets[key].contains(name)) {
                return;
            }
            const auto moves = file_.vectors(targets[key][name].get<std::size_t>());
            if (moves.size() != vertices.size()) {
                fail("a shape key has another number of points than its mesh");
            }
            for (std::size_t index = 0; index < moves.size(); ++index) {
                vertices[index].*field =
                    vertices[index].*field + toVec3(moves[index]) * amounts[key];
            }
        };
        add("POSITION", &Vertex::position);
        add("NORMAL", &Vertex::normal);
    }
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
    const std::vector<Vec4> uvs = rows(material.texture.uvs);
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
            vertex.uvs.fill(roundedUv(transformUv(uvs[index], material.texture)));
        }
    }
    for (std::size_t set = 1; set < kUvSets; ++set) {
        const std::vector<Vec4> more = rows(std::format("TEXCOORD_{}", set));
        for (std::size_t index = 0; index < std::min(more.size(), out.size()); ++index) {
            out[index].uvs[set] = {more[index][0], more[index][1]};
        }
    }
    return out;
}

Vec2 GltfMeshes::transformUv(const Vec4& uv, const TextureRef& texture) {
    const float sine = std::sin(texture.rotation);
    const float cosine = std::cos(texture.rotation);
    const float u = uv[0] * texture.scale.u;
    const float v = uv[1] * texture.scale.v;
    return {cosine * u + sine * v + texture.offset.u, cosine * v - sine * u + texture.offset.v};
}

std::vector<std::size_t> GltfMeshes::cornersOf(const Json& primitive, std::size_t count) const {
    std::vector<std::size_t> order;
    if (primitive.contains("indices")) {
        order = file_.indices(primitive["indices"].get<std::size_t>());
    } else {
        order.resize(count);
        std::iota(order.begin(), order.end(), std::size_t{0});
    }
    order = triangles(std::move(order), primitive.value("mode", gltf::kTriangles));
    for (std::size_t at = 0; at < order.size(); at += 3) {
        std::swap(order[at + 1], order[at + 2]);
    }
    for (const std::size_t vertex : order) {
        if (vertex >= count) {
            fail("a mesh uses vertex {} of {}", vertex, count);
        }
    }
    return order;
}

std::vector<Influence> GltfMeshes::readInfluences(const Json& attributes, std::size_t count) const {
    std::vector<Influence> out(count);
    if (!attributes.contains("JOINTS_0") || !attributes.contains("WEIGHTS_0")) {
        return out;
    }
    const auto joints = file_.vectors(attributes["JOINTS_0"].get<std::size_t>());
    const auto amounts = file_.vectors(attributes["WEIGHTS_0"].get<std::size_t>());
    if (joints.size() != count || amounts.size() != count) {
        fail("a mesh has lists of different lengths");
    }
    for (std::size_t index = 0; index < count; ++index) {
        const float total = std::reduce(amounts[index].begin(), amounts[index].end());
        if (total <= 0) {
            continue;
        }
        for (std::size_t slot = 0; slot < joints[index].size(); ++slot) {
            out[index].joints[slot] = static_cast<std::uint16_t>(joints[index][slot]);
            out[index].amounts[slot] = amounts[index][slot] / total;
        }
    }
    return out;
}

MeshParts GltfMeshes::read(std::size_t mesh) {
    MeshParts out;
    const Json& entry = file_.item("meshes", mesh);
    const auto shapes = entry.value("weights", std::vector<float>{});
    for (const Json& primitive : entry.at("primitives")) {
        const MeshMaterial& source = material(primitive);
        out.model.materials.push_back(source.material);
        out.model.materials.back().textures[0] = out.model.textures.size();
        out.model.textures.push_back(source.texture.texture);
        if (source.shine) {
            auto& slots = out.model.materials.back().textures;
            slots[kShineSlot] = findOrAdd(out.model.textures, *source.shine);
            slots[kSurroundingsSlot] = findOrAdd(out.model.textures, surroundings());
        }
        out.pictures.push_back(source.texture.picture);
        out.surfaces.push_back(source.surface);
        const Json& attributes = primitive.at("attributes");
        std::vector<Vertex> vertices = readVertices(attributes, source);
        addShapeKeys(vertices, primitive, shapes);
        const std::vector<std::size_t> corners = cornersOf(primitive, vertices.size());
        if (corners.empty()) {
            continue;
        }
        const std::vector<Influence> influences = readInfluences(attributes, vertices.size());
        Mesh part;
        part.material = out.model.materials.size() - 1;
        part.hasNormals = true;
        part.hasColors[0] = true;
        part.hasUvs[0] = true;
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
