#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "stagekit/framework/mod.hpp"
#include "stagekit/project/extensions.hpp"

namespace stagekit::level {

class Project;

[[nodiscard]] std::vector<std::string> exportedStages(const std::filesystem::path& root);
[[nodiscard]] bool isBuilt(const std::filesystem::path& stage);
void writeBuilt(const std::filesystem::path& stage, const std::map<std::string, Bytes>& files);
void placeScripts(StageMod& stage, const std::filesystem::path& folder,
                  const Extensions& extensions, std::vector<ScriptPlace> placed);
[[nodiscard]] Mod readMod(const Project& project, const Extensions& extensions);

}  // namespace stagekit::level
