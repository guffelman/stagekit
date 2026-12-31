#include "stagekit/formats/layout.hpp"

#include <algorithm>
#include <set>

namespace stagekit {
namespace {

constexpr std::size_t kStageNameSize = 8;
constexpr unsigned kHourBit = 0x10;
constexpr float kScaleStep = 0.1F;
constexpr std::size_t kLargestLayout = 64U << 20U;
constexpr std::size_t kMostRooms = 1024;

}  // namespace

std::vector<LayoutNode> readNodes(ByteView layout) {
    const Reader in(layout);
    std::vector<LayoutNode> out;
    for (std::size_t index = 0; index < in.at<std::uint32_t>(0); ++index) {
        const std::size_t at = 4 + index * kLayoutNodeSize;
        out.push_back(
            {at, in.text(at, 4), in.at<std::uint32_t>(at + 4), in.at<std::uint32_t>(at + 8)});
    }
    return out;
}

std::vector<RoomEntry> readRooms(ByteView layout) {
    const Reader in(layout);
    std::vector<RoomEntry> out;
    for (const LayoutNode& node : readNodes(layout)) {
        if (node.tag != kRoomTag) {
            continue;
        }
        if (node.count > kMostRooms - out.size()) {
            fail("the layout has more than {} rooms", kMostRooms);
        }
        for (std::size_t room = 0; room < node.count; ++room) {
            const auto entry = in.at<std::uint32_t>(node.offset + room * 4);
            const ByteView loads =
                in.slice(in.at<std::uint32_t>(entry + 4), in.at<std::uint8_t>(entry));
            out.push_back({{loads.begin(), loads.end()},
                           in.at<std::uint8_t>(entry + 1),
                           in.at<std::uint8_t>(entry + 2)});
        }
    }
    return out;
}

Bytes writeRooms(const std::vector<RoomEntry>& rooms, std::size_t start) {
    const std::size_t records = start + rooms.size() * 4;
    const std::size_t loads = records + rooms.size() * 8;
    Writer pointers, entries, lists;
    for (const RoomEntry& room : rooms) {
        pointers.put<std::uint32_t>(records + entries.size());
        entries.put<std::uint8_t>(room.loads.size());
        entries.put<std::uint8_t>(room.reverb);
        entries.put<std::uint8_t>(room.flags);
        entries.put<std::uint8_t>(0);
        entries.put<std::uint32_t>(loads + lists.size());
        lists.putBytes(room.loads);
    }
    pointers.putBytes(entries.view());
    pointers.putBytes(lists.view());
    return pointers.take();
}

Layout Layout::read(ByteView data) {
    const Reader in(data);
    const std::vector<LayoutNode> nodes = readNodes(data);
    std::set<std::size_t> offsets{data.size()};
    for (const LayoutNode& node : nodes) {
        offsets.insert(node.offset);
    }
    Layout out;
    out.rooms_ = readRooms(data);
    std::size_t total = 0;
    for (const LayoutNode& node : nodes) {
        const auto end = offsets.upper_bound(node.offset);
        const ByteView body =
            end == offsets.end() ? ByteView{} : in.slice(node.offset, *end - node.offset);
        total += body.size();
        if (total > kLargestLayout) {
            fail("the layout lists the same data too often");
        }
        out.chunks_.push_back({node.tag, node.count, {body.begin(), body.end()}});
    }
    return out;
}

Bytes Layout::write() const {
    const auto tables =
        static_cast<std::size_t>(std::ranges::count(chunks_, kRoomTag, &Chunk::tag));
    const std::size_t count = rooms_.empty() ? chunks_.size() : chunks_.size() - tables + 1;
    const std::size_t start = 4 + count * kLayoutNodeSize;
    Writer header, body;
    header.put<std::uint32_t>(count);
    const auto node = [&](std::string_view tag, std::size_t entries, ByteView data) {
        header.putText(tag);
        header.put<std::uint32_t>(entries);
        header.put<std::uint32_t>(start + body.size());
        body.putBytes(data);
        body.align(4, 0xFF);
    };
    bool hasRooms = rooms_.empty();
    const auto addRooms = [&] {
        if (!std::exchange(hasRooms, true)) {
            node(kRoomTag, rooms_.size(), writeRooms(rooms_, start + body.size()));
        }
    };
    for (const Chunk& chunk : chunks_) {
        if (chunk.tag == kRoomTag && !rooms_.empty()) {
            addRooms();
        } else {
            node(chunk.tag, chunk.count, chunk.data);
        }
    }
    addRooms();
    header.putBytes(body.view());
    return header.take();
}

void Layout::add(std::string_view tag, std::uint32_t count, Bytes data) {
    if (tag.size() != 4) {
        fail("layout record '{}' must have a four letter name", tag);
    }
    chunks_.push_back({std::string(tag), count, std::move(data)});
}

const Layout::Chunk* Layout::find(std::string_view tag) const {
    const auto found = std::ranges::find(chunks_, tag, &Chunk::tag);
    return found == chunks_.end() ? nullptr : &*found;
}

ActorRecord ActorRecord::read(ByteView data) {
    const Reader in(data);
    return {in.text(0, 8),
            in.at<std::uint32_t>(8),
            in.vec3(12),
            {in.at<std::int16_t>(24), in.at<std::int16_t>(26), in.at<std::int16_t>(28)},
            in.at<std::uint16_t>(30)};
}

void ActorRecord::write(Writer& out) const {
    if (name.empty() || name.size() > 7) {
        fail("actor name '{}' must be 1 to 7 characters", name);
    }
    out.putFixedText(name, 8);
    out.put<std::uint32_t>(params);
    out.put(position);
    for (const std::int16_t value : angle) {
        out.put<std::int16_t>(value);
    }
    out.put<std::uint16_t>(setId);
}

Vec3 readScale(ByteView actor) {
    const Reader in(actor.subspan(kActorSize));
    const auto axis = [&](std::size_t at) {
        return static_cast<float>(in.at<std::uint8_t>(at)) * kScaleStep;
    };
    return {axis(0), axis(1), axis(2)};
}

PathRecord PathRecord::read(ByteView data) {
    const Reader in(data);
    return {in.at<std::uint32_t>(8) / kPathPointSize, in.at<std::uint16_t>(0),
            in.at<std::uint8_t>(5) != 0};
}

ExitRecord ExitRecord::read(ByteView data) {
    const Reader in(data);
    const auto hour = in.at<std::uint8_t>(10);
    const auto options = in.at<std::uint8_t>(11);
    return {in.text(0, kStageNameSize),
            in.at<std::uint8_t>(8),
            in.at<std::uint8_t>(9),
            static_cast<std::uint8_t>(hour >> 4U | (options & kHourBit)),
            static_cast<std::uint8_t>(options & 0xFU),
            in.at<std::uint8_t>(12),
            static_cast<std::uint8_t>(options >> 5U)};
}

void ExitRecord::write(Writer& out) const {
    if (stage.empty() || stage.size() >= kStageNameSize) {
        fail("an exit cannot lead to a stage called '{}'", stage);
    }
    out.putFixedText(stage, kStageNameSize);
    out.put<std::uint8_t>(spawn);
    out.put<std::uint8_t>(room);
    const unsigned time = hour;
    const unsigned speed = fadeSpeed;
    out.put<std::uint8_t>(time << 4U & 0xF0U);
    out.put<std::uint8_t>(speed << 5U | (time & kHourBit) | layer);
    out.put<std::uint8_t>(fade);
}

}  // namespace stagekit
