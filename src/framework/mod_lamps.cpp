#include "framework/mod_lamps.hpp"

#include <filesystem>
#include <nlohmann/json.hpp>

#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/stage/lamp.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::size_t kShapeAt = 0x0C;
constexpr std::size_t kLookAt = 0x1C;

json lampRow(const Reader& record, const Reader& color) {
    const auto number = [&](std::size_t at) { return record.at<float>(at); };
    const auto byte = [](const Reader& from, std::size_t at) { return from.at<std::uint8_t>(at); };
    return {{"position", {number(0), number(4), number(8)}},
            {"shape",
             {number(kShapeAt), number(kShapeAt + 4), number(kShapeAt + 8), number(kShapeAt + 12)}},
            {"reach", number(kShapeAt) * kReachPerRadius},
            {"look",
             {byte(record, kLookAt), byte(record, kLookAt + 1), byte(record, kLookAt + 2),
              byte(record, kLookAt + 3)}},
            {"color", {byte(color, 0), byte(color, 1), byte(color, 2)}},
            {"switch", byte(color, 3)},
            {"flame", static_cast<float>(byte(color, 4)) / kFlameSteps}};
}

json lampsIn(const Layout& layout) {
    const Layout::Chunk* colors = layout.find(kLampColors);
    if (colors == nullptr) {
        return {};
    }
    const Layout::Chunk& records = *layout.find("LGT0");
    const std::size_t first = records.count - colors->count;
    json rows = json::array();
    for (std::size_t index = 0; index < colors->count; ++index) {
        rows.push_back(lampRow(Reader(records.record(first + index, kLampSize)),
                               Reader(colors->record(index, kLampColorSize))));
    }
    return {{"first", first}, {"lamps", std::move(rows)}};
}

}  // namespace

std::string manyLamps(const Mod& mod) {
    json out;
    for (const StageMod& stage : mod.stages) {
        for (const auto& [path, data] : stage.overrides) {
            const std::string file = std::filesystem::path(path).filename().string();
            if (!file.starts_with('R') || !file.ends_with(".arc")) {
                continue;
            }
            const Archive archive = Archive::read(data);
            const Bytes* layout = archive.find("room.dzr");
            json lamps = layout == nullptr ? json() : lampsIn(Layout::read(*layout));
            if (!lamps.is_null()) {
                lamps["share"] = stage.lampShare;
                out[stage.stage][std::to_string(std::stoi(file.substr(1)))] = std::move(lamps);
            }
        }
    }
    return out.is_null() ? "" : out.dump();
}

}  // namespace stagekit
