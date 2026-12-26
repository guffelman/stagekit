#include "stagekit/level/scripts.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <optional>
#include <tuple>

#include "stagekit/framework/features.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit::level {
namespace {

namespace fs = std::filesystem;

void createOnce(const fs::path& file, std::string_view text) {
    if (!fs::exists(file)) {
        fs::create_directories(file.parent_path());
        writeText(file, text);
    }
}

std::string pickName(const std::string& title,
                     const std::function<bool(const std::string&)>& fits) {
    const std::string base = plainName(title, "script");
    std::string name = base;
    for (int number = 2; name == kStageScript || !fits(name); ++number) {
        name = std::format("{}_{}", base, number);
    }
    return name;
}

}  // namespace

void sortPlaces(std::vector<ScriptPlace>& places) {
    std::ranges::stable_sort(places, {}, [](const ScriptPlace& place) {
        return std::tuple(place.script, place.position.x, place.position.y, place.position.z);
    });
}

fs::path scriptFile(const fs::path& folder, std::string_view name) {
    return safePath(folder / "scripts", std::string(name) + ".luau");
}

fs::path pluginFolder(const fs::path& root, std::string_view plugin) {
    return safePath(root / kPlugins, std::string(plugin));
}

fs::path extensionFolder(const fs::path& root, std::string_view name) {
    const fs::path installed = pluginFolder(root, name);
    return fs::is_directory(installed) ? installed : findFeature(name).value_or(installed);
}

bool isFromPlugin(std::string_view script) { return script.find('/') != std::string_view::npos; }

fs::path placedScript(const fs::path& stage, std::string_view script) {
    if (!isFromPlugin(script)) {
        return scriptFile(stage, script);
    }
    const std::size_t split = script.find('/');
    return scriptFile(extensionFolder(stage.parent_path(), script.substr(0, split)),
                      script.substr(split + 1));
}

ReadModule moduleReader(const fs::path& root) {
    return [root](const std::string& name) -> std::optional<std::string> {
        const fs::path file = placedScript(root / kPlugins, name);
        if (!fs::is_regular_file(file)) {
            return std::nullopt;
        }
        return readText(file);
    };
}

std::vector<std::string> scriptsIn(const fs::path& folder) {
    std::vector<std::string> out;
    if (!fs::is_directory(folder / "scripts")) {
        return out;
    }
    for (const auto& entry : fs::directory_iterator(folder / "scripts")) {
        if (entry.path().extension() == ".luau") {
            out.push_back(entry.path().stem().string());
        }
    }
    std::ranges::sort(out);
    return out;
}

std::map<std::string, std::string> readScripts(const fs::path& folder) {
    std::map<std::string, std::string> out;
    for (const std::string& name : scriptsIn(folder)) {
        out[name] = readText(scriptFile(folder, name));
    }
    return out;
}

std::string createScript(const fs::path& folder, const std::string& title, std::string_view text) {
    const std::string name = pickName(
        title, [&](const std::string& tried) { return !fs::exists(scriptFile(folder, tried)); });
    createOnce(scriptFile(folder, name), text);
    return name;
}

std::string shareScript(const fs::path& folder, const std::string& title, std::string_view text) {
    const std::string name = pickName(title, [&](const std::string& tried) {
        const fs::path file = scriptFile(folder, tried);
        return !fs::exists(file) || readText(file) == text;
    });
    createOnce(scriptFile(folder, name), text);
    return name;
}

void createStageScript(const fs::path& folder, std::string_view text) {
    createOnce(scriptFile(folder, kStageScript), text);
}

void createNamedScript(const fs::path& folder, const std::string& name, std::string_view text) {
    createOnce(scriptFile(folder, name), text);
}

}  // namespace stagekit::level
