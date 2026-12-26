#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/level/scene.hpp"

namespace stagekit::level {

struct Arrival {
    unsigned room = 0;
    unsigned spawn = 0;

    bool operator==(const Arrival&) const = default;
};

[[nodiscard]] bool isExitBox(const Object& object);
[[nodiscard]] bool isExitHole(const Object& object);
[[nodiscard]] bool isExitArea(const Object& object);
[[nodiscard]] bool canLead(const Object& object);
[[nodiscard]] std::optional<std::size_t> exitRow(const Object& object);
[[nodiscard]] bool leadsNowhere(const Object& object, const Scene& scene);

[[nodiscard]] Object newExit(const ExitRecord& destination);
[[nodiscard]] Object newArrival();
[[nodiscard]] unsigned arrivalNumber(const Object& spawn);
[[nodiscard]] unsigned arrivalRoom(const Object& spawn);
void numberArrival(Object& spawn, const Scene& scene, const std::vector<Object>& added = {});
[[nodiscard]] std::vector<Arrival> arrivalsIn(const Scene& scene);

void readDestinations(std::vector<Object>& objects);
void readDestination(Object& object, const Scene& scene);

class ExitRows {
public:
    explicit ExitRows(std::vector<Object> rows) : rows_(std::move(rows)) {}

    void place(Object& object);
    [[nodiscard]] std::vector<Object> take() { return std::move(rows_); }

private:
    std::vector<Object> rows_;
};

}  // namespace stagekit::level
