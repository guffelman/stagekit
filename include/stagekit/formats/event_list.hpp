#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

enum class StaffKind : std::uint32_t { Actor = 0, Camera = 2, Director = 6, Message = 7 };

struct EventValue {
    std::string name;
    std::variant<float, Vec3, int, std::string, std::vector<float>, std::vector<Vec3>> value;
};

struct CutId {
    std::size_t staff = 0;
    std::size_t cut = 0;
};

struct EventCut {
    std::string name;
    std::vector<CutId> after;
    std::vector<EventValue> values;
};

struct EventStaff {
    std::string name;
    StaffKind kind = StaffKind::Actor;
    std::vector<EventCut> cuts;
};

struct GameEvent {
    std::string name;
    std::vector<EventStaff> staff;
    std::vector<CutId> end;
};

[[nodiscard]] Bytes addEvents(ByteView eventList, const std::vector<GameEvent>& events);

}  // namespace stagekit
