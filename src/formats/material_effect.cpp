#include "stagekit/formats/material_effect.hpp"

#include <algorithm>
#include <cctype>
#include <format>

#include "stagekit/formats/material_fields.hpp"
#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/project_paths.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kCopyDigits = 3;

std::string_view withoutCopyNumber(std::string_view name) {
    const std::size_t dot = name.rfind('.');
    const bool isCopy = dot != std::string_view::npos && name.size() == dot + 1 + kCopyDigits &&
                        std::ranges::all_of(name.substr(dot + 1),
                                            [](unsigned char c) { return std::isdigit(c) != 0; });
    return isCopy ? name.substr(0, dot) : name;
}

Color markOf(std::string_view effect) {
    const std::uint64_t hash = xxHash64(Bytes(effect.begin(), effect.end()));
    return {static_cast<std::uint8_t>(hash), static_cast<std::uint8_t>(hash >> 8U),
            static_cast<std::uint8_t>(hash >> 16U), static_cast<std::uint8_t>(hash >> 24U)};
}

}  // namespace

std::string effectName(std::string_view material) {
    return plainName(withoutCopyNumber(material), "material");
}

std::string onlyMaterial(std::string_view effect, std::string_view shader) {
    const auto [red, green, blue, alpha] = markOf(effect);
    return std::format(
        "{{\nfloat amount = u_fsMatColor[1].r;\n"
        "if (dot(abs(input.color1 * 255.0 - float4({}.0, {}.0, {}.0, {}.0)), "
        "float4(1.0, 1.0, 1.0, 1.0)) < 0.5) {{\n{}\n}}\n}}\n",
        red, green, blue, alpha, shader);
}

bool takesEffect(const Material& material) { return material.byte(field::kColorChanNum, 0) < 2; }

void addEffectMark(Model& model, std::size_t material) {
    Material& marked = model.materials.at(material);
    if (!takesEffect(marked)) {
        return;
    }
    const Bytes fromVertices = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    marked.values[field::kColorChan + 4] = fromVertices;
    marked.values[field::kColorChan + 6] = fromVertices;
    marked.values[field::kMatColor + 2] = Bytes(4, 0);
    const Color mark = markOf(effectName(marked.name));
    for (Mesh& mesh : model.meshes) {
        if (mesh.material == material) {
            mesh.hasColors[1] = true;
            for (Vertex& vertex : mesh.vertices) {
                vertex.colors[1] = mark;
            }
        }
    }
}

std::string shownEffect(const Model& model, const Mesh& mesh) {
    if (!mesh.hasColors[1] || mesh.vertices.empty()) {
        return {};
    }
    const std::string effect = effectName(model.materials.at(mesh.material).name);
    return mesh.vertices.front().colors[1] == markOf(effect) ? effect : std::string();
}

}  // namespace stagekit
