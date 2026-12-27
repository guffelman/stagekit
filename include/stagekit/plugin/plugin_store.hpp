#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "stagekit/plugin/formats.hpp"

namespace stagekit {

enum class PluginState { Ready, NeedsConsent, Failed };

struct InstalledPlugin {
    std::string name;
    std::string title;
    std::string version;
    std::filesystem::path library;
    PluginState state = PluginState::Failed;
    std::string problem;
};

class PluginStore {
public:
    explicit PluginStore(std::filesystem::path folder) : folder_(std::move(folder)) {}

    [[nodiscard]] std::vector<InstalledPlugin> list() const;
    [[nodiscard]] std::vector<InstalledPlugin> load(Formats& formats) const;
    void allow(const InstalledPlugin& plugin) const;

private:
    std::filesystem::path folder_;
};

[[nodiscard]] std::filesystem::path pluginsFolder();

}  // namespace stagekit
