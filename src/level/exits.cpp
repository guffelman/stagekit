#include "stagekit/level/exits.hpp"

#include <algorithm>
#include <set>

#include "stagekit/stage/exits.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::level {
namespace {

constexpr std::string_view kExitBox = "scnChg";
constexpr std::string_view kExitHole = "scnChg2";
constexpr std::size_t kMaxRows = 62;
constexpr std::uint32_t kNumberMask = 0xFF;
constexpr std::uint32_t kRoomMask = 0x3F;
constexpr std::uint32_t kPlayerParams = 0xFF000000;
constexpr std::int16_t kNoEvent = 0x0FFF;
constexpr Vec3 kExitScale{4, 2, 1};

}  // namespace

bool isExitBox(const Object& object) { return object.name == kExitBox; }
bool isExitHole(const Object& object) { return object.name == kExitHole; }
bool isExitArea(const Object& object) {
    return object.isExitRow() || isExitBox(object) || isExitHole(object);
}
bool canLead(const Object& object) {
    return object.isExitRow() || exitBits(object.name) != nullptr;
}

std::optional<std::size_t> exitRow(const Object& object) {
    if (object.isExitRow()) {
        return object.slot;
    }
    if (const ExitBits* bits = exitBits(object.name)) {
        return object.params >> bits->shift & bits->mask;
    }
    return std::nullopt;
}

bool leadsNowhere(const Object& object, const Scene& scene) {
    const auto row = exitRow(object);
    return row && object.exit && std::ranges::none_of(scene.objects(), [&](const auto& item) {
               const Object& other = item.second;
               return other.isExitRow() && other.file == object.file && other.slot == row &&
                      other.exit == object.exit;
           });
}

Object newExit(const ExitRecord& destination) {
    Object out;
    out.tag = kScaledList;
    out.name = kExitBox;
    out.angle = {kNoEvent, 0, kNoEvent};
    out.scale = kExitScale;
    out.exit = destination;
    return out;
}

Object newArrival() {
    Object out;
    out.tag = kSpawnList;
    out.name = "Link";
    out.params = kPlayerParams;
    return out;
}

unsigned arrivalNumber(const Object& spawn) {
    return static_cast<unsigned>(spawn.angle[2]) & kNumberMask;
}

unsigned arrivalRoom(const Object& spawn) { return spawn.params & kRoomMask; }

void numberArrival(Object& spawn, const Scene& scene, const std::vector<Object>& added) {
    std::set<unsigned> used;
    const auto use = [&](const Object& object) {
        if (object.isSpawn() && object.file == spawn.file) {
            used.insert(arrivalNumber(object));
        }
    };
    for (const auto& [id, object] : scene.objects()) {
        use(object);
    }
    std::ranges::for_each(added, use);
    unsigned number = 0;
    while (used.contains(number)) {
        ++number;
    }
    if (number > kNumberMask) {
        fail("a room can hold {} arrival points at most", kNumberMask + 1);
    }
    const unsigned rest = static_cast<unsigned>(spawn.angle[2]) & ~kNumberMask;
    spawn.angle[2] = static_cast<std::int16_t>(rest | number);
    spawn.params &= ~kRoomMask;
    spawn.params |= scene.files()[spawn.file].room.value_or(0);
}

std::vector<Arrival> arrivalsIn(const Scene& scene) {
    std::vector<Arrival> out;
    for (const auto& [id, object] : scene.objects()) {
        if (const auto room = scene.files()[object.file].room; room && object.isSpawn()) {
            out.push_back({*room, arrivalNumber(object)});
        }
    }
    return out;
}

void readDestinations(std::vector<Object>& objects) {
    std::vector<ExitRecord> rows;
    for (const Object& object : objects) {
        if (object.isExitRow()) {
            rows.push_back(*object.exit);
        }
    }
    for (Object& object : objects) {
        if (const auto row = exitRow(object); row && *row < rows.size()) {
            object.exit = rows[*row];
        }
    }
}

void readDestination(Object& object, const Scene& scene) {
    const auto row = exitRow(object);
    if (!row) {
        return;
    }
    for (const auto& [id, other] : scene.objects()) {
        if (other.isExitRow() && other.file == object.file && other.slot == row) {
            object.exit = other.exit;
        }
    }
}

void ExitRows::place(Object& object) {
    const ExitBits* bits = exitBits(object.name);
    if (bits == nullptr || !object.exit) {
        return;
    }
    std::size_t row = *exitRow(object);
    if (row >= rows_.size() || rows_[row].exit != object.exit) {
        row = static_cast<std::size_t>(std::ranges::find(rows_, object.exit, &Object::exit) -
                                       rows_.begin());
    }
    if (row == rows_.size()) {
        if (row == kMaxRows) {
            fail("a room can lead to {} places at most", kMaxRows);
        }
        Object& added = rows_.emplace_back();
        added.tag = kExitList;
        added.exit = object.exit;
    }
    object.params &= ~(bits->mask << bits->shift);
    object.params |= static_cast<std::uint32_t>(row) << bits->shift;
}

}  // namespace stagekit::level
