#include "stage/lamp_records.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numbers>
#include <ranges>

#include "stagekit/stage/light_records.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

constexpr std::uint8_t kSteepFalloff = 3;
constexpr std::uint8_t kSoftCone = 3;
constexpr std::uint8_t kLitBySwitch = 0x80;
constexpr std::uint8_t kFullGroundLight = 100;
constexpr std::size_t kMostRows = std::numeric_limits<std::uint8_t>::max();

float glowOf(const Lamp& lamp, float distance) {
    const float away = distance / lamp.reach;
    return static_cast<float>(std::ranges::max(lamp.color)) / 255 / (1 + away * away);
}

void dim(Lamp& lamp, float share) {
    for (std::uint8_t& channel : lamp.color) {
        channel = static_cast<std::uint8_t>(static_cast<float>(channel) * share);
    }
}

bool hasSky(const Environment& environment) {
    return (environment.roomFlags & records::kSkyShown) != 0;
}

std::size_t firstLamp(const Environment& environment) {
    return hasSky(environment) ? kSkyLamps : 0;
}

float degrees(float radians) { return radians * 180 / std::numbers::pi_v<float>; }

void putLamp(const Lamp& lamp, Writer& out) {
    const Vec3 toward = normalized(lamp.direction);
    out.put(lamp.position);
    out.put<float>(lamp.reach / kReachPerRadius);
    out.put<float>(degrees(std::asin(std::clamp(toward.y, -1.0F, 1.0F))));
    out.put<float>(degrees(std::atan2(toward.z, toward.x)));
    out.put<float>(lamp.cone);
    out.put<std::uint8_t>(lamp.cone > 0 ? kSoftCone : 0);
    out.put<std::uint8_t>(kSteepFalloff);
    out.put<std::uint8_t>(lamp.onSwitch == kNoSwitch ? 0 : kLitBySwitch);
    out.put<std::uint8_t>(lamp.onSwitch);
}

Bytes packColors(const std::vector<Lamp>& lamps) {
    Writer out;
    for (const Lamp& lamp : lamps) {
        for (const std::uint8_t channel : lamp.color) {
            out.put<std::uint8_t>(channel);
        }
        out.put<std::uint8_t>(lamp.onSwitch);
        out.put<std::uint8_t>(
            static_cast<std::uint8_t>(std::clamp(lamp.flame * kFlameSteps, 0.0F, 255.0F)));
    }
    return out.take();
}

class ColorTable {
public:
    explicit ColorTable(const Environment& environment)
        : records_(environment.records),
          first_(firstLamp(environment)),
          palettes_(find("PAL0")),
          schedules_(find("Col0")) {}

    void setRooms(const std::deque<Room>& rooms, std::size_t count) {
        Layout::Chunk& patterns = find("Env0");
        const Bytes shared = patterns.data;
        Bytes out;
        for (std::size_t id = 0; id < count; ++id) {
            const auto room = std::ranges::find(rooms, id, &Room::id);
            const bool isLit = room != rooms.end() && !room->lamps().empty();
            const Bytes own = isLit ? withLamps(shared, room->lamps()) : shared;
            out.insert(out.end(), own.begin(), own.end());
        }
        patterns.count = static_cast<std::uint32_t>(count);
        patterns.data = std::move(out);
    }

    [[nodiscard]] std::vector<Layout::Chunk> take() { return std::move(records_); }

private:
    Layout::Chunk& find(std::string_view tag) {
        const auto found = std::ranges::find(records_, tag, &Layout::Chunk::tag);
        if (found == records_.end()) {
            fail("the light has no {} records", tag);
        }
        return *found;
    }

    static std::uint8_t copyRow(Layout::Chunk& chunk, std::size_t row, std::size_t size) {
        if (chunk.count > kMostRows) {
            fail("too many rooms have lamps of their own");
        }
        const ByteView record = chunk.record(row, size);
        const Bytes copy(record.begin(), record.end());
        chunk.data.insert(chunk.data.end(), copy.begin(), copy.end());
        return static_cast<std::uint8_t>(chunk.count++);
    }

    Bytes withLamps(Bytes patterns, const std::vector<Lamp>& lamps) {
        std::map<std::uint8_t, std::uint8_t> schedules;
        std::map<std::uint8_t, std::uint8_t> palettes;
        for (std::uint8_t& pattern : patterns) {
            const auto [schedule, isNew] = schedules.try_emplace(pattern);
            if (isNew) {
                schedule->second = copyRow(schedules_, pattern, records::kScheduleSize);
                addPalettes(schedule->second, lamps, palettes);
            }
            pattern = schedule->second;
        }
        return patterns;
    }

    void addPalettes(std::size_t schedule, const std::vector<Lamp>& lamps,
                     std::map<std::uint8_t, std::uint8_t>& known) {
        for (std::size_t part = 0; part < records::kScheduleParts; ++part) {
            std::uint8_t& used = schedules_.data.at(schedule * records::kScheduleSize + part);
            const auto [palette, isNew] = known.try_emplace(used);
            if (isNew) {
                palette->second = copyRow(palettes_, used, records::kPaletteSize);
                paint(palette->second, lamps);
            }
            used = palette->second;
        }
    }

    void paint(std::size_t palette, const std::vector<Lamp>& lamps) {
        const auto start =
            palettes_.data.begin() + static_cast<std::ptrdiff_t>(palette * records::kPaletteSize);
        auto slot = start + static_cast<std::ptrdiff_t>(records::palette::kSunlight +
                                                        first_ * std::tuple_size_v<Rgb>);
        for (const Lamp& lamp : lamps | std::views::take(kMostLamps - first_)) {
            slot = std::ranges::copy(lamp.color, slot).out;
        }
        if (first_ == 0) {
            start[records::palette::kGroundLight] = kFullGroundLight;
        }
    }

    std::vector<Layout::Chunk> records_;
    std::size_t first_;
    Layout::Chunk& palettes_;
    Layout::Chunk& schedules_;
};

}  // namespace

Lamp moved(Lamp lamp, const Matrix& by) {
    lamp.position = by.point(lamp.position);
    lamp.direction = by.direction(lamp.direction);
    return lamp;
}

Bytes packLamps(const std::vector<Lamp>& lamps) {
    Writer out;
    for (const Lamp& lamp : lamps) {
        putLamp(lamp, out);
    }
    return out.take();
}

std::vector<Lamp> nearestLamps(std::vector<Lamp> lamps, const Vec3& at, std::size_t most) {
    const auto distance = [&](const Lamp& lamp) { return length(lamp.position - at); };
    if (lamps.size() > most) {
        std::ranges::sort(lamps, {}, distance);
        const float edge = distance(lamps[most]);
        lamps.resize(most);
        for (Lamp& lamp : lamps) {
            dim(lamp, std::clamp((edge - distance(lamp)) / kLampFade, 0.0F, 1.0F));
        }
    }
    float glow = 0;
    for (const Lamp& lamp : lamps) {
        glow += glowOf(lamp, distance(lamp));
    }
    if (glow > kBrightest) {
        std::ranges::for_each(lamps, [&](Lamp& lamp) { dim(lamp, kBrightest / glow); });
    }
    return lamps;
}

void addLamps(Layout& layout, const Environment& environment, const std::vector<Lamp>& lamps) {
    if (lamps.empty()) {
        return;
    }
    std::vector<Lamp> slots(firstLamp(environment));
    slots.insert(slots.end(), lamps.begin(), lamps.end());
    layout.add("LGT0", static_cast<std::uint32_t>(slots.size()), packLamps(slots));
    layout.add(kLampColors, static_cast<std::uint32_t>(lamps.size()), packColors(lamps));
}

std::vector<Layout::Chunk> lampColors(const Environment& environment, const std::deque<Room>& rooms,
                                      std::size_t roomCount) {
    if (std::ranges::find(environment.records, "Env0", &Layout::Chunk::tag) ==
        environment.records.end()) {
        return environment.records;
    }
    ColorTable out(environment);
    out.setRooms(rooms, roomCount);
    return out.take();
}

}  // namespace stagekit
