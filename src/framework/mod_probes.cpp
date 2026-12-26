#include "framework/mod_probes.hpp"

#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "stagekit/formats/archive.hpp"
#include "stagekit/stage/light_probes.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

double rounded(float value) { return std::round(static_cast<double>(value) * 1000) / 1000; }

json toJson(const ProbeGrid& grid) {
    json rows = json::array();
    for (const auto& [position, light, lamps] : grid.probes) {
        for (const float value :
             {position.x, position.y, position.z, light.x, light.y, light.z, lamps}) {
            rows.push_back(rounded(value));
        }
    }
    const auto& [red, green, blue] = grid.shade;
    return {{"spacing", grid.spacing},
            {"shade", {red, green, blue}},
            {"ambient", grid.ambient},
            {"ground", grid.groundLight},
            {"probes", std::move(rows)}};
}

}  // namespace

std::string lightProbes(const Mod& mod) {
    json out;
    for (const StageMod& stage : mod.stages) {
        for (const auto& [path, data] : stage.overrides) {
            const std::string file = std::filesystem::path(path).filename().string();
            if (!file.starts_with('R') || !file.ends_with(".arc")) {
                continue;
            }
            const Archive archive = Archive::read(data);
            if (const Bytes* probes = archive.find(std::string(kProbesFile))) {
                out[stage.stage][std::to_string(std::stoi(file.substr(1)))] =
                    toJson(ProbeGrid::read(*probes));
            }
        }
    }
    return out.is_null() ? "" : out.dump();
}

}  // namespace stagekit
