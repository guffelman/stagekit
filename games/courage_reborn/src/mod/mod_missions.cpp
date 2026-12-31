#include "courage/mod/mod_missions.hpp"

#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>
#include <set>

#include "courage/embedded.hpp"
#include "courage/stage/mission.hpp"
#include "mod/mod_actions.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr std::size_t kMostSteps = 100;
constexpr int kMostCounted = 0xFF;

const json& goalOf(const json& step, const std::string& label) {
    static const json goals = json::parse(courage::embedded::kMissions).at("goals");
    const json& name = step.at("goal");
    const auto found =
        std::ranges::find(goals, name, [](const json& goal) { return goal.at("name"); });
    if (found == goals.end()) {
        fail("{} waits for something unknown: {}", label, name.dump());
    }
    return *found;
}

void checkStep(const json& step, const std::string& label) {
    (void)step.at("text").get<std::string>();
    const std::string kind = goalOf(step, label).value("value", "");
    const bool isText = kind == "enemy" || kind == "stage";
    if (!kind.empty() && isText != step.at("value").is_string()) {
        fail("{} needs {}", label, isText ? "a name" : "a number");
    }
    if (kind == "enemy") {
        const int count = step.at("count");
        if (count < 1 || count > kMostCounted) {
            fail("{} can count 1 to {} enemies, not {}", label, kMostCounted, count);
        }
    }
    if (kind == "switch") {
        (void)step.at("stage").get<std::string>();
    }
    if (const json& reward = step.at("reward"); reward.at("action") != "") {
        checkAction(reward, label);
    }
}

}  // namespace

void checkMissions(std::string_view missions) {
    std::set<std::string> keys;
    std::set<int> taken;
    for (const json& mission : parseJson(missions)) {
        const std::string name = mission.at("name");
        const int number = mission.at("number");
        (void)missionMark(number, 0);
        if (!taken.insert(number).second) {
            fail("two missions have the number {}", number);
        }
        checkKey(mission, name, keys);
        const json& steps = mission.at("steps");
        if (steps.empty() || steps.size() > kMostSteps) {
            fail("{} needs 1 to {} steps", name, kMostSteps);
        }
        for (int at = 1; const json& step : steps) {
            checkStep(step, std::format("{}, step {}", name, at++));
        }
    }
}

std::string gameMissions(std::string_view missions) {
    json out = parseJson(missions);
    for (json& mission : out) {
        mission["mark"] = missionMark(mission.at("number"), 0);
    }
    return out.dump(1) + "\n";
}

}  // namespace stagekit
