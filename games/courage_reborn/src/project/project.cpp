#include "courage/project/project.hpp"

#include <algorithm>
#include <cctype>

#include "courage/embedded.hpp"
#include "courage/import/scene.hpp"
#include "project/surface_settings.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

using project::Table;

const std::map<std::string, StageKind> kStageKinds{{"field", StageKind::Field},
                                                   {"dungeon", StageKind::Dungeon},
                                                   {"room", StageKind::Room},
                                                   {"boss_room", StageKind::BossRoom},
                                                   {"castle_town", StageKind::CastleTown},
                                                   {"cloud_sea", StageKind::CloudSea}};

bool isLetter(char letter) { return std::isalpha(static_cast<unsigned char>(letter)) != 0; }

bool isWordLetter(char letter) {
    return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_';
}

Project readStage(const Table& table) {
    Project out;
    table.allowOnly({"name", "title", "kind", "sky", "save_slot", "near", "far", "camera"});
    out.name = table.text("name");
    out.title = table.text("title", out.name);
    out.sky = table.text("sky", "");
    const auto kind = kStageKinds.find(table.text("kind", "room"));
    if (kind == kStageKinds.end()) {
        fail("{}: kind must be field, dungeon, room, boss_room, castle_town or cloud_sea",
             table.where());
    }
    out.settings.kind = kind->second;
    out.settings.saveSlot = table.number("save_slot", out.settings.saveSlot);
    out.settings.nearPlane = table.real("near", out.settings.nearPlane);
    out.settings.farPlane = table.real("far", out.settings.farPlane);
    out.settings.camera = table.text("camera", out.settings.camera);
    checkStageName(out.name);
    checkSettings(out.settings);
    return out;
}

ModInfo readMod(const Table& table) {
    ModInfo out;
    table.allowOnly({"id", "name", "version", "author", "desc"});
    out.id = table.text("id");
    if (out.id.empty() || !isLetter(out.id.front()) || !std::ranges::all_of(out.id, isWordLetter)) {
        fail("{}: id must start with a letter and use letters, digits, underscores", table.where());
    }
    out.name = table.text("name");
    out.version = table.text("version", out.version);
    out.author = table.text("author", "");
    out.description = table.text("desc", "");
    return out;
}

struct Exits {
    std::vector<Exit> list;
    std::map<std::string, unsigned> indices;
};

Exits readExits(const Table& table) {
    Exits out;
    for (const auto& [key, value] : table.data()) {
        const std::string name(key.str());
        const Table entry = Table::from(value, std::format("[exits.{}]", name));
        entry.allowOnly({"stage", "room", "spawn", "layer"});
        const Exit exit{entry.text("stage"), entry.number("room", 0), entry.number("spawn", 0),
                        entry.number("layer", 0xF)};
        if (exit.stage.empty() || exit.stage.size() > kMaxNameLength ||
            !std::ranges::all_of(exit.stage, isWordLetter)) {
            fail("{}: stage must be 1 to 7 letters, digits or underscores", entry.where());
        }
        checkExit(exit, out.list.size());
        out.indices.emplace(name, static_cast<unsigned>(out.list.size()));
        out.list.push_back(exit);
    }
    return out;
}

RoomSource readRoom(const Table& table, const std::filesystem::path& folder) {
    table.allowOnly({"id", "scene", "loads"});
    if (!table.has("id")) {
        fail("{}: id is missing", table.where());
    }
    RoomSource room{table.number("id", 0), folder / table.text("scene"), {}};
    if (!std::filesystem::is_regular_file(room.scene)) {
        fail("{}: scene {} does not exist", table.where(), room.scene.string());
    }
    if (const toml::array* loads = table.list("loads")) {
        for (const toml::node& item : *loads) {
            const auto id = item.value_exact<std::int64_t>();
            if (!id || *id < 0 || *id >= kMaxRooms) {
                fail("{}: loads must list room numbers", table.where());
            }
            room.loads.push_back(static_cast<unsigned>(*id));
        }
        std::erase(room.loads, room.id);
    }
    return room;
}

std::vector<RoomSource> readRooms(const Table& root, const std::filesystem::path& folder) {
    std::vector<RoomSource> out;
    const toml::array* const rooms = root.list("rooms");
    if (rooms == nullptr || rooms->empty()) {
        fail("{}: at least one [[rooms]] entry is required", root.where());
    }
    for (const toml::node& item : *rooms) {
        RoomSource room = readRoom(Table::from(item, "[[rooms]]"), folder);
        if (std::ranges::find(out, room.id, &RoomSource::id) != out.end()) {
            fail("[[rooms]]: room {} is listed twice", room.id);
        }
        out.push_back(std::move(room));
    }
    return out;
}

toml::table parse(const std::filesystem::path& path) {
    try {
        return toml::parse(readText(path), path.string());
    } catch (const toml::parse_error& error) {
        fail("{} line {}: {}", path.string(), error.source().begin.line, error.description());
    }
}

std::string titleFrom(std::string_view name) {
    std::string out;
    for (const char letter : name) {
        const auto code = static_cast<unsigned char>(letter);
        if (std::isalnum(code) == 0) {
            out += ' ';
        } else if (out.empty() || out.back() == ' ') {
            out += static_cast<char>(std::toupper(code));
        } else {
            out += letter;
        }
    }
    return out;
}

std::string idFrom(std::string_view title) {
    std::string out;
    std::ranges::copy_if(title, std::back_inserter(out), isWordLetter);
    if (out.empty() || !isLetter(out.front())) {
        return "Stage" + out;
    }
    return out;
}

}  // namespace

Project Project::load(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "stage.toml";
    const toml::table data = parse(path);
    const Table root(data, path.string());
    root.allowOnly({"stage", "mod", "rooms", "exits", "surfaces"});
    Project out = readStage(root.child("stage"));
    out.mod = readMod(root.child("mod"));
    const Exits exits = readExits(root.child("exits"));
    out.exits = exits.list;
    out.rooms = readRooms(root, folder);
    const Table surfaces = root.child("surfaces");
    for (const auto& [key, value] : surfaces.data()) {
        const std::string name(key.str());
        const Table entry = Table::from(value, std::format("[surfaces.{}]", name));
        out.surfaces[name] = project::readSurface(entry, exits.indices);
        if (const auto step = project::readFootstep(entry, out.footsteps)) {
            out.footsteps.push_back(*step);
        }
    }
    return out;
}

Stage Project::build(GameData* game) const {
    Stage stage(name, title);
    stage.setSettings(settings);
    if (!sky.empty()) {
        if (game == nullptr) {
            fail("the sky from {} needs the game, pass --disc", sky);
        }
        stage.setEnvironment(game->environment(sky));
    }
    for (const Exit& exit : exits) {
        (void)stage.addExit(exit);
    }
    for (const Footstep& step : footsteps) {
        stage.setFootstep(step.material, step.variant, step.sound);
    }
    const Lighting lighting = sky.empty() ? Lighting::Plain : Lighting::World;
    for (const RoomSource& source : rooms) {
        Room& room = stage.room(source.id);
        room.setLoadedRooms(source.loads);
        Scene::read(source.scene, lighting).addTo(room, surfaces);
    }
    return stage;
}

void Project::create(const std::filesystem::path& folder, const std::string& name) {
    checkStageName(name);
    if (std::filesystem::exists(folder) && !std::filesystem::is_empty(folder)) {
        fail("{} is not empty", folder.string());
    }
    std::filesystem::path target = std::filesystem::absolute(folder).lexically_normal();
    if (!target.has_filename()) {
        target = target.parent_path();
    }
    const std::string title = titleFrom(target.filename().string());
    std::string text(courage::embedded::kStarterProject);
    replaceAll(text, "@name@", name);
    replaceAll(text, "@title@", title);
    replaceAll(text, "@mod@", idFrom(title));
    writeText(folder / "stage.toml", text);
    writeText(folder / "room0.gltf", courage::embedded::kStarterRoom);
}

}  // namespace stagekit
