#include "mod/other_mods.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

#include "courage/game/game_data.hpp"
#include "game/links.hpp"
#include "game/stage_files.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/formats/zip.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::size_t kSaveSlotAt = 9;

bool isSkipped(const fs::path& path) {
    const std::string name = path.filename().string();
    return name.starts_with('.') || name == "node_modules";
}

bool isFileName(std::string_view id) {
    return id != "." && id != ".." && id.find_first_of("/\\:") == id.npos;
}

void claimFiles(const fs::path& folder, std::vector<std::string>& out) {
    if (!fs::is_directory(folder)) {
        return;
    }
    for (const fs::path& file : modFiles(folder)) {
        out.push_back(file.generic_string());
    }
}

void claimNumbers(const fs::path& file, std::string_view kind, std::vector<std::string>& out) {
    if (!fs::is_regular_file(file)) {
        return;
    }
    const json list = parseJson(readText(file), DamagedJson::IsDiscarded);
    if (!list.is_array()) {
        return;
    }
    for (const json& one : list) {
        if (one.is_object() && one.contains("number")) {
            out.push_back(std::format("{} number {}", kind, one.at("number").dump()));
        }
    }
}

std::optional<unsigned> ownSaveSlot(const fs::path& stage) {
    const fs::path file = stage / kStageFile;
    if (!fs::is_regular_file(file)) {
        return std::nullopt;
    }
    try {
        const Archive archive = Archive::read(readFile(file));
        const Bytes* layout = archive.find("stage.dzs");
        if (layout == nullptr) {
            return std::nullopt;
        }
        const auto nodes = readNodes(*layout);
        const auto settings = std::ranges::find(nodes, "STAG", &LayoutNode::tag);
        if (settings == nodes.end()) {
            return std::nullopt;
        }
        const unsigned slot =
            Reader(*layout).at<std::uint8_t>(settings->offset + kSaveSlotAt) >> 1U;
        const bool isOwn = std::ranges::find(kFreeSaveSlots, slot) != kFreeSaveSlots.end();
        return isOwn ? std::optional(slot) : std::nullopt;
    } catch (const Error& error) {
        fail("{} is damaged: {}", file.string(), error.what());
    }
}

void claimSaveSlots(const fs::path& mod, std::vector<std::string>& out) {
    for (const fs::path& stage : modStages(mod)) {
        if (const auto slot = ownSaveSlot(stage)) {
            out.push_back(std::format("save slot {} for chests and switches", *slot));
        }
    }
}

bool isInside(const fs::path& path, const fs::path& folder) {
    for (fs::path at = fs::weakly_canonical(path); at.has_relative_path(); at = at.parent_path()) {
        if (fs::exists(at) && fs::equivalent(at, folder)) {
            return true;
        }
    }
    return false;
}

}  // namespace

void requireOwnFiles(const fs::path& mod) {
    requireNoLinkTo(mod.parent_path(), mod);
    if (!fs::is_directory(mod)) {
        return;
    }
    for (auto entry = fs::recursive_directory_iterator(mod);
         entry != fs::recursive_directory_iterator(); ++entry) {
        if (isSkipped(entry->path())) {
            entry.disable_recursion_pending();
        } else {
            requireNoLinkTo(entry->path().parent_path(), entry->path());
        }
    }
}

ModInfo readMod(const fs::path& folder) {
    const fs::path about = folder / "mod.json";
    if (!fs::is_regular_file(about)) {
        fail("{} is not a mod, it has no mod.json", folder.string());
    }
    const json in = parseJson(readText(about), DamagedJson::IsDiscarded);
    const auto id = in.is_object() ? in.find("id") : in.end();
    if (id == in.end() || !id->is_string() || id->get<std::string>().empty()) {
        fail("{} does not name the mod", about.string());
    }
    ModInfo out{.id = id->get<std::string>()};
    if (!isFileName(out.id)) {
        fail("{} has the id \"{}\", which cannot be a file name", about.string(), out.id);
    }
    out.name = in.value("name", out.id);
    out.version = in.value("version", out.version);
    out.author = in.value("author", out.author);
    return out;
}

std::vector<fs::path> modFiles(const fs::path& folder) {
    std::vector<fs::path> out;
    for (auto entry = fs::recursive_directory_iterator(folder);
         entry != fs::recursive_directory_iterator(); ++entry) {
        if (isSkipped(entry->path())) {
            entry.disable_recursion_pending();
        } else if (entry->is_regular_file() && !entry->is_symlink()) {
            out.push_back(entry->path().lexically_relative(folder));
        }
    }
    return out;
}

std::vector<std::string> modClaims(const fs::path& folder) {
    std::vector<std::string> out;
    const fs::path assets = folder / "assets";
    claimFiles(assets / "overrides", out);
    claimNumbers(assets / "items.json", "item", out);
    claimNumbers(assets / "missions.json", "mission", out);
    claimSaveSlots(folder, out);
    return out;
}

void packMod(const fs::path& folder, const fs::path& file) {
    (void)readMod(folder);
    if (isInside(fs::absolute(file).parent_path(), folder)) {
        fail("{} is inside the mod, choose a place outside {}", file.string(), folder.string());
    }
    requireOwnFiles(folder);
    std::map<std::string, Bytes> files;
    for (const fs::path& name : modFiles(folder)) {
        files.emplace(name.generic_string(), readFile(folder / name));
    }
    replaceFile(file, writeZip(files));
}

void copyMod(const fs::path& folder, const fs::path& mods) {
    requireOwnFiles(folder);
    const fs::path target = safePath(mods, readMod(folder).id);
    if (fs::exists(target)) {
        fail("two mods are called {}", target.filename().string());
    }
    for (const fs::path& file : modFiles(folder)) {
        fs::create_directories((target / file).parent_path());
        fs::copy_file(folder / file, target / file);
    }
}

}  // namespace stagekit::courage
