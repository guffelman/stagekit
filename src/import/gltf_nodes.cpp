#include "import/gltf_nodes.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

#include "utility/numbers.hpp"
#include "utility/text.hpp"

namespace stagekit::importer {
namespace {

constexpr std::size_t kMaxDepth = 256;
constexpr std::string_view kFarSuffix = "_lod";
constexpr float kGimbalLock = 0.9999F;
constexpr float kHalfBright = 600;

float degrees(float radians) { return radians * 180 / std::numbers::pi_v<float>; }

Vec3 eulerAngles(const Matrix& matrix) {
    const Vec3 x = normalized(matrix.column(0));
    const Vec3 y = normalized(matrix.column(1));
    const Vec3 z = normalized(matrix.column(2));
    const float pitch = std::asin(std::clamp(-z.y, -1.0F, 1.0F));
    if (std::abs(z.y) > kGimbalLock) {
        return {degrees(pitch), degrees(std::atan2(-x.z, x.x)), 0};
    }
    return {degrees(pitch), degrees(std::atan2(z.x, z.z)), degrees(std::atan2(x.y, y.y))};
}

template <typename T>
T parseNumber(std::string_view text, int base, std::string_view name) {
    T value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (error != std::errc{} || end != text.data() + text.size()) {
        fail("{}: '{}' is not a usable number", name, text);
    }
    return value;
}

std::uint32_t readParams(const Json& extras, const std::string& name) {
    const auto found = extras.find("params");
    if (found == extras.end()) {
        return 0xFFFFFFFF;
    }
    if (found->is_string()) {
        const auto text = found->get<std::string>();
        if (text.starts_with("0x") || text.starts_with("0X")) {
            return parseNumber<std::uint32_t>(text.substr(2), 16, name);
        }
        return parseNumber<std::uint32_t>(text, 10, name);
    }
    if (!found->is_number()) {
        fail("{}: params must be a number", name);
    }
    const auto value = found->get<double>();
    if (value != std::floor(value) || value < std::numeric_limits<std::int32_t>::min() ||
        value > std::numeric_limits<std::uint32_t>::max()) {
        fail("{}: params must be a whole number of 32 bits", name);
    }
    return static_cast<std::uint32_t>(static_cast<std::int64_t>(value));
}

class NodeReader {
public:
    NodeReader(const GltfFile& file, Lighting lighting) : file_(file), meshes_(file, lighting) {}

    Scene read() {
        const Json& root = file_.root();
        const Matrix units({kUnitsPerMeter, 0, 0}, {0, kUnitsPerMeter, 0}, {0, 0, kUnitsPerMeter},
                           {});
        if (root.contains("scenes")) {
            const Json& scene = file_.item("scenes", root.value("scene", std::size_t{0}));
            for (const Json& node : list(scene, "nodes")) {
                visit(node.get<std::size_t>(), units);
            }
        }
        return std::move(out_);
    }

private:
    void visit(std::size_t index, const Matrix& parent) {
        if (!visiting_.insert(index).second) {
            fail("the scene has an object that is its own parent");
        }
        if (visiting_.size() > kMaxDepth) {
            fail("the scene has more than {} objects inside each other", kMaxDepth);
        }
        const Json& node = file_.item("nodes", index);
        const Matrix matrix = parent * localMatrix(node);
        const std::string name = node.value("name", std::format("object{}", index));
        const Json extras = node.value("extras", Json::object());
        if (node.contains("mesh")) {
            addObject(node["mesh"].get<std::size_t>(), name, extras, matrix);
        } else if (name.find(':') != std::string::npos) {
            addMarker(stripCopySuffix(name), extras, matrix);
        }
        const Json extensions = node.value("extensions", Json::object());
        if (const auto light = extensions.find("KHR_lights_punctual"); light != extensions.end()) {
            addLamp(light->at("light").get<std::size_t>(), extras, matrix);
        }
        for (const Json& child : list(node, "children")) {
            visit(child.get<std::size_t>(), matrix);
        }
        visiting_.erase(index);
    }

    void addObject(std::size_t mesh, const std::string& name, const Json& extras,
                   const Matrix& matrix) {
        if (farLevelOf(name) > 0) {
            return;
        }
        SceneObject object;
        object.name = name;
        object.matrix = matrix;
        object.drawn = isEnabled(extras, "draw");
        object.solid = isEnabled(extras, "solid");
        const double slot = extras.value("model", 0.0);
        if (slot < 0 || slot >= kModelSlots) {
            fail("{}: model must be 0 to {}", name, kModelSlots - 1);
        }
        object.slot = static_cast<unsigned>(slot);
        MeshParts parts = meshes_.read(mesh);
        object.model = std::move(parts.model);
        object.surfaces = std::move(parts.surfaces);
        if (!object.model.meshes.empty()) {
            out_.objects.push_back(std::move(object));
        }
    }

    void addMarker(const std::string& name, const Json& extras, const Matrix& matrix) {
        const std::size_t colon = name.find(':');
        const std::string kind = name.substr(0, colon);
        const std::string value = name.substr(colon + 1);
        const Vec3 position = matrix.column(3);
        const Vec3 angles = eulerAngles(matrix);
        if (kind == "spawn") {
            const auto id = parseNumber<unsigned>(value, 10, name);
            if (id > kMaxSpawn) {
                fail("{}: spawn number must be 0 to {}", name, kMaxSpawn);
            }
            out_.spawns.push_back({id, position, angles.y});
        } else if (kind == "actor") {
            out_.actors.push_back({value, position, readParams(extras, name), angles});
        } else {
            fail("{}: name markers spawn:<number> or actor:<name>", name);
        }
    }

    void addLamp(std::size_t index, const Json& extras, const Matrix& matrix) {
        const Json& light =
            file_.root().at("extensions").at("KHR_lights_punctual").at("lights").at(index);
        const auto kind = light.at("type").get<std::string>();
        if (kind == "directional") {
            return;
        }
        Lamp lamp;
        lamp.flame = extras.value("flame", 0.0F);
        lamp.position = matrix.column(3);
        lamp.direction = normalized(matrix.direction({0, 0, -1}));
        std::ranges::transform(light.value("color", std::array<float, 3>{1, 1, 1}),
                               lamp.color.begin(), toSrgb);
        lamp.reach = std::sqrt(light.value("intensity", 1.0F) / kHalfBright) * kUnitsPerMeter;
        if (kind == "spot") {
            const float half = light.value("spot", Json::object())
                                   .value("outerConeAngle", std::numbers::pi_v<float> / 4);
            lamp.cone = std::min(degrees(half), kWidestCone);
        }
        out_.lamps.push_back(lamp);
    }

    const GltfFile& file_;
    GltfMeshes meshes_;
    std::set<std::size_t> visiting_;
    Scene out_;
};

}  // namespace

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

Scene readNodes(const GltfFile& file, Lighting lighting) {
    return NodeReader(file, lighting).read();
}

}  // namespace stagekit::importer
