#include <iostream>

#include "cli/options.hpp"
#include "stagekit/game/catalogue.hpp"
#include "stagekit/preview/renderer.hpp"
#include "stagekit/stage/parts.hpp"
#include "stagekit/stage/shapes.hpp"

namespace stagekit::cli {
namespace {

constexpr int kTile = 240;
constexpr int kColumns = 6;
constexpr std::size_t kMaxTiles = 48;

std::string joinFrom(const std::vector<std::string>& arguments, std::size_t first) {
    std::string out;
    for (std::size_t index = first; index < arguments.size(); ++index) {
        out += (out.empty() ? "" : " ") + arguments[index];
    }
    return out;
}

void print(const ModelEntry& entry) {
    const Vec3 size = entry.bounds.size();
    std::cout << std::format("{} {}  {:.0f} x {:.0f} x {:.0f}  {} triangles{}\n", entry.archive,
                             entry.name, size.x, size.y, size.z, entry.triangles,
                             entry.collisions.empty() ? "" : "  collision " + entry.collisions[0]);
}

std::vector<ModelEntry> search(GameData& game, const std::string& words) {
    ModelSearch out = findModels(game, words);
    for (const std::string& skipped : out.skipped) {
        std::cerr << "skipped " << skipped << '\n';
    }
    return std::move(out.found);
}

int find(GameData& game, const std::vector<std::string>& arguments) {
    const auto entries = search(game, joinFrom(arguments, 0));
    for (const ModelEntry& entry : entries) {
        print(entry);
    }
    return entries.empty() ? 1 : 0;
}

int catalogue(GameData& game, const std::vector<std::string>& arguments) {
    std::cout << toJson(search(game, joinFrom(arguments, 0)));
    return 0;
}

int sheet(GameData& game, const std::vector<std::string>& arguments) {
    auto entries = search(game, joinFrom(arguments, 1));
    if (entries.empty()) {
        fail("nothing matches");
    }
    if (entries.size() > kMaxTiles) {
        std::cout << "showing " << kMaxTiles << " of " << entries.size() << '\n';
        entries.resize(kMaxTiles);
    }
    const int rows = (static_cast<int>(entries.size()) + kColumns - 1) / kColumns;
    Image out(kColumns * kTile, rows * kTile);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const int column = static_cast<int>(index) % kColumns;
        const int row = static_cast<int>(index) / kColumns;
        std::cout << "row " << row + 1 << " column " << column + 1 << ": ";
        print(entries[index]);
        try {
            const auto model = game.model(entries[index].archive, entries[index].name);
            out.paste(preview::render(model, kTile - 4, kTile - 4), column * kTile, row * kTile);
        } catch (const Error& error) {
            std::cout << "  not drawn: " << error.what() << '\n';
        }
    }
    out.savePng(arguments[0]);
    return 0;
}

int materials(GameData& game, const std::vector<std::string>& arguments) {
    const std::string stage = arguments.size() > 2 ? arguments[2] : "";
    const auto model = game.model(arguments[0], arguments[1], stage);
    for (const Material& material : model.materials) {
        const auto look = lookOf(model, material.name);
        std::cout << std::format("{}  repeats every {:.0f}  tint {} {} {}  textures", material.name,
                                 look.unitsPerRepeat, look.tint[0], look.tint[1], look.tint[2]);
        for (const Texture& texture : look.textures) {
            std::cout << std::format(" {} ({} x {})", texture.name, texture.width(),
                                     texture.height());
        }
        std::cout << '\n';
    }
    return 0;
}

int parts(GameData& game, const std::vector<std::string>& arguments) {
    const auto model = game.model(arguments[0], arguments[1]);
    const std::string words = joinFrom(arguments, 2);
    for (const shapes::Part& part : shapes::parts(model)) {
        const std::string& name = model.materials[model.meshes[part.mesh].material].name;
        if (name.find(words) == std::string::npos) {
            continue;
        }
        const Vec3 size = part.bounds.size();
        const Vec3 center = part.bounds.center();
        std::cout << std::format(
            "{}  {} triangles  at {:.0f} {:.0f} {:.0f}  size {:.0f} {:.0f} {:.0f}\n", name,
            part.triangles.size(), center.x, part.bounds.low.y, center.z, size.x, size.y, size.z);
    }
    return 0;
}

int actors(GameData& game, const std::vector<std::string>& arguments) {
    const std::optional<int> room = readNumber(arguments[1]);
    if (!room || *room < 0) {
        fail("{} is not a room number", arguments[1]);
    }
    const std::string path = roomArchive(arguments[0], static_cast<unsigned>(*room));
    const std::string words = joinFrom(arguments, 2);
    const Layout layout = Layout::read(game.archive(path).get("room.dzr"));
    for (const Layout::Chunk& chunk : layout.chunks()) {
        if (!chunk.tag.starts_with("ACT")) {
            continue;
        }
        for (std::size_t index = 0; index < chunk.count; ++index) {
            const ActorRecord actor = ActorRecord::read(chunk.record(index, kActorSize));
            if (actor.name.find(words) == std::string::npos) {
                continue;
            }
            const auto degrees = [&](std::size_t axis) {
                return static_cast<float>(actor.angle[axis]) * kDegreesPerUnit;
            };
            std::cout << std::format(
                "{} {}  0x{:08X}  at {:.0f} {:.0f} {:.0f}  degrees {:.4f} {:.4f} {:.4f}\n",
                chunk.tag, actor.name, actor.params, actor.position.x, actor.position.y,
                actor.position.z, degrees(0), degrees(1), degrees(2));
        }
    }
    return 0;
}

template <int (*Run)(GameData&, const std::vector<std::string>&)>
int withDisc(const std::vector<std::string>& arguments) {
    GameData game(arguments[0]);
    return Run(game, {arguments.begin() + 1, arguments.end()});
}

}  // namespace

std::vector<Command> discCommands() {
    return {
        {"find", "DISC WORDS...", "list models whose archive, name or materials match", 1,
         withDisc<find>},
        {"catalogue", "DISC WORDS...", "the same list as JSON", 1, withDisc<catalogue>},
        {"sheet", "DISC OUT.png WORDS...", "draw every match on one picture", 2, withDisc<sheet>},
        {"materials", "DISC ARCHIVE MODEL [STAGE]", "list the materials of a model", 3,
         withDisc<materials>},
        {"parts", "DISC ARCHIVE MODEL [MATERIAL]", "list the separate pieces of a model", 3,
         withDisc<parts>},
        {"actors", "DISC STAGE ROOM [NAME]", "list the actors of an original room", 3,
         withDisc<actors>}};
}

}  // namespace stagekit::cli
