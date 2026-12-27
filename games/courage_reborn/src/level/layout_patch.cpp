#include "courage/level/layout_patch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

#include "courage/level/exits.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

constexpr float kMaxModelScale = 1000;
constexpr std::size_t kNodeSize = 12;
constexpr std::size_t kNameSize = 8;

struct Node {
    std::size_t at = 0;
    std::string tag;
    std::size_t count = 0;
    std::size_t offset = 0;
};

std::vector<Node> readNodes(const Reader& in) {
    std::vector<Node> out;
    const auto count = in.at<std::uint32_t>(0);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t at = 4 + index * kNodeSize;
        out.push_back(
            {at, in.text(at, 4), in.at<std::uint32_t>(at + 4), in.at<std::uint32_t>(at + 8)});
    }
    return out;
}

Object readPoint(const Reader& in, std::size_t at, const std::string& tag) {
    Object out;
    out.tag = tag;
    out.name = "path point";
    out.params = in.at<std::uint32_t>(at);
    out.position = in.vec3(at + 4);
    return out;
}

Bytes encodePoint(const Object& point) {
    Writer out;
    out.put<std::uint32_t>(point.params);
    out.put(point.position);
    return out.take();
}

void readPaths(ByteView data, std::vector<Object>& objects) {
    const Layout layout = Layout::read(data);
    for (const auto& [pathList, pointList] :
         {std::pair{"RPAT", kRoomPointList}, std::pair{"PATH", kStagePointList}}) {
        const auto* paths = layout.find(pathList);
        if (paths == nullptr) {
            continue;
        }
        std::map<std::size_t, PathSpot> spots;
        for (std::size_t path = 0; path < paths->count; ++path) {
            const auto record = PathRecord::read(paths->record(path, kPathSize));
            for (std::size_t point = 0; point < record.pointCount; ++point) {
                spots.try_emplace(record.firstPoint + point,
                                  PathSpot{path, point, record.pointCount, record.closed});
            }
        }
        for (Object& object : objects) {
            if (object.tag != pointList) {
                continue;
            }
            if (const auto spot = spots.find(*object.slot); spot != spots.end()) {
                object.path = spot->second;
            }
        }
    }
}

Object readObject(const Reader& in, std::size_t at, const std::string& tag) {
    Object out;
    out.tag = tag;
    if (out.isPathPoint()) {
        return readPoint(in, at, tag);
    }
    if (out.isExitRow()) {
        out.name = "exit";
        out.exit = ExitRecord::read(in.slice(at, kExitSize));
        return out;
    }
    out.name = in.text(at, kNameSize);
    out.params = in.at<std::uint32_t>(at + 0x08);
    out.position = in.vec3(at + 0x0C);
    for (std::size_t axis = 0; axis < 3; ++axis) {
        out.angle[axis] = in.at<std::int16_t>(at + 0x18 + axis * 2);
    }
    out.setId = in.at<std::uint16_t>(at + 0x1E);
    if (recordSize(tag) == kScaledActorSize) {
        out.scale = readScale(in.slice(at, kScaledActorSize));
    }
    return out;
}

Bytes encodeExit(const ExitRecord& exit, ByteView original) {
    if (!original.empty() && ExitRecord::read(original) == exit) {
        return {original.begin(), original.end()};
    }
    Writer out;
    exit.write(out);
    return out.take();
}

Bytes encode(const Object& object, ByteView original) {
    if (object.isExitRow()) {
        return encodeExit(*object.exit, original);
    }
    if (object.isPathPoint()) {
        return encodePoint(object);
    }
    Writer out;
    if (!nameFits(object)) {
        fail("actor name '{}' must be 1 to 7 characters", object.name);
    }
    if (!original.empty() && Reader(original).text(0, kNameSize) == object.name) {
        out.putBytes(original.first(kNameSize));
    } else {
        out.putFixedText(object.name, kNameSize);
    }
    out.put<std::uint32_t>(object.params);
    out.put(object.position);
    for (const std::int16_t value : object.angle) {
        out.put<std::int16_t>(value);
    }
    out.put<std::uint16_t>(object.setId);
    if (recordSize(object.tag) == kScaledActorSize) {
        for (const float scale : {object.scale.x, object.scale.y, object.scale.z}) {
            out.put<std::uint8_t>(static_cast<std::uint8_t>(
                std::lround(std::clamp(scale, 0.0F, kMaxScale) / kScaleStep)));
        }
        out.put<std::uint8_t>(original.empty() ? 0xFF : original[kScaledActorSize - 1]);
    }
    return out.take();
}

using ObjectLists = std::map<std::string, std::vector<Object>, std::less<>>;

ObjectLists objectsByList(const Scene& scene, std::size_t file) {
    ObjectLists out;
    for (const auto& [id, object] : scene.objects()) {
        if (object.file == file && !object.isOwn()) {
            out[object.tag].push_back(object);
        }
    }
    for (auto& [tag, objects] : out) {
        std::ranges::stable_sort(objects, {}, [](const Object& object) {
            return object.slot.value_or(std::numeric_limits<std::size_t>::max());
        });
    }
    return out;
}

void placeExits(ObjectLists& lists) {
    ExitRows rows(std::move(lists[std::string(kExitList)]));
    for (auto& [tag, objects] : lists) {
        std::ranges::for_each(objects, [&](Object& object) { rows.place(object); });
    }
    lists[std::string(kExitList)] = rows.take();
    std::erase_if(lists, [](const auto& entry) { return entry.second.empty(); });
}

Bytes addLists(const LayoutFile& file, const ObjectLists& lists) {
    Layout layout = Layout::read(file.original);
    const std::size_t before = layout.chunks().size();
    for (const auto& [tag, objects] : lists) {
        if (layout.find(tag) == nullptr) {
            layout.add(tag, 0, {});
        }
    }
    if (layout.chunks().size() == before) {
        return file.original;
    }
    if (!file.room) {
        fail("{} has no list for this", file.archive);
    }
    return layout.write();
}

Bytes encodeList(const std::vector<Object>& objects, const Reader& in, const Node& node) {
    Bytes out;
    const std::size_t size = recordSize(node.tag);
    for (const Object& object : objects) {
        const ByteView original =
            object.slot ? in.slice(node.offset + *object.slot * size, size) : ByteView{};
        const Bytes record = encode(object, original);
        out.insert(out.end(), record.begin(), record.end());
    }
    return out;
}

}  // namespace

std::size_t recordSize(std::string_view tag) {
    const std::string_view kind = layerOf(tag) ? tag.substr(0, 3) : "";
    if (tag == kActorList || tag == "TGOB" || tag == "TRES" || tag == kSpawnList || kind == "ACT" ||
        kind == "TRE") {
        return kActorSize;
    }
    if (tag == kScaledList || tag == "TGSC" || tag == "TGDR" || tag == "Door" || kind == "SCO" ||
        kind == "Doo") {
        return kScaledActorSize;
    }
    if (tag == kExitList) {
        return kExitSize;
    }
    if (tag == kRoomPointList || tag == kStagePointList) {
        return kPathPointSize;
    }
    return 0;
}

bool hasScale(std::string_view tag) {
    return tag == kModelList || tag == kPropList || recordSize(tag) == kScaledActorSize;
}

bool nameFits(const Object& object) {
    return !object.name.empty() &&
           (object.isOwn() || object.isPathPoint() || object.name.size() < kNameSize);
}

Vec3 fitScale(const Object& object, const Vec3& scale) {
    const auto fit = [&](float size) {
        if (object.isModel() || object.isProp()) {
            return std::clamp(size, kScaleStep, kMaxModelScale);
        }
        return std::clamp(std::round(size / kScaleStep) * kScaleStep, kScaleStep, kMaxScale);
    };
    return {fit(scale.x), fit(scale.y), fit(scale.z)};
}

std::string everyLayerList(std::string_view tag) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kLists{{
        {"SCO", kScaledList},
        {"TGSC", kScaledList},
        {"TRE", "TRES"},
        {"Doo", "Door"},
        {"TGDR", "Door"},
        {kSpawnList, kSpawnList},
    }};
    const auto found = std::ranges::find_if(
        kLists, [&](const auto& entry) { return tag.starts_with(entry.first); });
    return std::string(found != kLists.end() ? found->second : kActorList);
}

std::vector<Object> readObjects(ByteView layout) {
    const Reader in(layout);
    std::vector<Object> out;
    for (const Node& node : readNodes(in)) {
        const std::size_t size = recordSize(node.tag);
        if (size == 0) {
            continue;
        }
        for (std::size_t slot = 0; slot < node.count; ++slot) {
            Object& object = out.emplace_back(readObject(in, node.offset + slot * size, node.tag));
            object.slot = slot;
        }
    }
    readDestinations(out);
    readPaths(layout, out);
    return out;
}

Bytes patchLayout(const Scene& scene, std::size_t file) {
    ObjectLists lists = objectsByList(scene, file);
    placeExits(lists);
    const Bytes original = addLists(scene.files().at(file), lists);
    const Reader in(original);
    Writer out;
    out.putBytes(original);
    for (const Node& node : readNodes(in)) {
        const std::size_t size = recordSize(node.tag);
        if (size == 0) {
            continue;
        }
        const std::vector<Object> objects = std::exchange(lists[node.tag], {});
        const Bytes records = encodeList(objects, in, node);
        const ByteView before = in.slice(node.offset, node.count * size);
        if (std::ranges::equal(records, before)) {
            continue;
        }
        out.patch<std::uint32_t>(node.at + 4, static_cast<std::uint32_t>(objects.size()));
        if (records.size() <= before.size()) {
            for (std::size_t index = 0; index < records.size(); ++index) {
                out.patch<std::uint8_t>(node.offset + index, records[index]);
            }
            continue;
        }
        out.align(4, 0xFF);
        out.patch<std::uint32_t>(node.at + 8, static_cast<std::uint32_t>(out.size()));
        out.putBytes(records);
    }
    return out.take();
}

}  // namespace stagekit::level
