#include "mod/shared_textures.hpp"

#include <format>
#include <map>
#include <ranges>

#include "courage/embedded.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit::courage {
namespace {

constexpr std::string_view kModel = ".bmd";
constexpr std::string_view kModule = "shared_textures_";
constexpr std::string_view kScript = ".luau";
constexpr std::size_t kHashDigits = 16;
constexpr std::string_view kNoModels = "local MODELS = {}";

using Models = std::map<std::string, std::uint64_t>;

void addModels(Models& out, const std::map<std::string, Bytes>& overrides) {
    for (const auto& [path, data] : overrides) {
        if (!path.ends_with(".arc")) {
            continue;
        }
        const Archive archive = Archive::read(data);
        for (const auto& [folder, files] : archive.folders()) {
            for (const std::string& file : std::views::keys(files)) {
                if (file.ends_with(kModel) &&
                    archive.find(file.substr(0, file.size() - kModel.size()) + ".tex.json")) {
                    out[std::format("{}/{}/{}", path, folder, file)] = xxHash64(data);
                }
            }
        }
    }
}

SharedTextures scriptFor(const std::string& id, const Models& models) {
    if (models.empty()) {
        return {};
    }
    std::string rows;
    std::string version = id;
    for (const auto& [model, hash] : models) {
        rows += std::format("\t{},\n", jsonText(model));
        version += std::format("{}{:016x}", model, hash);
    }
    std::string script(embedded::kSharedTextures);
    replaceAll(script, kNoModels, std::format("local MODELS = {{\n{}}}", rows));
    version += script;
    return {std::format("{}{:016x}", kModule, xxHash64(Bytes(version.begin(), version.end()))),
            script};
}

}  // namespace

SharedTextures sharedTextures(const Mod& mod) {
    Models models;
    addModels(models, mod.overrides);
    for (const StageMod& stage : mod.stages) {
        addModels(models, stage.overrides);
    }
    return scriptFor(mod.info.id, models);
}

SharedTextures sharedTextures(const std::string& id,
                              const std::map<std::string, Bytes>& overrides) {
    Models models;
    addModels(models, overrides);
    return scriptFor(id, models);
}

bool isSharedTextures(std::string_view file) {
    return file.size() == kModule.size() + kHashDigits + kScript.size() &&
           file.starts_with(kModule) && file.ends_with(kScript) &&
           file.substr(kModule.size(), kHashDigits).find_first_not_of("0123456789abcdef") ==
               std::string_view::npos;
}

void startSharedTextures(std::string& script, std::string_view start, std::string_view module) {
    replaceAll(script, start, std::format("{}\trequire(\"{}\")()\n", start, module));
}

}  // namespace stagekit::courage
