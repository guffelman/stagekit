#include "stagekit/plugin/plugin_store.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <nlohmann/json.hpp>

#include "stagekit/framework/plugin.hpp"
#include "stagekit/plugin/open_plugin.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/sha256.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;
using Allowed = std::map<std::string, std::string>;

constexpr std::string_view kAllowedFile = "allowed.json";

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
    return placeCalled("LOCALAPPDATA");
#elif defined(__APPLE__)
    return placeCalled("HOME") / "Library/Application Support";
#else
    const fs::path data = placeCalled("XDG_DATA_HOME");
    return !data.empty() ? data : placeCalled("HOME") / ".local/share";
#endif
}

Allowed readAllowed(const fs::path& folder) {
    const fs::path file = folder / kAllowedFile;
    if (!fs::exists(file)) {
        return {};
    }
    try {
        return nlohmann::json::parse(readText(file)).get<Allowed>();
    } catch (const nlohmann::json::exception&) {
        fail("{} is damaged, delete it and allow your plugins again", file.string());
    }
}

void readAbout(InstalledPlugin& plugin, const fs::path& folder) {
    try {
        const auto about = nlohmann::json::parse(readText(folder / kPluginFile));
        plugin.title = about.at("title").get<std::string>();
        plugin.version = about.at("version").get<std::string>();
        const std::string library = about.at("library").get<std::string>();
        if (library.empty() || library.find_first_of("/\\:") != std::string::npos) {
            fail("the library has to be a plain name, not {}", library);
        }
        plugin.library = folder / kPlatform / (library + std::string(kEnding));
    } catch (const nlohmann::json::exception& error) {
        fail("{} is not complete: {}", kPluginFile, error.what());
    }
    if (!fs::is_regular_file(plugin.library)) {
        fail("it has no library for this system, {} is missing", plugin.library.string());
    }
}

bool isAllowed(const InstalledPlugin& plugin, const fs::path& folder) {
    const Allowed allowed = readAllowed(folder);
    const auto known = allowed.find(plugin.name);
    return known != allowed.end() && known->second == sha256(readFile(plugin.library));
}

}  // namespace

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
        try {
            readAbout(plugin, entry.path());
            plugin.state =
                isAllowed(plugin, folder_) ? PluginState::Ready : PluginState::NeedsConsent;
        } catch (const std::exception& error) {
            plugin.problem = error.what();
        }
    }
    std::ranges::sort(out, {}, &InstalledPlugin::name);
    return out;
}

std::vector<InstalledPlugin> PluginStore::load(Formats& formats) const {
    std::vector<InstalledPlugin> out = list();
    for (InstalledPlugin& plugin : out) {
        if (plugin.state != PluginState::Ready) {
            continue;
        }
        try {
            if (isAllowed(plugin, folder_)) {
                formats.add(openPlugin(plugin.library, {folder_ / plugin.name}).formats());
            } else {
                plugin.state = PluginState::NeedsConsent;
            }
        } catch (const std::exception& error) {
            plugin.state = PluginState::Failed;
            plugin.problem = error.what();
        }
    }
    return out;
}

void PluginStore::allow(const InstalledPlugin& plugin) const {
    Allowed allowed = readAllowed(folder_);
    allowed[plugin.name] = sha256(readFile(plugin.library));
    replaceText(folder_ / kAllowedFile, nlohmann::json(allowed).dump(2) + "\n");
}

fs::path pluginsFolder() {
    const fs::path chosen = placeCalled("STAGEKIT_PLUGINS");
    return !chosen.empty() ? chosen : userData() / "stagekit/plugins";
}

}  // namespace stagekit
