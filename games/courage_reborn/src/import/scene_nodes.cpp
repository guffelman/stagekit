#include "import/scene_nodes.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

#include "stagekit/import/gltf_meshes.hpp"
#include "stagekit/import/gltf_nodes.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit::importer {
namespace {

constexpr std::size_t kMaxDepth = 256;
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
    NodeReader(const GltfFile& file, Lighting lighting, TextureList list)
        : file_(file), meshes_(file, lighting, std::move(list)) {}

    Scene read() {
        const Json& root = file_.root();
        out_.notes = readNotes(file_);
        const Matrix units({kUnitsPerMeter, 0, 0}, {0, kUnitsPerMeter, 0}, {0, 0, kUnitsPerMeter},
                           {});
        if (root.contains("scenes")) {
            const Json& scene = file_.item("scenes", root.value("scene", std::size_t{0}));
            for (const Json& node : list(scene, "nodes")) {
                visit(node.get<std::size_t>(), units, 1);
            }
        }
        return std::move(out_);
    }

private:
    void visit(std::size_t index, const Matrix& parent, std::size_t depth) {
        if (!visited_.insert(index).second) {
            fail("the scene has an object with more than one parent");
        }
        if (depth > kMaxDepth) {
            fail("the scene has more than {} objects inside each other", kMaxDepth);
        }
        const Json& node = file_.item("nodes", index);
        const Matrix matrix = parent * localMatrix(node);
        const std::string name = node.value("name", std::format("object{}", index));
        const Json extras = node.value("extras", Json::object());
        if (node.contains("mesh")) {
            addObject(node, name, extras, matrix);
        } else if (name.find(':') != std::string::npos) {
            addMarker(stripCopySuffix(name), extras, matrix);
        }
        const Json extensions = node.value("extensions", Json::object());
        if (const auto light = extensions.find("KHR_lights_punctual"); light != extensions.end()) {
            addLamp(light->at("light").get<std::size_t>(), extras, matrix);
        }
        for (const Json& child : list(node, "children")) {
            visit(child.get<std::size_t>(), matrix, depth + 1);
        }
    }

    void addObject(const Json& node, const std::string& name, const Json& extras,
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
        MeshParts parts = meshes_.read(node);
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
    std::set<std::size_t> visited_;
    Scene out_;
};

}  // namespace

Scene readNodes(const GltfFile& file, Lighting lighting, TextureList list) {
    return NodeReader(file, lighting, std::move(list)).read();
}

}  // namespace stagekit::importer
