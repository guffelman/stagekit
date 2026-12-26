#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace stagekit {

inline constexpr std::string_view kPluginFile = "plugin.json";
inline constexpr std::string_view kSystemScript = "system";

struct Plugin {
    std::string name;
    std::string title;
    std::string about;
    std::string version;
    std::string author;
    bool operator==(const Plugin&) const = default;
};

[[nodiscard]] Plugin readPlugin(const std::filesystem::path& folder);

}  // namespace stagekit
