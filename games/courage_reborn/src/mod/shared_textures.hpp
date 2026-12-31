#pragma once

#include <map>
#include <string>
#include <string_view>

#include "courage/mod/mod.hpp"

namespace stagekit::courage {

struct SharedTextures {
    std::string module;
    std::string script;
};

[[nodiscard]] SharedTextures sharedTextures(const Mod& mod);
[[nodiscard]] SharedTextures sharedTextures(const std::string& id,
                                            const std::map<std::string, Bytes>& overrides);
[[nodiscard]] bool isSharedTextures(std::string_view file);
void startSharedTextures(std::string& script, std::string_view start, std::string_view module);

}  // namespace stagekit::courage
