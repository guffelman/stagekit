#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>

#include "stagekit/link/live_game.hpp"
#include "stagekit/link/live_suite.hpp"

namespace stagekit::link {

struct Look {
    std::uint32_t actor = 0;
    std::uint32_t frame = 0;
    LiveModel model;
};

[[nodiscard]] nlohmann::json toJson(const Vec3& point);
[[nodiscard]] nlohmann::json toJson(const LiveActor& actor);
[[nodiscard]] nlohmann::json toJson(const StartPlace& place);
[[nodiscard]] nlohmann::json toJson(const LivePoint& point);

[[nodiscard]] bool describesActor(const nlohmann::json& in);
void readActor(const nlohmann::json& in, LiveActor& out);
void readState(const nlohmann::json& in, LiveGame& out);
[[nodiscard]] LiveStatus readStatus(const nlohmann::json& in);
[[nodiscard]] LiveFlags readFlags(const nlohmann::json& in);
[[nodiscard]] LiveFields readFields(const nlohmann::json& in, std::optional<LiveFields> known);
[[nodiscard]] LiveScripts readScripts(const nlohmann::json& in);
[[nodiscard]] LiveFlow readFlow(const nlohmann::json& in, std::optional<LiveFlow> known);
[[nodiscard]] LiveProfile readProfile(const nlohmann::json& in);
[[nodiscard]] LiveTests readTests(const nlohmann::json& in);
[[nodiscard]] SuiteReport readSuite(const nlohmann::json& in);
[[nodiscard]] Look takeLook(std::string_view& bytes);

}  // namespace stagekit::link
