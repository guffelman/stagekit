#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

inline constexpr std::string_view kPluginFile = "plugin.json";
inline constexpr std::string_view kFeatureFile = "feature.json";
inline constexpr std::string_view kSystemScript = "system";

struct PluginNeed {
    std::string name;
    std::string address;
    bool operator==(const PluginNeed&) const = default;
};

struct Plugin {
    std::string name;
    std::string title;
    std::string about;
    std::string version;
    std::string author;
    std::vector<PluginNeed> needs;
    std::vector<std::string> libraries;
    std::vector<std::string> games;
    bool operator==(const Plugin&) const = default;
};

[[nodiscard]] bool worksWith(const Plugin& plugin, std::string_view game);
[[nodiscard]] Plugin readPlugin(const std::filesystem::path& folder);
[[nodiscard]] std::map<std::string, Bytes> readLibraries(const std::filesystem::path& folder,
                                                         const Plugin& plugin);

}  // namespace stagekit
