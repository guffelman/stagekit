#include "stagekit/export/character.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>

#include "export/glb_file.hpp"

namespace stagekit {
namespace {

using exporter::GlbFile;
using exporter::Json;
using Target = GlbFile::Target;

constexpr float kMetersPerUnit = 1 / kUnitsPerMeter;
constexpr std::size_t kMaxWeights = 4;

std::array<float, 4> toQuaternion(const std::array<std::int16_t, 3>& angle) {
    std::array<float, 3> s{};
    std::array<float, 3> c{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const float half = static_cast<float>(angle[axis]) * std::numbers::pi_v<float> / 65536;
        s[axis] = std::sin(half);
        c[axis] = std::cos(half);
    }
    return {s[0] * c[1] * c[2] - c[0] * s[1] * s[2], c[0] * s[1] * c[2] + s[0] * c[1] * s[2],
            c[0] * c[1] * s[2] - s[0] * s[1] * c[2], c[0] * c[1] * c[2] + s[0] * s[1] * s[2]};
}

std::array<float, 3> toArray(const Vec3& v) { return {v.x, v.y, v.z}; }

std::array<float, 3> toMeters(const Vec3& position) { return toArray(position * kMetersPerUnit); }

std::array<float, 4> toLinear(const Color& color) {
    std::array<float, 4> out{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const float value = static_cast<float>(color[channel]) / 255;
        out[channel] =
            value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
    }
    out[3] = static_cast<float>(color[3]) / 255;
    return out;
}

// The game winds its faces the other way round from glTF.
std::size_t cornerFor(std::size_t corner) {
    constexpr std::array<std::size_t, 3> kTurned{0, 2, 1};
    return corner / 3 * 3 + kTurned[corner % 3];
}

void append(std::vector<float>& out, std::span<const float> values) {
    out.insert(out.end(), values.begin(), values.end());
}

class CharacterWriter {
public:
    explicit CharacterWriter(const Skeleton& skeleton) : skeleton_(skeleton) {
        std::vector<std::vector<std::size_t>> children(skeleton_.joints.size());
        for (std::size_t index = 0; index < skeleton_.joints.size(); ++index) {
            const Joint& joint = skeleton_.joints[index];
            file_.add("nodes", {{"name", joint.name},
                                {"translation", toMeters(joint.rest.position)},
                                {"rotation", toQuaternion(joint.rest.angle)},
                                {"scale", toArray(joint.rest.scale)}});
            if (joint.parent) {
                children[*joint.parent].push_back(index);
            } else {
                roots_.push_back(index);
            }
        }
        for (std::size_t index = 0; index < children.size(); ++index) {
            if (!children[index].empty()) {
                file_.root()["nodes"][index]["children"] = children[index];
            }
        }
        if (!skeleton_.joints.empty()) {
            addSkin();
        }
    }

    void addModel(const PlacedModel& placed, const std::string& name) {
        const Skeleton& own = placed.model.skeleton;
        std::vector<Matrix> matrices = own.skinMatrices(own.rest());
        if (matrices.empty()) {
            matrices.emplace_back();
        }
        for (Matrix& matrix : matrices) {
            matrix = placed.place * matrix;
        }
        addPart(placed.model, name, matrices);
    }

    void addAttachment(const Attachment& attachment, const std::string& name) {
        const Model& part = attachment.model;
        const std::size_t joint = attachment.joint.value_or(0);
        std::vector<Matrix> matrices = part.skeleton.skinMatrices(part.skeleton.rest());
        if (attachment.joint) {
            const Matrix place = skeleton_.jointMatrices(skeleton_.rest()).at(joint);
            for (Matrix& matrix : matrices) {
                matrix = place * matrix;
            }
        }
        addPart(part, name, matrices, joint);
    }

    void addPart(const Model& part, const std::string& name, std::span<const Matrix> matrices = {},
                 std::optional<std::size_t> joint = {}) {
        const std::vector<std::size_t> materials = addMaterials(part);
        Json primitives = Json::array();
        for (const Mesh& mesh : part.meshes) {
            if (!mesh.vertices.empty()) {
                primitives.push_back(
                    makePrimitive(part, mesh, materials.at(mesh.material), matrices, joint));
            }
        }
        if (primitives.empty()) {
            return;
        }
        const std::size_t mesh = file_.add("meshes", {{"name", name}, {"primitives", primitives}});
        Json node{{"name", name}, {"mesh", mesh}};
        if (!skeleton_.joints.empty()) {
            node["skin"] = 0;
        }
        roots_.push_back(file_.add("nodes", std::move(node)));
    }

    void addClip(const Clip& clip) {
        const std::size_t count =
            static_cast<std::size_t>(std::lround(clip.motion.playback.frames)) + 1;
        std::vector<float> times;
        std::vector<std::array<std::vector<float>, 3>> tracks(skeleton_.joints.size());
        for (std::size_t frame = 0; frame < count; ++frame) {
            times.push_back(static_cast<float>(frame) / kFramesPerSecond);
            const auto pose = clip.motion.pose(skeleton_, static_cast<float>(frame));
            for (std::size_t joint = 0; joint < pose.size(); ++joint) {
                append(tracks[joint][0], toMeters(pose[joint].position));
                append(tracks[joint][1], toQuaternion(pose[joint].angle));
                append(tracks[joint][2], toArray(pose[joint].scale));
            }
        }
        writeClip(clip.name, times, tracks);
    }

    void save(const std::filesystem::path& file) {
        file_.root()["scenes"] = Json::array({{{"nodes", roots_}}});
        file_.root()["scene"] = 0;
        file_.save(file);
    }

private:
    void addSkin() {
        std::vector<float> inverses;
        std::vector<std::size_t> joints;
        for (const Matrix& matrix : skeleton_.jointMatrices(skeleton_.rest())) {
            const Matrix inverse = matrix.inverse();
            for (std::size_t column = 0; column < 3; ++column) {
                append(inverses, toArray(inverse.column(column)));
                inverses.push_back(0);
            }
            append(inverses, toMeters(inverse.column(3)));
            inverses.push_back(1);
            joints.push_back(joints.size());
        }
        file_.add("skins", {{"joints", joints},
                            {"inverseBindMatrices", file_.addFloats(inverses, 16, Target::None)}});
    }

    std::vector<std::size_t> addMaterials(const Model& part) {
        std::vector<std::optional<std::size_t>> textures(part.textures.size());
        for (std::size_t index = 0; index < textures.size(); ++index) {
            if (const Texture& texture = part.textures[index]; !texture.external()) {
                textures[index] =
                    file_.add("textures", {{"source", file_.addImage(Image::decode(texture))}});
            }
        }
        std::vector<std::size_t> out;
        for (const Material& material : part.materials) {
            Json shading{{"metallicFactor", 0}, {"roughnessFactor", 1}};
            if (const auto slot = material.baseTexture(); slot && textures.at(*slot)) {
                shading["baseColorTexture"] = {{"index", *textures[*slot]}};
            }
            out.push_back(file_.add("materials", {{"name", material.name},
                                                  {"doubleSided", true},
                                                  {"alphaMode", "MASK"},
                                                  {"pbrMetallicRoughness", shading}}));
        }
        return out;
    }

    Json makePrimitive(const Model& part, const Mesh& mesh, std::size_t material,
                       std::span<const Matrix> matrices, std::optional<std::size_t> joint) {
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> uvs;
        std::vector<float> secondUvs;
        std::vector<float> colors;
        std::vector<float> weights;
        std::vector<std::uint16_t> joints;
        for (std::size_t corner = 0; corner < mesh.vertices.size(); ++corner) {
            const std::size_t index = cornerFor(corner);
            const Vertex& vertex = mesh.vertices[index];
            const std::size_t matrix =
                index < mesh.matrixIndices.size() ? mesh.matrixIndices[index] : 0;
            const Matrix place = matrix < matrices.size() ? matrices[matrix] : Matrix();
            append(positions, toMeters(place.point(vertex.position)));
            append(normals, toArray(normalized(place.direction(vertex.normal))));
            append(uvs, std::array{vertex.uvs[0].u, vertex.uvs[0].v});
            append(secondUvs, std::array{vertex.uvs[1].u, vertex.uvs[1].v});
            append(colors, toLinear(vertex.colors[0]));
            std::vector<Weight> influences{{joint.value_or(0), 1}};
            if (!joint && matrix < part.skeleton.drawList.size()) {
                influences = part.skeleton.drawList[matrix].weights;
            }
            addWeights(std::move(influences), joints, weights);
        }
        Json attributes{{"POSITION", file_.addFloats(positions, 3, Target::Vertices)},
                        {"TEXCOORD_0", file_.addFloats(uvs, 2, Target::Vertices)}};
        if (!skeleton_.joints.empty()) {
            attributes["JOINTS_0"] = file_.addJoints(joints);
            attributes["WEIGHTS_0"] = file_.addFloats(weights, 4, Target::Vertices);
        }
        if (mesh.hasNormals) {
            attributes["NORMAL"] = file_.addFloats(normals, 3, Target::Vertices);
        }
        if (mesh.hasUvs[1]) {
            attributes["TEXCOORD_1"] = file_.addFloats(secondUvs, 2, Target::Vertices);
        }
        if (mesh.hasColors[0]) {
            attributes["COLOR_0"] = file_.addFloats(colors, 4, Target::Vertices);
        }
        return {{"attributes", attributes}, {"material", material}};
    }

    static void addWeights(std::vector<Weight> influences, std::vector<std::uint16_t>& joints,
                           std::vector<float>& weights) {
        std::ranges::stable_sort(influences, std::ranges::greater{}, &Weight::amount);
        influences.resize(kMaxWeights, {0, 0});
        float total = 0;
        for (const Weight& weight : influences) {
            total += weight.amount;
        }
        for (const Weight& weight : influences) {
            joints.push_back(static_cast<std::uint16_t>(weight.joint));
            weights.push_back(total > 0 ? weight.amount / total : 0);
        }
    }

    void writeClip(const std::string& name, std::span<const float> times,
                   std::span<const std::array<std::vector<float>, 3>> tracks) {
        constexpr std::array kPaths{"translation", "rotation", "scale"};
        constexpr std::array<std::size_t, 3> kComponents{3, 4, 3};
        const std::size_t input = file_.addFloats(times, 1, Target::None);
        Json samplers = Json::array();
        Json channels = Json::array();
        for (std::size_t joint = 0; joint < tracks.size(); ++joint) {
            for (std::size_t path = 0; path < kPaths.size(); ++path) {
                channels.push_back({{"sampler", samplers.size()},
                                    {"target", {{"node", joint}, {"path", kPaths[path]}}}});
                samplers.push_back({{"input", input},
                                    {"output", file_.addFloats(tracks[joint][path],
                                                               kComponents[path], Target::None)}});
            }
        }
        file_.add("animations", {{"name", name}, {"samplers", samplers}, {"channels", channels}});
    }

    const Skeleton& skeleton_;
    GlbFile file_;
    std::vector<std::size_t> roots_;
};

}  // namespace

void writeModels(const std::filesystem::path& file, std::span<const PlacedModel> models) {
    const Skeleton none;
    CharacterWriter writer(none);
    for (std::size_t index = 0; index < models.size(); ++index) {
        writer.addModel(models[index], std::format("model {}", index + 1));
    }
    writer.save(file);
}

void writeCharacter(const std::filesystem::path& file, const Character& character,
                    std::span<const Clip> clips) {
    CharacterWriter writer(character.body.skeleton);
    writer.addPart(character.body, "body");
    for (std::size_t index = 0; index < character.attachments.size(); ++index) {
        writer.addAttachment(character.attachments[index], "part " + std::to_string(index + 1));
    }
    for (const Clip& clip : clips) {
        writer.addClip(clip);
    }
    writer.save(file);
}

}  // namespace stagekit
