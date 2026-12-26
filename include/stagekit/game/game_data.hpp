#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/collision.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/formats/model.hpp"
#include "stagekit/game/disc.hpp"
#include "stagekit/game/shared_textures.hpp"

namespace stagekit {

inline constexpr unsigned kMaxRooms = 64;
inline constexpr unsigned kModelSlots = 6;

struct Look {
    Material material;
    std::vector<Texture> textures;
    Color tint{255, 255, 255, 255};
    float unitsPerRepeat = 400;
};

struct RoomAssets {
    std::map<std::string, Model> models;
    std::map<std::string, Bytes> animations;
    Collision collision;
};

struct Environment {
    std::vector<Layout::Chunk> records;
    Archive::Folders files;
    std::uint8_t reverb = 0;
    std::uint8_t roomFlags = 0;
    std::uint8_t grassLight = 0xFF;
    std::uint8_t wind = 0;
};

[[nodiscard]] std::string stageArchive(std::string_view stage);
[[nodiscard]] std::string roomArchive(std::string_view stage, unsigned room);
[[nodiscard]] std::string modelFile(unsigned slot);
[[nodiscard]] unsigned modelSlot(std::string_view file);
[[nodiscard]] Look lookOf(const Model& model, std::string_view material);

class GameData {
public:
    explicit GameData(const std::filesystem::path& disc) : disc_(disc) {}

    [[nodiscard]] Disc& disc() { return disc_; }
    void setOwnFiles(const std::filesystem::path& folder);
    [[nodiscard]] const Archive& archive(const std::string& path);
    [[nodiscard]] const Bytes& originalFile(const std::string& path, const std::string& name);
    void replaceFile(const std::string& path, const std::string& name, Bytes data);
    void restoreFile(const std::string& path, const std::string& name);
    [[nodiscard]] bool hasStage(std::string_view stage) const;
    [[nodiscard]] bool hasRoom(std::string_view stage, unsigned number) const;

    [[nodiscard]] Model model(const std::string& archive, std::string_view name,
                              std::string_view stage = {});
    void findTextures(Model& model, const std::string& archive, std::string_view stage = {});
    [[nodiscard]] Collision objectCollision(const std::string& archive, std::string_view name);
    [[nodiscard]] RoomAssets room(const std::string& stage, unsigned number);
    [[nodiscard]] Environment environment(const std::string& stage, unsigned room = 0,
                                          unsigned layer = 0);
    [[nodiscard]] Look look(const std::string& archive, std::string_view model,
                            std::string_view material, std::string_view stage = {});

private:
    [[nodiscard]] std::filesystem::path ownFile(const std::string& path) const;
    [[nodiscard]] Archive readArchive(const std::string& path);
    [[nodiscard]] Archive& openArchive(const std::string& path);
    [[nodiscard]] const SharedTextures& sharedTextures();
    void findSiblingTextures(Model& model, const std::string& path, std::string_view stage);
    void resolveTextures(Model& model, std::string_view stage);

    Disc disc_;
    std::filesystem::path ownFiles_;
    std::map<std::string, Archive> archives_;
    std::map<std::pair<std::string, std::string>, Bytes> originals_;
    std::optional<SharedTextures> sharedTextures_;
};

}  // namespace stagekit
