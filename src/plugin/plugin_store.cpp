#include "stagekit/plugin/plugin_store.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <nlohmann/json.hpp>

#include "stagekit/framework/plugin.hpp"
#include "stagekit/plugin/gltf_format.hpp"
#include "stagekit/plugin/open_plugin.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/process.hpp"
#include "stagekit/utility/sha256.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;
using Allowed = std::map<std::string, std::string>;

constexpr std::string_view kAllowedFile = "allowed.json";
constexpr std::string_view kBundled = "bundled";

#if defined(_WIN32)
constexpr std::string_view kPlatform = "windows";
constexpr std::string_view kEnding = ".dll";
#elif defined(__APPLE__)
constexpr std::string_view kPlatform = "macos";
constexpr std::string_view kEnding = ".dylib";
#else
constexpr std::string_view kPlatform = "linux";
constexpr std::string_view kEnding = ".so";
#endif

fs::path placeCalled(const char* variable) {
    const char* value = std::getenv(variable);
    return value != nullptr ? fs::path(value) : fs::path();
}

fs::path userData() {
#if defined(_WIN32)
    const fs::path data = placeCalled("LOCALAPPDATA");
#elif defined(__APPLE__)
    const fs::path data = placeCalled("HOME") / "Library/Application Support";
#else
    const fs::path chosen = placeCalled("XDG_DATA_HOME");
    const fs::path data = !chosen.empty() ? chosen : placeCalled("HOME") / ".local/share";
#endif
    if (!data.is_absolute()) {
        fail("there is no folder for your settings, plugins need one");
    }
    return data / "stagekit";
}

Allowed readAllowed(const fs::path& file) {
    if (!fs::exists(file)) {
        return {};
    }
    try {
        return parseJson(readText(file)).get<Allowed>();
    } catch (const nlohmann::json::exception&) {
        fail("{} is damaged, delete it and allow your plugins again", file.string());
    }
}

void readAbout(InstalledPlugin& plugin, const fs::path& folder, const fs::path& libraries) {
    try {
        const auto about = parseJson(readText(folder / kPluginFile));
        plugin.title = about.at("title").get<std::string>();
        plugin.about = about.value("about", std::string());
        plugin.version = about.at("version").get<std::string>();
        const std::string library = about.at("library").get<std::string>();
        if (library.empty() || library.find_first_of("/\\:") != std::string::npos) {
            fail("the library has to be a plain name, not {}", library);
        }
        plugin.library = libraries / (library + std::string(kEnding));
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not complete: {}", kPluginFile, error.what());
    }
    if (!fs::is_regular_file(plugin.library)) {
        fail("it has no library for this system, {} is missing", plugin.library.string());
    }
}

std::string keyOf(const InstalledPlugin& plugin) {
    return fs::canonical(plugin.library).generic_string();
}

}  // namespace

PluginStore::PluginStore(fs::path bundled) : folder_(std::move(bundled)) {}

PluginStore::PluginStore(fs::path folder, fs::path allowed)
    : folder_(std::move(folder)), allowed_(std::move(allowed)) {}

bool PluginStore::isAllowed(const InstalledPlugin& plugin) const {
    if (!allowed_) {
        return true;
    }
    const Allowed allowed = readAllowed(*allowed_);
    const auto known = allowed.find(keyOf(plugin));
    return known != allowed.end() && known->second == sha256(readFile(plugin.library));
}

std::vector<InstalledPlugin> PluginStore::list() const {
    std::vector<InstalledPlugin> out;
    if (!fs::is_directory(folder_)) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(folder_)) {
        std::error_code problem;
        const fs::file_status about = fs::status(entry.path() / kPluginFile, problem);
        if (about.type() == fs::file_type::not_found) {
            continue;
        }
        InstalledPlugin& plugin = out.emplace_back();
        plugin.name = entry.path().filename().string();
        plugin.bundled = !allowed_;
        try {
            readAbout(plugin, entry.path(),
                      plugin.bundled ? folder_.parent_path() : entry.path() / kPlatform);
            plugin.state = isAllowed(plugin) ? PluginState::Ready : PluginState::NeedsConsent;
        } catch (const std::exception& error) {
            plugin.problem = error.what();
        }
    }
    std::ranges::sort(out, {}, &InstalledPlugin::name);
    return out;
}

void PluginStore::open(InstalledPlugin& plugin, Loaded& loaded) const {
    const auto isBundled = [&](const InstalledPlugin& other) {
        return other.bundled && other.name == plugin.name;
    };
    if (!plugin.bundled && std::ranges::any_of(loaded.plugins, isBundled)) {
        fail("{} is built in already", plugin.title);
    }
    const IPlugin& code = openPlugin(plugin.library, {folder_ / plugin.name});
    const Games games = code.games();
    for (const auto& game : games) {
        if (game == nullptr) {
            fail("it gave a game that is not there");
        }
        if (!isFolderName(game->id())) {
            fail("{} cannot be the id of a game, use letters, numbers, - and _", game->id());
        }
        if (std::ranges::any_of(loaded.games,
                                [&](const auto& other) { return other->id() == game->id(); })) {
            fail("another plugin already brings {}", game->title());
        }
    }
    ModelPicture drawer = code.drawer();
    for (const auto& game : games) {
        plugin.games.push_back(game->id());
    }
    loaded.formats.add(code.formats());
    loaded.games.insert(loaded.games.end(), games.begin(), games.end());
    if (!loaded.drawer) {
        loaded.drawer = std::move(drawer);
    }
}

void PluginStore::load(Loaded& loaded) const {
    for (InstalledPlugin& plugin : list()) {
        try {
            if (plugin.state == PluginState::Ready && !isAllowed(plugin)) {
                plugin.state = PluginState::NeedsConsent;
            }
            if (plugin.state == PluginState::Ready) {
                open(plugin, loaded);
            }
        } catch (const std::exception& error) {
            plugin.state = PluginState::Failed;
            plugin.problem = error.what();
        }
        loaded.plugins.push_back(std::move(plugin));
    }
}

void PluginStore::allow(const InstalledPlugin& plugin) const {
    if (!allowed_) {
        return;
    }
    Allowed allowed = readAllowed(*allowed_);
    allowed[keyOf(plugin)] = sha256(readFile(plugin.library));
    fs::create_directories(allowed_->parent_path());
    replaceText(*allowed_, nlohmann::json(allowed).dump(2) + "\n");
}

fs::path pluginsFolder() {
    const fs::path chosen = placeCalled("STAGEKIT_PLUGINS");
    return !chosen.empty() ? fs::absolute(chosen) : userData() / "plugins";
}

PluginStore installedPlugins() { return {pluginsFolder(), userData() / kAllowedFile}; }

std::shared_ptr<const Loaded> loadPlugins(const PluginStore& installed) {
    const auto out = std::make_shared<Loaded>();
    const auto draw = [loaded = out.get()](const Asset& asset, const OptionValues& options) {
        if (!loaded->drawer) {
            fail("no plugin can draw a model");
        }
        return loaded->drawer(asset, options);
    };
    out->formats.add({gltfFormat(), pictureFormat(draw)});
    PluginStore(programFolder() / kBundled).load(*out);
    installed.load(*out);
    return out;
}

std::string notUsed(const InstalledPlugin& plugin) {
    switch (plugin.state) {
        case PluginState::Ready: return {};
        case PluginState::NeedsConsent:
            return plugin.name + " waits for \"stagekit plugins allow " + plugin.name + "\"";
        case PluginState::Failed: return plugin.name + ", " + plugin.problem;
    }
    return {};
}

}  // namespace stagekit
