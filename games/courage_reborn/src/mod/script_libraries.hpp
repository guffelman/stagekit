#pragma once

#include <span>
#include <string_view>

namespace stagekit {

struct ScriptLibrary {
    std::string_view name;
    std::string_view text;
};

[[nodiscard]] std::span<const ScriptLibrary> scriptLibraries();

}  // namespace stagekit
