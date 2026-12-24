#include "stagekit/stage/twin_room.hpp"

#include <algorithm>
#include <functional>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "stagekit/formats/layout.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kRoomBits = 0x3F;
constexpr std::string_view kLightTag = "Env";

void addToList(std::vector<std::uint8_t>& loads, const TwinRoom& twin) {
    const auto home = std::ranges::find_if(
        loads, [&](std::uint8_t load) { return (load & kRoomBits) == twin.home; });
    if (home != loads.end()) {
        loads.push_back(static_cast<std::uint8_t>((*home & ~kRoomBits) | twin.id));
    }
}

std::vector<RoomEntry> addToLists(std::vector<RoomEntry> rooms, std::span<const TwinRoom> twins) {
    for (const TwinRoom& twin : twins) {
        if (twin.home >= rooms.size()) {
            fail("the stage does not list room {}", twin.home);
        }
        rooms.resize(std::max<std::size_t>(rooms.size(), twin.id + 1), RoomEntry(rooms.front()));
        for (RoomEntry& room : rooms) {
            addToList(room.loads, twin);
        }
        rooms[twin.id] = rooms[twin.home];
    }
    return rooms;
}

std::vector<std::size_t> lightRows(std::size_t count, std::span<const TwinRoom> twins) {
    const unsigned last = std::ranges::max(twins, {}, &TwinRoom::id).id;
    std::vector<std::size_t> rows(std::max<std::size_t>(count, last + 1));
    std::iota(rows.begin(), rows.end(), std::size_t{0});
    for (const TwinRoom& twin : twins) {
        rows[twin.id] = twin.home;
    }
    for (std::size_t& row : rows) {
        row = std::min(row, count - 1);
    }
    return rows;
}

}  // namespace

Bytes addTwinRooms(ByteView stageLayout, std::span<const TwinRoom> twins) {
    if (twins.empty()) {
        return {stageLayout.begin(), stageLayout.end()};
    }
    const Reader in(stageLayout);
    Writer out;
    out.putBytes(stageLayout);
    const auto replace = [&](const LayoutNode& node, std::size_t count,
                             const std::function<Bytes(std::size_t)>& write) {
        out.align(4, 0xFF);
        const std::size_t start = out.size();
        out.patch<std::uint32_t>(node.at + 4, count);
        out.patch<std::uint32_t>(node.at + 8, start);
        out.putBytes(write(start));
    };
    for (const LayoutNode& node : readNodes(stageLayout)) {
        if (node.tag == kRoomTag) {
            const auto rooms = addToLists(readRooms(stageLayout), twins);
            replace(node, rooms.size(),
                    [&](std::size_t start) { return writeRooms(rooms, start); });
        } else if (node.tag.starts_with(kLightTag) && node.count > 0) {
            const auto rows = lightRows(node.count, twins);
            replace(node, rows.size(), [&](std::size_t) {
                Writer lights;
                for (const std::size_t row : rows) {
                    lights.putBytes(
                        in.slice(node.offset + row * kEnvironmentSize, kEnvironmentSize));
                }
                return lights.take();
            });
        }
    }
    return out.take();
}

}  // namespace stagekit
