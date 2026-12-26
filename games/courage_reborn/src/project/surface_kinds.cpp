#include "courage/stage/surface_kinds.hpp"

#include <cctype>
#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "project/surface_settings.hpp"

namespace stagekit {
namespace {

using project::Table;

SurfaceKinds readKinds() {
    const toml::table file = toml::parse(courage::embedded::kSurfaceKinds);
    const Table root = Table::from(file, "surface_kinds.toml");
    const Table titles = root.child("titles");
    const Table steps = root.child("steps");
    SurfaceKinds out;
    for (const auto& [key, value] : root.child("surfaces").data()) {
        const std::string name(key.str());
        out.kinds[name] = {titles.text(name.c_str()),
                           project::readSurface(Table::from(value, name), {})};
    }
    for (const auto& [key, value] : steps.data()) {
        out.steps[std::string(key.str())] = value.value_or(0U);
    }
    return out;
}

}  // namespace

const SurfaceKinds& SurfaceKinds::known() {
    static const SurfaceKinds kKinds = readKinds();
    return kKinds;
}

std::string surfaceTitles() {
    nlohmann::json surfaces = nlohmann::json::object();
    for (const auto& [name, kind] : SurfaceKinds::known().kinds) {
        surfaces[name] = kind.title;
    }
    nlohmann::json steps = nlohmann::json::object();
    for (const auto& [name, material] : SurfaceKinds::known().steps) {
        std::string title = name;
        title.front() = static_cast<char>(std::toupper(title.front()));
        steps[name] = title;
    }
    return nlohmann::json{{"surfaces", surfaces}, {"steps", steps}}.dump();
}

}  // namespace stagekit
