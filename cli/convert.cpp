#include <algorithm>
#include <iostream>
#include <iterator>

#include "cli/tool_commands.hpp"
#include "games/built_in.hpp"
#include "stagekit/plugin/plugin_store.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::cli {
namespace {

void warnAbout(const std::vector<InstalledPlugin>& plugins) {
    for (const InstalledPlugin& plugin : plugins) {
        if (plugin.state == PluginState::NeedsConsent) {
            std::cerr << "not used: " << plugin.name << " waits for \"stagekit plugins allow "
                      << plugin.name << "\"\n";
        } else if (plugin.state == PluginState::Failed) {
            std::cerr << "not used: " << plugin.name << ", " << plugin.problem << '\n';
        }
    }
}

std::vector<std::string> optionsOf(const KnownFormat& known) {
    std::vector<std::string> out;
    for (const FormatOption& option : known.info.options) {
        out.push_back(option.name);
    }
    return out;
}

bool takes(const KnownFormat& known, const std::string& option) {
    const std::vector<std::string> names = optionsOf(known);
    return std::ranges::find(names, option) != names.end();
}

}  // namespace

int convert(const std::vector<std::string>& arguments) {
    Formats formats = builtInFormats();
    warnAbout(PluginStore(pluginsFolder()).load(formats));

    std::vector<std::string> names;
    for (const KnownFormat& known : formats.all()) {
        std::ranges::move(optionsOf(known), std::back_inserter(names));
    }
    const Options options(arguments, names);
    if (options.positional().size() != 2) {
        fail("name the file to convert and the file to make");
    }
    const std::string& source = options.positional()[0];
    const std::string& target = options.positional()[1];
    for (const auto& [name, value] : options.named()) {
        if (!takes(formats.reader(source), name) && !takes(formats.writer(target), name)) {
            fail("{} does nothing from {} to {}", name, source, target);
        }
    }
    const OptionValues values(options.named().begin(), options.named().end());
    for (const std::string& lost : formats.convert(source, target, values)) {
        std::cout << "lost: " << lost << '\n';
    }
    std::cout << "made " << target << '\n';
    return 0;
}

}  // namespace stagekit::cli
