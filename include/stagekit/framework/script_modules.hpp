#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace stagekit {

struct Mod;

using ScriptTexts = std::map<std::string, std::string>;
using ReadModule = std::function<std::optional<std::string>(const std::string& name)>;

[[nodiscard]] std::set<std::string> sharedModules(const std::string& script);
[[nodiscard]] ScriptTexts gatherModules(std::vector<std::string> scripts, const ReadModule& read);
[[nodiscard]] std::string cueList(const std::set<std::string>& cues);
void addModules(Mod& mod, const ReadModule& read);
[[nodiscard]] std::string withModulesFrom(const std::string& script, std::string_view folder);

}  // namespace stagekit
