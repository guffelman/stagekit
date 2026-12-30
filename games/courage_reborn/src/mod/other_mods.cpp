#include "mod/other_mods.hpp"

#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

#include "stagekit/formats/zip.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::courage {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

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
    const json list = json::parse(readText(file), nullptr, false);
    if (!list.is_array()) {
        return;
    }
    for (const json& one : list) {
        if (one.is_object() && one.contains("number")) {
            out.push_back(std::format("{} number {}", kind, one.at("number").dump()));
        }
    }
}

}  // namespace

ModInfo readMod(const fs::path& folder) {
    const fs::path about = folder / "mod.json";
    if (!fs::is_regular_file(about)) {
        fail("{} is not a mod, it has no mod.json", folder.string());
    }
    const json in = json::parse(readText(about), nullptr, false);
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
        } else if (entry->is_regular_file()) {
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
    return out;
}

void packMod(const fs::path& folder, const fs::path& file) {
    (void)readMod(folder);
    std::map<std::string, Bytes> files;
    for (const fs::path& name : modFiles(folder)) {
        files.emplace(name.generic_string(), readFile(folder / name));
    }
    replaceFile(file, writeZip(files));
}

void copyMod(const fs::path& folder, const fs::path& mods) {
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
