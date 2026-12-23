#include "stagekit/stage/mod.hpp"

#include <iostream>
#include <string_view>

#include "stagekit/stage/check.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"
#include "utility/text.hpp"

namespace stagekit {
namespace {

using embedded::kModScript;

void checkText(std::string_view text) {
    for (const char letter : text) {
        if (letter < 0x20 || letter > 0x7E) {
            fail("'{}' must be plain text", text);
        }
    }
}

bool isBuiltMod(const std::filesystem::path& folder) {
    const std::filesystem::path script = folder / "main.luau";
    if (!std::filesystem::is_regular_file(folder / "mod.json") ||
        !std::filesystem::is_regular_file(script) ||
        !readText(script).starts_with(kModScript.substr(0, kModScript.find('@')))) {
        return false;
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        const std::string name = entry.path().lexically_relative(folder).generic_string();
        if (entry.is_regular_file() && name != "main.luau" && name != "mod.json" &&
            entry.path().filename() != ".DS_Store" &&
            !name.starts_with("assets/overrides/res/Stage/")) {
            return false;
        }
    }
    return true;
}

void writeFiles(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder) {
    for (const auto& [name, data] : stage.build()) {
        writeFile(folder / "assets/overrides/res/Stage" / stage.name() / name, data);
    }
    std::string script(kModScript);
    replaceAll(script, "@id@", jsonText(mod.id));
    replaceAll(script, "@stage@", jsonText(stage.name()));
    replaceAll(script, "@title@", jsonText(stage.title()));
    writeText(folder / "main.luau", script);
    writeText(folder / "mod.json", modJson(mod));
}

void printSummary(const Stage& stage) {
    for (const Room& room : stage.rooms()) {
        std::size_t triangles = 0;
        for (const ModelBatch& batch : room.models()) {
            triangles += batch.model().triangleCount();
        }
        std::cout << stage.name() << " room " << room.id() << ": " << triangles << " drawn, "
                  << room.collision().triangles.size() << " solid, " << room.actors().size()
                  << " actors\n";
    }
}

}  // namespace

std::string modJson(const ModInfo& mod) {
    return std::format(R"({{
  "id": {},
  "name": {},
  "type": "luau",
  "entry": "main.luau",
  "version": {},
  "hostVersion": "0.3.0",
  "engineVersion": "1.0.0",
  "author": {},
  "desc": {}
}}
)",
                       jsonText(mod.id), jsonText(mod.name), jsonText(mod.version),
                       jsonText(mod.author), jsonText(mod.description));
}

void writeMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder) {
    for (const std::string& text :
         {mod.id, stage.title(), mod.name, mod.description, mod.version, mod.author}) {
        checkText(text);
    }
    const std::filesystem::path target = std::filesystem::absolute(folder).lexically_normal();
    if (std::filesystem::exists(target) && !isBuiltMod(target)) {
        fail("{} exists and holds files that stagekit did not build", folder.string());
    }
    std::filesystem::create_directories(target.parent_path());
    const TemporaryFolder work(target.parent_path());
    writeFiles(mod, stage, work.path() / "mod");
    (void)checkMod(work.path() / "mod");
    std::filesystem::remove_all(target);
    std::filesystem::rename(work.path() / "mod", target);
}

bool buildMod(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder,
              const GameData* game) {
    const std::vector<std::string> problems = stage.problems(game);
    for (const std::string& problem : problems) {
        std::cerr << stage.name() << ": " << problem << '\n';
    }
    if (!problems.empty()) {
        return false;
    }
    writeMod(mod, stage, folder);
    printSummary(stage);
    std::cout << "built " << folder.string() << '\n';
    return true;
}

}  // namespace stagekit
