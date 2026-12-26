#include "courage/game/scenery_actors.hpp"

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "courage/embedded.hpp"

namespace stagekit {

bool isSceneryActor(std::string_view actor) {
    static const auto kActors = nlohmann::json::parse(courage::embedded::kSceneryActors)
                                    .get<std::set<std::string, std::less<>>>();
    return kActors.contains(actor);
}

}  // namespace stagekit
