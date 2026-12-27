#include <algorithm>
#include <format>
#include <iostream>

#include "cli/tool_commands.hpp"
#include "stagekit/plugin/plugin_store.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::cli {
namespace {

std::string joined(const std::vector<std::string>& endings) {
    std::string out;
    for (const std::string& ending : endings) {
        out += (out.empty() ? "" : ", ") + ending;
    }
    return out.empty() ? "nothing" : out;
}

std::string stateOf(const InstalledPlugin& plugin) {
    switch (plugin.state) {
        case PluginState::Ready: return plugin.bundled ? "built in" : "ready";
        case PluginState::NeedsConsent: return "waits for your yes";
        case PluginState::Failed: return "does not work: " + plugin.problem;
    }
    return {};
}

int show(const PluginStore& store) {
    const auto loaded = loadPlugins(store);
    std::cout << "plugins are in " << pluginsFolder().string() << '\n';
    for (const InstalledPlugin& plugin : loaded->plugins) {
        std::cout << std::format("  {}  {} {}  {}\n", plugin.name, plugin.title, plugin.version,
                                 stateOf(plugin));
    }
    for (const auto& game : loaded->games) {
        std::cout << std::format("  game: {}\n", game->title());
    }
    for (const KnownFormat& known : loaded->formats.all()) {
        const FormatInfo& info = known.info;
        std::cout << std::format("  {}: reads {}, writes {}\n", info.title, joined(info.reads),
                                 joined(info.writes));
        for (const FormatOption& option : info.options) {
            std::cout << std::format("      {} {}\n", option.name, option.help);
        }
    }
    return 0;
}

int allow(const PluginStore& store, const std::string& name) {
    const std::vector<InstalledPlugin> plugins = store.list();
    const auto found = std::ranges::find(plugins, name, &InstalledPlugin::name);
    if (found == plugins.end()) {
        fail("there is no plugin {} in {}", name, pluginsFolder().string());
    }
    if (found->state == PluginState::Failed) {
        fail("{} {}", name, stateOf(*found));
    }
    store.allow(*found);
    std::cout << std::format("{} may now run its own code on this computer, from {}\n",
                             found->title, found->library.string());
    return 0;
}

}  // namespace

int plugins(const std::vector<std::string>& arguments) {
    const PluginStore store = installedPlugins();
    if (arguments.empty()) {
        return show(store);
    }
    if (arguments.size() != 2 || arguments[0] != "allow") {
        fail("use \"stagekit plugins\" or \"stagekit plugins allow NAME\"");
    }
    return allow(store, arguments[1]);
}

}  // namespace stagekit::cli
