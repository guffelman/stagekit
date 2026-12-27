#pragma once

#include <filesystem>
#include <string_view>

#include "stagekit/plugin/plugin.hpp"

namespace stagekit {

[[nodiscard]] std::string_view hostStamp();
[[nodiscard]] const IPlugin& openPlugin(const std::filesystem::path& library,
                                        const PluginHost& host);

}  // namespace stagekit
