#include "stagekit/import/character.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <span>

#include "import/character_file.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/import/gltf_meshes.hpp"
#include "stagekit/import/gltf_nodes.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/lists.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

using importer::GltfFile;
using importer::GltfMeshes;
using importer::Influence;
using importer::Json;
using importer::MeshParts;

constexpr float kWeightSteps = 16;
constexpr int kMaxColorDrift = 2;

bool isSamePicture(const Image& a, const Image& b) {
    if (a.width != b.width || a.height != b.height) {
        return false;
    }
    return std::ranges::equal(a.pixels, b.pixels, [](const Color& first, const Color& second) {
        const bool hidden = first[3] == 0 && second[3] == 0;
        return hidden || std::ranges::equal(first, second, [](int x, int y) {
                   return std::abs(x - y) <= kMaxColorDrift;
               });
    });
}

class DrawList {
public:
    using Key = std::map<std::size_t, int>;

    std::size_t add(const Key& key) { return known_.try_emplace(key, known_.size()).first->second; }

    std::vector<std::size_t> writeTo(Skeleton& skeleton) const {
        std::vector<const std::pair<const Key, std::size_t>*> entries;
        for (const auto& entry : known_) {
            entries.push_back(&entry);
        }
        std::ranges::stable_sort(entries, {}, [](const auto* e) { return e->first.size() > 1; });
        skeleton.drawList.clear();
        std::vector<std::size_t> places(known_.size());
        for (const auto* entry : entries) {
            places[entry->second] = skeleton.drawList.size();
            skeleton.drawList.push_back(toMatrix(entry->first));
        }
        return places;
    }

private:
    static DrawMatrix toMatrix(const Key& key) {
        float total = 0;
        for (const auto& [joint, steps] : key) {
            total += static_cast<float>(steps);
        }
        DrawMatrix out{{}, key.size() > 1};
        for (const auto& [joint, steps] : key) {
            out.weights.push_back({joint, static_cast<float>(steps) / total});
        }
        return out;
    }

    std::map<Key, std::size_t> known_;
};

class CharacterReader {
public:
    CharacterReader(const GltfFile& file, const Model& original)
        : file_(file), meshes_(file, Lighting::World), original_(original), out_(original) {
        for (Mesh& mesh : out_.meshes) {
            mesh.vertices.clear();
            mesh.matrixIndices.clear();
        }
        readPlaces();
    }

    Model read() {
        const Json& nodes = importer::list(file_.root(), "nodes");
        for (std::size_t index = 0; index < nodes.size(); ++index) {
            const Json& node = nodes[index];
            if (node.contains("mesh") &&
                importer::isEnabled(node.value("extras", Json::object()), "draw")) {
                addNode(index, node);
            }
        }
        finishSkin();
        for (Mesh& mesh : out_.meshes) {
            fillEmpty(mesh);
        }
        return std::move(out_);
    }

private:
    struct Skin {
        std::vector<Matrix> matrices;
        std::vector<std::size_t> joints;
    };

    void readPlaces() {
        const Json& nodes = importer::list(file_.root(), "nodes");
        parents_.resize(nodes.size());
        for (std::size_t index = 0; index < nodes.size(); ++index) {
            for (const Json& child : importer::list(nodes[index], "children")) {
                parents_.at(child.get<std::size_t>()) = index;
            }
        }
    }

    [[nodiscard]] Matrix placeOf(std::size_t node) const {
        Matrix out = importer::localMatrix(file_.item("nodes", node));
        std::size_t depth = 0;
        for (auto parent = parents_.at(node); parent; parent = parents_[*parent]) {
            if (++depth > parents_.size()) {
                fail("the scene has an object that is its own parent");
            }
            out = importer::localMatrix(file_.item("nodes", *parent)) * out;
        }
        return out;
    }

    [[nodiscard]] std::size_t jointOf(std::size_t node) const {
        for (std::optional<std::size_t> at = node; at; at = parents_.at(*at)) {
            const std::string name = file_.item("nodes", *at).value("name", "");
            if (const auto joint = out_.skeleton.find(name)) {
                return *joint;
            }
        }
        return out_.skeleton.order.front();
    }

    [[nodiscard]] Skin readSkin(std::size_t node, const Json& entry) const {
        if (!entry.contains("skin")) {
            return {{placeOf(node)}, {jointOf(node)}};
        }
        const Json& skin = file_.item("skins", entry["skin"].get<std::size_t>());
        std::vector<Matrix> binds;
        if (skin.contains("inverseBindMatrices")) {
            binds = file_.matrices(skin["inverseBindMatrices"].get<std::size_t>());
        }
        Skin out;
        for (const Json& joint : skin.at("joints")) {
            const auto index = joint.get<std::size_t>();
            const Matrix bind =
                out.joints.size() < binds.size() ? binds[out.joints.size()] : Matrix();
            out.matrices.push_back(placeOf(index) * bind);
            out.joints.push_back(jointOf(index));
        }
        return out;
    }

    void addNode(std::size_t node, const Json& entry) {
        const Skin skin = readSkin(node, entry);
        const MeshParts parts = meshes_.read(entry);
        const std::uint8_t level = importer::farLevelOf(entry.value("name", ""));
        for (std::size_t index = 0; index < parts.model.meshes.size(); ++index) {
            const Mesh& part = parts.model.meshes[index];
            Mesh& target = meshFor(parts, part, level);
            for (std::size_t corner = 0; corner < part.vertices.size(); ++corner) {
                addVertex(part.vertices[corner], parts.influences[index][corner], skin, target);
            }
        }
    }

    void addVertex(Vertex vertex, const Influence& influence, const Skin& skin, Mesh& target) {
        std::array<float, 12> sum{};
        DrawList::Key key;
        for (std::size_t slot = 0; slot < influence.joints.size(); ++slot) {
            const float amount = influence.amounts[slot];
            if (amount <= 0) {
                continue;
            }
            const std::size_t joint = influence.joints[slot];
            const auto& cells = skin.matrices.at(joint).cells();
            for (std::size_t cell = 0; cell < sum.size(); ++cell) {
                sum[cell] += cells[cell] * amount;
            }
            if (const auto steps = static_cast<int>(std::lround(amount * kWeightSteps));
                steps > 0) {
                key[skin.joints[joint]] += steps;
            }
        }
        const Matrix place(sum);
        vertex.position = place.point(vertex.position) * kUnitsPerMeter;
        vertex.normal = normalized(place.normal(vertex.normal));
        target.vertices.push_back(vertex);
        target.matrixIndices.push_back(static_cast<std::uint16_t>(drawList_.add(key)));
    }

    Mesh& meshFor(const MeshParts& parts, const Mesh& part, std::uint8_t level) {
        const std::string name =
            importer::stripCopySuffix(parts.model.materials[part.material].name);
        for (Mesh& mesh : out_.meshes) {
            if (out_.materials[mesh.material].name == name && mesh.farLevel == level) {
                usePicture(parts, part, mesh);
                return mesh;
            }
        }
        Mesh& added = addMesh(parts, part, name);
        added.farLevel = level;
        return added;
    }

    void usePicture(const MeshParts& parts, const Mesh& part, const Mesh& mesh) {
        const auto picture = parts.pictures[part.material];
        if (!picture || mesh.material >= original_.materials.size()) {
            return;
        }
        const auto slot = original_.materials[mesh.material].baseTexture();
        if (!slot) {
            return;
        }
        const Texture& before = original_.textures.at(*slot);
        const Image image = file_.image(*picture);
        if (before.external() || isSamePicture(Image::decode(before), image)) {
            return;
        }
        const auto [found, added] = pictures_.try_emplace({*picture, *slot}, out_.textures.size());
        if (added) {
            Texture texture = repainted(before, image);
            texture.name = importer::stripCopySuffix(
                parts.model.textures[*parts.model.materials[part.material].textures[0]].name);
            out_.textures.push_back(std::move(texture));
        }
        std::ranges::replace(out_.materials[mesh.material].textures, slot,
                             std::optional(found->second));
    }

    Mesh& addMesh(const MeshParts& parts, const Mesh& part, const std::string& name) {
        Material material = parts.model.materials[part.material];
        material.name = name;
        for (std::optional<std::size_t>& slot : material.textures) {
            if (slot) {
                slot = findOrAdd(out_.textures, parts.model.textures[*slot]);
            }
        }
        out_.materials.push_back(std::move(material));
        Mesh mesh;
        mesh.hasNormals = part.hasNormals;
        mesh.hasColors = part.hasColors;
        mesh.hasUvs = part.hasUvs;
        mesh.hasUvMatrices = part.hasUvMatrices;
        mesh.material = out_.materials.size() - 1;
        mesh.shape = out_.meshes.size();
        mesh.joint = out_.skeleton.order.front();
        return out_.meshes.emplace_back(std::move(mesh));
    }

    void finishSkin() {
        const std::vector<std::size_t> places = drawList_.writeTo(out_.skeleton);
        for (Mesh& mesh : out_.meshes) {
            for (std::uint16_t& matrix : mesh.matrixIndices) {
                matrix = static_cast<std::uint16_t>(places[matrix]);
            }
        }
        if (out_.skeleton.inverseBinds.empty()) {
            std::ranges::transform(out_.skeleton.jointMatrices(out_.skeleton.rest()),
                                   std::back_inserter(out_.skeleton.inverseBinds),
                                   &Matrix::inverse);
        }
    }

    // The game finds shapes by their number, so one that lost its faces stays as an empty face.
    static void fillEmpty(Mesh& mesh) {
        if (mesh.vertices.empty()) {
            mesh.vertices.resize(3);
            mesh.matrixIndices.assign(3, 0);
        }
    }

    const GltfFile& file_;
    GltfMeshes meshes_;
    const Model& original_;
    Model out_;
    DrawList drawList_;
    std::vector<std::optional<std::size_t>> parents_;
    std::map<std::pair<std::size_t, std::size_t>, std::size_t> pictures_;
};

}  // namespace

Model importer::readSkinned(const std::filesystem::path& path, const Model& original) {
    try {
        Model out = CharacterReader(GltfFile(path), original).read();
        if (out.triangleCount() == 0) {
            fail("it has nothing to draw");
        }
        return out;
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not a usable glTF file: {}", path.string(), error.what());
    } catch (const std::out_of_range&) {
        fail("{} refers to a part it does not have", path.filename().string());
    } catch (const Error& error) {
        fail("{}: {}", path.filename().string(), error.what());
    }
}

Model readCharacter(const std::filesystem::path& path, const Model& original) {
    if (lowerExtension(path) == ".blend") {
        const TemporaryFolder work;
        const std::filesystem::path exported = work.path() / "character.glb";
        exportCharacter(path, exported);
        return importer::readSkinned(exported, original);
    }
    return importer::readSkinned(path, original);
}

}  // namespace stagekit
