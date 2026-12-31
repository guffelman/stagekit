#include "courage/stage/mod.hpp"

#include <string_view>

#include "courage/embedded.hpp"
#include "courage/stage/check.hpp"
#include "game/stage_files.hpp"
#include "mod/shared_textures.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"

namespace stagekit {
namespace {

using courage::embedded::kModScript;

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
            entry.path().filename() != ".DS_Store" && !courage::isSharedTextures(name) &&
            !name.starts_with(std::format("{}/", kModStages))) {
            return false;
        }
    }
    return true;
}

void writeFiles(const ModInfo& mod, const Stage& stage, const std::filesystem::path& folder) {
    std::map<std::string, Bytes> overrides;
    for (auto& [name, data] : stage.build()) {
        writeFile(folder / kModStages / stage.name() / name, data);
        overrides[std::format("res/Stage/{}/{}", stage.name(), name)] = std::move(data);
    }
    std::string script(kModScript);
    if (const auto shared = courage::sharedTextures(mod.id, overrides); !shared.module.empty()) {
        writeText(folder / (shared.module + ".luau"), shared.script);
        courage::startSharedTextures(script, "function M:init()\n", shared.module);
    }
    replaceAll(script, "@id@", jsonText(mod.id));
    replaceAll(script, "@stage@", jsonText(stage.name()));
    replaceAll(script, "@title@", jsonText(stage.title()));
    writeText(folder / "main.luau", script);
    writeText(folder / "mod.json", modJson(mod));
}

}  // namespace

std::string modJson(const ModInfo& mod) {
    return std::format(R"({{
  "id": {},
  "name": {},
  "type": "luau",
  "entry": "main.luau",
  "version": {},
  "hostVersion": "{}",
  "engineVersion": "{}",
  "author": {},
  "desc": {}
}}
)",
                       jsonText(mod.id), jsonText(mod.name), jsonText(mod.version), kHostVersion,
                       kEngineVersion, jsonText(mod.author), jsonText(mod.description));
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

}  // namespace stagekit
