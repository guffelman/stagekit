#include "courage/game/game_data.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "game/stage_files.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 3> kRuntimeTextures{"fbtex_dummy", "dummy", "Zbuffer"};
constexpr std::array<std::string_view, 3> kSkyRecords{"VRB", "Col", "PAL"};
constexpr std::string_view kLayerNames = "0123456789abcde";

std::string stageName(std::string_view path) {
    constexpr std::string_view kStages = "/res/Stage/";
    if (!path.starts_with(kStages)) {
        return {};
    }
    path.remove_prefix(kStages.size());
    return std::string(path.substr(0, path.find('/')));
}

float unitsPerRepeat(const Model& model, std::size_t material) {
    double area = 0;
    double uvArea = 0;
    for (const Mesh& mesh : model.meshes) {
        if (mesh.material != material || !mesh.hasUvs[0]) {
            continue;
        }
        for (std::size_t at = 0; at + 2 < mesh.vertices.size(); at += 3) {
            const Vertex& a = mesh.vertices[at];
            const Vertex& b = mesh.vertices[at + 1];
            const Vertex& c = mesh.vertices[at + 2];
            area += length(cross(b.position - a.position, c.position - a.position));
            uvArea += std::abs((b.uvs[0].u - a.uvs[0].u) * (c.uvs[0].v - a.uvs[0].v) -
                               (c.uvs[0].u - a.uvs[0].u) * (b.uvs[0].v - a.uvs[0].v));
        }
    }
    return uvArea > 0 ? static_cast<float>(std::sqrt(area / uvArea)) : Look{}.unitsPerRepeat;
}

Color averageTint(const Model& model, std::size_t material) {
    std::array<std::uint64_t, 4> sum{};
    std::uint64_t count = 0;
    for (const Mesh& mesh : model.meshes) {
        if (mesh.material != material || !mesh.hasColors[0]) {
            continue;
        }
        for (const Vertex& vertex : mesh.vertices) {
            for (std::size_t channel = 0; channel < 4; ++channel) {
                sum[channel] += vertex.colors[0][channel];
            }
            ++count;
        }
    }
    if (count == 0) {
        return {255, 255, 255, 255};
    }
    Color out{};
    for (std::size_t channel = 0; channel < 4; ++channel) {
        out[channel] = static_cast<std::uint8_t>(sum[channel] / count);
    }
    return out;
}

std::size_t lightLayer(const Layout& layout, unsigned room, unsigned layer) {
    const Layout::Chunk* const table = layout.find("EVLY");
    if (table == nullptr || room >= table->count) {
        return 0;
    }
    const std::size_t light =
        Reader(table->data).at<std::uint8_t>(room * kLayerNames.size() + layer);
    if (light >= kLayerNames.size()) {
        fail("room {} uses light set {}, there are only {}", room, light, kLayerNames.size());
    }
    return light;
}

std::vector<Layout::Chunk> lightRecords(const Layout& layout, const std::string& stage,
                                        unsigned room, char light) {
    std::vector<Layout::Chunk> out;
    for (const std::string_view kind : kSkyRecords) {
        const Layout::Chunk* chunk = layout.find(std::string(kind) + light);
        if (chunk == nullptr) {
            fail("stage {} has no {}{} record to take the sky and light from", stage, kind, light);
        }
        out.push_back({std::string(kind) + '0', chunk->count, chunk->data});
    }
    const Layout::Chunk* rooms = layout.find(std::string("Env") + light);
    if (rooms == nullptr || room >= rooms->count) {
        fail("stage {} has no light settings for room {}", stage, room);
    }
    const ByteView row = Reader(rooms->data).slice(room * kEnvironmentSize, kEnvironmentSize);
    out.push_back({"Env0", 1, {row.begin(), row.end()}});
    return out;
}

Archive::Folders skyFiles(const Archive& stage) {
    Archive::Folders out;
    for (const auto& [folder, files] : stage.folders()) {
        for (const auto& [name, data] : files) {
            const bool isSky = name.starts_with("vrbox") || folder == "tex";
            if (isSky && stage.find(name) == &data) {
                out[folder].emplace(name, data);
            }
        }
    }
    return out;
}

bool isMissing(const Texture& texture) {
    return texture.external() &&
           std::ranges::find(kRuntimeTextures, texture.name) == kRuntimeTextures.end();
}

bool copyImage(const Model& from, Texture& texture) {
    const auto found = std::ranges::find_if(from.textures, [&](const Texture& other) {
        return other.name == texture.name && !other.external();
    });
    if (found == from.textures.end()) {
        return false;
    }
    texture = *found;
    return true;
}

}  // namespace

std::string stageArchive(std::string_view stage) {
    return std::format("/res/Stage/{}/STG_00.arc", stage);
}

std::string roomArchive(std::string_view stage, unsigned room) {
    return std::format("/res/Stage/{}/{}", stage, roomFile(room));
}

void GameData::setOwnFiles(const std::filesystem::path& folder) {
    ownFiles_ = folder;
    std::erase_if(archives_, [this](const auto& item) { return !disc_.has(item.first); });
}

std::filesystem::path GameData::ownFile(const std::string& path) const {
    return ownFiles_ / std::filesystem::path(path).relative_path();
}

Archive GameData::readArchive(const std::string& path) {
    const std::filesystem::path own = ownFile(path);
    if (!disc_.has(path) && std::filesystem::exists(own)) {
        return Archive::read(readFile(own));
    }
    return disc_.archive(path);
}

Archive& GameData::openArchive(const std::string& path) {
    if (const auto found = archives_.find(path); found != archives_.end()) {
        return found->second;
    }
    return archives_.emplace(path, readArchive(path)).first->second;
}

const Archive& GameData::archive(const std::string& path) { return openArchive(path); }

const Bytes& GameData::originalFile(const std::string& path, const std::string& name) {
    const auto found = originals_.find({path, name});
    return found != originals_.end() ? found->second : archive(path).get(name);
}

void GameData::replaceFile(const std::string& path, const std::string& name, Bytes data) {
    Archive& archive = openArchive(path);
    originals_.try_emplace({path, name}, archive.get(name));
    archive.replace(name, std::move(data));
}

void GameData::restoreFile(const std::string& path, const std::string& name) {
    if (const auto found = originals_.find({path, name}); found != originals_.end()) {
        openArchive(path).replace(name, std::move(found->second));
        originals_.erase(found);
    }
}

bool GameData::hasStage(std::string_view stage) const {
    const std::string folder = lower(std::format("/res/Stage/{}/", stage));
    return std::ranges::any_of(
        disc_.files(), [&](const std::string& path) { return lower(path).starts_with(folder); });
}

bool GameData::hasRoom(std::string_view stage, unsigned number) const {
    const std::string path = roomArchive(stage, number);
    return disc_.has(path) || std::filesystem::exists(ownFile(path));
}

const SharedTextures& GameData::sharedTextures() {
    if (!sharedTextures_) {
        sharedTextures_.emplace(disc_);
    }
    return *sharedTextures_;
}

void GameData::resolveTextures(Model& model, std::string_view stage) {
    for (Texture& texture : model.textures) {
        if (isMissing(texture)) {
            texture = sharedTextures().get(texture.name, stage);
        }
    }
}

void GameData::findSiblingTextures(Model& model, const std::string& path, std::string_view stage) {
    std::vector<Texture*> missing;
    for (Texture& texture : model.textures) {
        if (isMissing(texture) && !sharedTextures().contains(texture.name, stage)) {
            missing.push_back(&texture);
        }
    }
    for (const auto& [name, data] : archive(path).files()) {
        if (missing.empty()) {
            return;
        }
        if (name.ends_with(".bmd")) {
            const Model sibling = Model::read(data);
            std::erase_if(missing, [&](Texture* texture) { return copyImage(sibling, *texture); });
        }
    }
}

Model GameData::model(const std::string& path, std::string_view name, std::string_view stage) {
    Model out = Model::read(archive(path).get(name));
    findTextures(out, path, stage);
    return out;
}

void GameData::findTextures(Model& model, const std::string& path, std::string_view stage) {
    const std::string source = stage.empty() ? stageName(path) : std::string(stage);
    findSiblingTextures(model, path, source);
    resolveTextures(model, source);
}

Collision GameData::objectCollision(const std::string& path, std::string_view name) {
    Collision out = Collision::readDzb(archive(path).get(name));
    for (Surface& row : out.surfaces.rows) {
        row = row.withoutLinks();
    }
    return out;
}

std::string modelFile(unsigned slot) {
    return slot == 0 ? "model.bmd" : std::format("model{}.bmd", slot);
}

unsigned modelSlot(std::string_view file) {
    for (unsigned slot = 0; slot < kModelSlots; ++slot) {
        if (file == modelFile(slot)) {
            return slot;
        }
    }
    fail("{} is not the name of a room's model", file);
}

Look lookOf(const Model& model, std::string_view material) {
    const auto found = std::ranges::find(model.materials, material, &Material::name);
    if (found == model.materials.end()) {
        std::string names;
        for (const Material& item : model.materials) {
            names += (names.empty() ? "" : ", ") + item.name;
        }
        fail("the model has no material {}, it has: {}", material, names);
    }
    const auto index = static_cast<std::size_t>(found - model.materials.begin());
    Look out{*found, {}, averageTint(model, index), unitsPerRepeat(model, index)};
    for (auto& slot : out.material.textures) {
        if (slot) {
            out.textures.push_back(model.textures.at(*slot));
            slot = out.textures.size() - 1;
        }
    }
    return out;
}

RoomAssets GameData::room(const std::string& stage, unsigned number) {
    const Archive& source = archive(roomArchive(stage, number));
    RoomAssets out;
    for (const auto& [name, data] : source.files()) {
        if (!name.starts_with("model")) {
            continue;
        }
        if (name.ends_with(".bmd")) {
            Model model = Model::read(data);
            resolveTextures(model, stage);
            out.models.emplace(name, std::move(model));
        } else if (name.ends_with(".btk") || name.ends_with(".brk")) {
            out.animations.emplace(name, data);
        }
    }
    if (const Bytes* ground = source.find("room.kcl")) {
        out.collision = Collision::readKcl(*ground, source.get("room.plc"));
    }
    return out;
}

Environment GameData::environment(const std::string& stage, unsigned room, unsigned layer) {
    if (layer >= kLayerNames.size()) {
        fail("layer must be 0 to {}, not {}", kLayerNames.size() - 1, layer);
    }
    const Archive& source = archive(stageArchive(stage));
    const Bytes& data = source.get("stage.dzs");
    const Layout layout = Layout::read(data);
    Environment out;
    out.records = lightRecords(layout, stage, room, kLayerNames[lightLayer(layout, room, layer)]);
    const Layout::Chunk* table = layout.find("RTBL");
    if (table == nullptr || room >= table->count) {
        fail("stage {} has no room {} to take the sky and light from", stage, room);
    }
    const std::size_t entry = Reader(table->data).at<std::uint32_t>(room * 4);
    out.reverb = Reader(data).at<std::uint8_t>(entry + 1);
    out.roomFlags = Reader(data).at<std::uint8_t>(entry + 2);
    const Layout roomLayout = Layout::read(archive(roomArchive(stage, room)).get("room.dzr"));
    if (const Layout::Chunk* settings = roomLayout.find("FILI")) {
        out.grassLight =
            static_cast<std::uint8_t>(Reader(settings->data).at<std::uint32_t>(0) >> 7U);
    }
    out.files = skyFiles(source);
    return out;
}

Look GameData::look(const std::string& path, std::string_view modelName, std::string_view material,
                    std::string_view stage) {
    try {
        return lookOf(model(path, modelName, stage), material);
    } catch (const Error& error) {
        fail("{}: {}", modelName, error.what());
    }
}

}  // namespace stagekit
