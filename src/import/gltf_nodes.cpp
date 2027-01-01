#include "stagekit/import/gltf_nodes.hpp"

#include <sstream>

#include "stagekit/utility/text.hpp"

namespace stagekit::importer {
namespace {

constexpr std::string_view kFarSuffix = "_lod";
constexpr std::string_view kSolidSuffix = "_solid";

}  // namespace

std::vector<std::string> readNotes(const GltfFile& file) {
    std::vector<std::string> out;
    for (const Json& scene : list(file.root(), "scenes")) {
        std::istringstream lines(scene.value("extras", Json::object()).value("notes", ""));
        for (std::string line; std::getline(lines, line);) {
            out.push_back(line);
        }
    }
    return out;
}

Matrix localMatrix(const Json& node) {
    if (node.contains("matrix")) {
        const auto in = node["matrix"].get<std::array<float, 16>>();
        return Matrix({in[0], in[1], in[2]}, {in[4], in[5], in[6]}, {in[8], in[9], in[10]},
                      {in[12], in[13], in[14]});
    }
    const auto origin = node.value("translation", std::array<float, 3>{0, 0, 0});
    const auto scale = node.value("scale", std::array<float, 3>{1, 1, 1});
    const auto [x, y, z, w] = node.value("rotation", std::array<float, 4>{0, 0, 0, 1});
    return Matrix(
        Vec3{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)} * scale[0],
        Vec3{2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)} * scale[1],
        Vec3{2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)} * scale[2],
        {origin[0], origin[1], origin[2]});
}

std::string stripCopySuffix(std::string name) {
    if (name.size() > 4 && name[name.size() - 4] == '.' &&
        name.find_first_not_of("0123456789", name.size() - 3) == std::string::npos) {
        name.resize(name.size() - 4);
    }
    return name;
}

std::uint8_t farLevelOf(const std::string& object) {
    const std::string name = lower(stripCopySuffix(object));
    const std::size_t at = name.rfind(kFarSuffix);
    if (at == std::string::npos || at + kFarSuffix.size() + 1 != name.size()) {
        return 0;
    }
    const char level = name.back();
    return level >= '0' && level <= '9' ? static_cast<std::uint8_t>(level - '0') : 0;
}

bool isSolidName(const std::string& object) {
    return lower(stripCopySuffix(object)).ends_with(kSolidSuffix);
}

}  // namespace stagekit::importer
