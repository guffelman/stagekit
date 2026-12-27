#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "stagekit/plugin/format.hpp"
#include "stagekit/plugin/game.hpp"
#include "stagekit/plugin/picture_format.hpp"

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
    [[nodiscard]] virtual Games games() const { return {}; }
    [[nodiscard]] virtual ModelPicture drawer() const { return {}; }
};

}  // namespace stagekit
