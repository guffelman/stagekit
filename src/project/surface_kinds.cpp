#include "stagekit/stage/surface_kinds.hpp"

#include "project/surface_settings.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

using project::Table;

SurfaceKinds readKinds() {
    const toml::table file = toml::parse(embedded::kSurfaceKinds);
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

}  // namespace stagekit
