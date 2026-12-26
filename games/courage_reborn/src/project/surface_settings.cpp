#include "project/surface_settings.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace stagekit::project {
namespace {

const std::map<std::string, PassFlag, std::less<>> kPassFlags{
    {"object", PassFlag::Object},       {"camera", PassFlag::Camera},
    {"link", PassFlag::Link},           {"arrow", PassFlag::Arrow},
    {"boomerang", PassFlag::Boomerang}, {"rope", PassFlag::Rope},
    {"shadow", PassFlag::Shadow},       {"bomb", PassFlag::Bomb}};

constexpr std::array<std::pair<const char*, SurfaceFlag>, 3> kFlags{
    {{"hookshot", SurfaceFlag::Hookshot},
     {"monkey_bars", SurfaceFlag::MonkeyBars},
     {"no_horse", SurfaceFlag::NoHorse}}};

constexpr unsigned kDefaultMaterial = 5;

Surface withPasses(Surface surface, const Table& table) {
    const toml::array* const list = table.list("through");
    if (list == nullptr) {
        return surface;
    }
    for (const toml::node& item : *list) {
        const std::string name = item.value_exact<std::string>().value_or("?");
        const auto found = kPassFlags.find(name);
        if (found == kPassFlags.end()) {
            fail("{}: unknown through value '{}'", table.where(), name);
        }
        surface = surface.withPass(found->second);
    }
    return surface;
}

}  // namespace

Surface readSurface(const Table& table, const std::map<std::string, unsigned>& exits) {
    table.allowOnly({"exit", "material", "variant", "ground", "wall", "special", "magnet", "camera",
                     "sound", "hookshot", "monkey_bars", "no_horse", "water", "through"});
    try {
        Surface surface = Surface{}
                              .withMaterial(table.number("material", kDefaultMaterial),
                                            table.number("variant", 0))
                              .withGround(table.number("ground", 0))
                              .withWall(table.number("wall", 0))
                              .withSpecial(table.number("special", 0))
                              .withMagnet(table.number("magnet", 0))
                              .withCamera(table.number("camera", 0xFF));
        if (table.has("exit")) {
            const auto found = exits.find(table.text("exit"));
            if (found == exits.end()) {
                fail("there is no [exits.{}]", table.text("exit"));
            }
            surface = surface.withExit(found->second);
        }
        for (const auto& [name, flag] : kFlags) {
            if (table.flag(name)) {
                surface = surface.withFlag(flag);
            }
        }
        if (table.flag("water")) {
            surface = surface.asWater();
        }
        return withPasses(surface, table);
    } catch (const Error& error) {
        fail("{}: {}", table.where(), error.what());
    }
}

std::optional<Footstep> readFootstep(const Table& table, const std::vector<Footstep>& known) {
    if (!table.has("sound")) {
        return std::nullopt;
    }
    const Footstep step{table.number("material", kDefaultMaterial), table.number("variant", 0),
                        table.number("sound", 0)};
    const auto clash = std::ranges::find_if(known, [&](const Footstep& other) {
        return other.material == step.material && other.variant == step.variant &&
               other.sound != step.sound;
    });
    if (clash != known.end()) {
        fail("{}: material {} variant {} already has sound {}, use another variant", table.where(),
             step.material, step.variant, clash->sound);
    }
    return step;
}

}  // namespace stagekit::project
