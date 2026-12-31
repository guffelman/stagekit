#include "courage/mod/itemkit.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <nlohmann/json.hpp>
#include <set>

#include "courage/embedded.hpp"
#include "courage/mod/item_looks.hpp"
#include "courage/mod/mod_items.hpp"
#include "courage/stage/mod.hpp"
#include "mod/other_mods.hpp"
#include "mod/script_libraries.hpp"
#include "mod/shared_textures.hpp"
#include "stagekit/framework/tool_script.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::array<std::string_view, 5> kLibraries{"stagekit_actor_list", "stagekit_item_numbers",
                                                     "stagekit_item_wheel", "stagekit_memory",
                                                     "stagekit_sounds"};
constexpr std::string_view kStubbed = "local require = require(\"read\").require ";

struct Names {
    std::string id;
    std::string kit;
    std::string items;

    explicit Names(const std::string& mod) : id(mod) {
        std::string word = mod;
        std::ranges::replace_if(
            word, [](unsigned char letter) { return std::isalnum(letter) == 0; }, '_');
        kit = word + "_itemkit";
        items = word + "_items";
    }
};

std::string withNames(std::string_view text, const Names& names) {
    std::string out(text);
    replaceAll(out, "@modules@", names.kit);
    replaceAll(out, "@items@", names.items);
    replaceAll(out, "@id@", names.id);
    return out;
}

json readItems(const fs::path& source, const Names& names) {
    const TemporaryFolder work;
    const fs::path library = work.path() / "library";
    writeText(library / "define.luau", courage::embedded::kItemDefine);
    writeText(library / "read.luau", courage::embedded::kItemRead);
    writeText(library / (names.items + ".luau"), std::string(kStubbed) + readText(source));
    writeText(work.path() / "itemkit.luau", courage::embedded::kItemRun);
    return json::parse(runTool(work.path() / "itemkit.luau", json::array({names.items}).dump()));
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) {
        return static_cast<char>(std::tolower(letter));
    });
    return text;
}

json lookOf(const std::string& wanted, const std::string& item, const fs::path& mod) {
    if (fs::is_regular_file(safePath(mod, wanted))) {
        return wanted;
    }
    static const json known = json::parse(courage::embedded::kItems);
    for (const auto& [number, name] : known.items()) {
        if (lowered(name.get<std::string>()) == lowered(wanted)) {
            return std::stoi(number);
        }
    }
    fail("{} looks like {}, which is not a file in the mod or an item of the game", item, wanted);
}

json completed(const json& given, const fs::path& mod) {
    const std::string name = given.at("name");
    if (!given.contains("model")) {
        fail("{} needs a model: a file in the mod, or the name of an item of the game", name);
    }
    const std::string key = given.at("key");
    const json model = lookOf(given.at("model"), name, mod);
    json out{
        {"name", name},
        {"key", key},
        {"found", given.value("found", std::format("You got the {{red}}{}{{plain}}!", name))},
        {"text", given.value("text", "")},
        {"model", model},
        {"picture", model.is_string() ? json("") : model},
        {"action", ""},
        {"value", 0},
        {"use", ""},
        {"used", {{"action", ""}, {"value", 0}}},
    };
    if (given.contains("picture")) {
        out["picture"] = lookOf(given.at("picture"), name, mod);
    }
    if (given.contains("use")) {
        out["use"] = given.at("use").is_string() ? given.at("use") : json(key);
    }
    if (given.contains("number")) {
        out["number"] = given.at("number");
    }
    return out;
}

void number(json& items, const json& before, const std::string& id) {
    const std::vector<int>& free = ownItemNumbers();
    std::set<int> taken;
    for (const json& item : items) {
        if (item.contains("number")) {
            taken.insert(item.at("number").get<int>());
        }
    }
    for (json& item : items) {
        const auto same = std::ranges::find_if(
            before, [&](const json& old) { return old.at("key") == item.at("key"); });
        if (!item.contains("number") && same != before.end() &&
            taken.insert(same->at("number").get<int>()).second) {
            item["number"] = same->at("number");
        }
    }
    for (json& item : items) {
        if (item.contains("number")) {
            continue;
        }
        if (taken.size() >= free.size()) {
            fail("a mod can have {} items", free.size());
        }
        const std::string name = id + "/" + item.at("key").get<std::string>();
        std::size_t at = xxHash64(Bytes(name.begin(), name.end())) % free.size();
        while (!taken.insert(free[at]).second) {
            at = (at + 1) % free.size();
        }
        item["number"] = free[at];
    }
}

ItemUses readyUsesOf(const json& given, const json& items) {
    json ready = json::array();
    for (std::size_t at = 0; at < items.size(); ++at) {
        if (given[at].contains("use") && given[at].at("use").is_string()) {
            ready.push_back(items[at]);
        }
    }
    return usesOf(ready.dump(), {});
}

void writeKit(const fs::path& mod, const Names& names, const ItemUses& uses,
              const ItemLooks& looks) {
    const fs::path folder = mod / names.kit;
    fs::remove_all(folder);
    const auto write = [&](std::string_view name, std::string_view text) {
        writeText(folder / std::format("{}.luau", name), withNames(text, names));
    };
    write("define", courage::embedded::kItemDefine);
    write("items", courage::embedded::kModItems);
    write("item_uses", courage::embedded::kModItemUses);
    write("item_use", courage::embedded::kItemUse);
    write("link_motions", courage::embedded::kLinkMotions);
    std::string kit = withNames(courage::embedded::kItemKit, names);
    if (const auto shared = courage::sharedTextures(names.id, looks.overrides);
        !shared.module.empty()) {
        write(shared.module, shared.script);
        courage::startSharedTextures(kit, "function M.start(mod)\n",
                                     std::format("{}.{}", names.kit, shared.module));
    }
    writeText(mod / (names.kit + ".luau"), kit);
    std::string ready = "return {\n";
    for (const auto& [name, text] : uses) {
        write("use_" + name, text);
        ready += std::format("\t{} = require(\"{}.use_{}\"),\n", name, names.kit, name);
    }
    write("ready", ready + "}\n");
    for (const auto& [name, text] : scriptLibraries()) {
        if (std::ranges::find(kLibraries, name) != kLibraries.end()) {
            writeText(mod / std::format("{}.luau", name), text);
        }
    }
}

void writeLooks(const fs::path& mod, const json& before, const json& items,
                const ItemLooks& looks) {
    const fs::path assets = mod / "assets";
    for (const json& old : before) {
        const int number = old.at("number");
        fs::remove(assets / itemPicture(number));
        fs::remove(assets / "overrides/res/Object" / (itemArchive(number) + ".arc"));
    }
    for (const auto& [name, data] : looks.pictures) {
        writeFile(assets / name, data);
    }
    for (const auto& [name, data] : looks.overrides) {
        writeFile(assets / "overrides" / name, data);
    }
    writeText(assets / "items.json", gameItems(items.dump()));
}

}  // namespace

void createItemMod(const fs::path& mod, const std::string& name) {
    if (fs::exists(mod / "mod.json")) {
        fail("{} is a mod already", mod.string());
    }
    std::string id = lowered(name);
    std::ranges::replace_if(
        id, [](unsigned char letter) { return std::isalnum(letter) == 0; }, '-');
    writeText(mod / "mod.json", modJson({.id = id, .name = name}));
    writeText(mod / "main.luau", withNames(courage::embedded::kItemMain, Names(id)));
}

BuiltItems buildItems(const fs::path& mod) {
    courage::requireOwnFiles(mod);
    const Names names(courage::readMod(mod).id);
    BuiltItems out{.source = mod / (names.items + ".luau")};
    if (!fs::exists(out.source)) {
        writeText(out.source, withNames(courage::embedded::kItemStarter, names));
    }
    const json given = readItems(out.source, names);
    const fs::path built = mod / "assets/items.json";
    const json before = fs::exists(built) ? parseJson(readText(built)) : json::array();
    json items = json::array();
    for (const json& item : given) {
        items.push_back(completed(item, mod));
    }
    number(items, before, names.id);
    checkItems(items.dump());
    const ItemUses uses = readyUsesOf(given, items);
    const ItemLooks looks = itemLooks(items.dump(), mod);
    writeKit(mod, names, uses, looks);
    writeLooks(mod, before, items, looks);
    for (const json& item : items) {
        out.items.push_back({item.at("name"), item.at("number")});
    }
    return out;
}

}  // namespace stagekit
