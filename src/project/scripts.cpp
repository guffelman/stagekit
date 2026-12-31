#include "stagekit/project/scripts.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <tuple>

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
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
        return std::tuple(place.script, place.position.x, place.position.y, place.position.z,
                          place.actor, place.room);
    });
}

fs::path scriptFile(const fs::path& folder, std::string_view name) {
    return safePath(folder / "scripts", std::string(name) + ".luau");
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

}  // namespace stagekit
