#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "stagekit/plugin/formats.hpp"
#include "stagekit/plugin/game.hpp"
#include "stagekit/plugin/picture_format.hpp"

namespace stagekit {

enum class PluginState { Ready, NeedsConsent, Failed };

struct InstalledPlugin {
    std::string name;
    std::string title;
    std::string about;
    std::string version;
    std::filesystem::path library;
    PluginState state = PluginState::Failed;
    std::string problem;
    std::vector<std::string> games;
    bool bundled = false;
};

struct Loaded {
    Formats formats;
    Games games;
    ModelPicture drawer;
    std::vector<InstalledPlugin> plugins;
};

class PluginStore {
public:
    explicit PluginStore(std::filesystem::path bundled);
    PluginStore(std::filesystem::path folder, std::filesystem::path allowed);

    [[nodiscard]] std::vector<InstalledPlugin> list() const;
    void load(Loaded& loaded) const;
    void allow(const InstalledPlugin& plugin) const;

private:
    [[nodiscard]] bool isAllowed(const InstalledPlugin& plugin) const;
    void open(InstalledPlugin& plugin, Loaded& loaded) const;

    std::filesystem::path folder_;
    std::optional<std::filesystem::path> allowed_;
};

[[nodiscard]] std::filesystem::path pluginsFolder();
[[nodiscard]] PluginStore installedPlugins();
[[nodiscard]] std::shared_ptr<const Loaded> loadPlugins(const PluginStore& installed);
[[nodiscard]] std::string notUsed(const InstalledPlugin& plugin);

}  // namespace stagekit
