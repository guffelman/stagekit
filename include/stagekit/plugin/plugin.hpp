#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "stagekit/plugin/format.hpp"

namespace stagekit {

struct PluginHost {
    std::filesystem::path folder;
};

struct PluginInfo {
    std::string name;
    std::string title;
    std::string version;
};

class IPlugin {
public:
    virtual ~IPlugin() = default;

    [[nodiscard]] virtual PluginInfo info() const = 0;
    [[nodiscard]] virtual std::vector<std::shared_ptr<const IFormat>> formats() const { return {}; }
};

}  // namespace stagekit
