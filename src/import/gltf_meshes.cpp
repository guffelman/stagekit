#include "import/gltf_meshes.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "formats/gltf.hpp"
#include "formats/plain_material.hpp"
#include "formats/texture_encoder.hpp"
#include "utility/numbers.hpp"

namespace stagekit::importer {
namespace {

constexpr std::size_t kNoMaterial = static_cast<std::size_t>(-1);
constexpr int kBlankSize = 8;

std::uint8_t toSrgb(float linear) {
    const float value = std::clamp(linear, 0.0F, 1.0F);
    const float srgb =
        value <= 0.0031308F ? value * 12.92F : 1.055F * std::pow(value, 1 / 2.4F) - 0.055F;
    return static_cast<std::uint8_t>(std::lround(srgb * 255));
}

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

GltfMeshes::TextureRef GltfMeshes::readTextureRef(const Json& reference, bool translucent) const {
    const Json& texture = file_.item("textures", reference.at("index").get<std::size_t>());
    if (!texture.contains("source")) {
        fail("a material uses an image format that is not PNG or JPEG");
    }
    Sampling sampling;
    sampling.format = translucent ? TextureFormat::RGB5A3 : TextureFormat::CMPR;
    if (texture.contains("sampler")) {
        const Json& sampler = file_.item("samplers", texture["sampler"].get<std::size_t>());
        sampling.wrapS = toWrap(sampler.value("wrapS", gltf::kRepeat));
        sampling.wrapT = toWrap(sampler.value("wrapT", gltf::kRepeat));
    }
    const auto source = texture["source"].get<std::size_t>();
    const std::string name =
        file_.item("images", source).value("name", std::format("image{}", source));
    TextureRef out;
    out.texture = encodeTexture(name, file_.image(source), sampling);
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
    out.material = plainMaterial(entry.value("name", std::format("material{}", index)), style);
    out.surface = entry.value("extras", Json::object()).value("surface", "default");
    const Json base = entry.value("pbrMetallicRoughness", Json::object());
    out.color = base.value("baseColorFactor", out.color);
    if (base.contains("baseColorTexture")) {
        out.texture = readTextureRef(base["baseColorTexture"], style.alphaMode == AlphaMode::Blend);
    } else {
        out.texture.texture = whiteTexture();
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
            vertex.normal = toVec3(normals[index]);
        }
        vertex.colors.fill(
            vertexColor(colors.empty() ? Vec4{1, 1, 1, 1} : colors[index], material.color));
        if (!uvs.empty()) {
            vertex.uvs[0] = transformUv(uvs[index], material.texture);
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

std::vector<Vertex> GltfMeshes::readTriangles(const Json& primitive,
                                              const MeshMaterial& material) const {
    const Json& attributes = primitive.at("attributes");
    const std::vector<Vertex> vertices = readVertices(attributes, material);
    std::vector<std::size_t> order;
    if (primitive.contains("indices")) {
        order = file_.indices(primitive["indices"].get<std::size_t>());
    } else {
        order.resize(vertices.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
    }
    order = triangles(std::move(order), primitive.value("mode", gltf::kTriangles));
    std::vector<Vertex> out;
    for (std::size_t at = 0; at < order.size(); at += 3) {
        for (const std::size_t corner : {at, at + 2, at + 1}) {
            if (order[corner] >= vertices.size()) {
                fail("a mesh uses vertex {} of {}", order[corner], vertices.size());
            }
            out.push_back(vertices[order[corner]]);
        }
    }
    if (!attributes.contains("NORMAL")) {
        addFlatNormals(out);
    }
    return out;
}

MeshParts GltfMeshes::read(std::size_t mesh) {
    MeshParts out;
    for (const Json& primitive : file_.item("meshes", mesh).at("primitives")) {
        const MeshMaterial& source = material(primitive);
        out.model.materials.push_back(source.material);
        out.model.materials.back().textures[0] = out.model.textures.size();
        out.model.textures.push_back(source.texture.texture);
        out.surfaces.push_back(source.surface);
        Mesh part;
        part.material = out.model.materials.size() - 1;
        part.hasNormals = true;
        part.hasColors[0] = true;
        part.hasUvs[0] = true;
        part.vertices = readTriangles(primitive, source);
        if (!part.vertices.empty()) {
            out.model.meshes.push_back(std::move(part));
        }
    }
    return out;
}

}  // namespace stagekit::importer
