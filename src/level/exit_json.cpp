#include "stagekit/level/exit_json.hpp"

#include <nlohmann/json.hpp>
#include <string_view>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_numbers.hpp"

namespace stagekit::level {
namespace {

constexpr std::string_view kNameLetters =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";
constexpr std::size_t kNameSize = 8;

std::string readStage(const nlohmann::json& in) {
    auto name = in.get<std::string>();
    if (name.size() > kNameSize || name.find_first_not_of(kNameLetters) != std::string::npos) {
        fail("\"{}\" is not the name of a stage", name);
    }
    return name;
}

}  // namespace

nlohmann::json exitToJson(const ExitRecord& exit) {
    return {{"stage", exit.stage},        {"room", exit.room},   {"spawn", exit.spawn},
            {"hour", exit.hour},          {"layer", exit.layer}, {"fade", exit.fade},
            {"fadeSpeed", exit.fadeSpeed}};
}

ExitRecord readExit(const nlohmann::json& in) {
    constexpr std::uint8_t kLastHour = 31;
    constexpr std::uint8_t kLastLayer = 15;
    constexpr std::uint8_t kLastSpeed = 7;
    const auto number = [&](const char* key, std::uint8_t most = 0xFF) {
        return checkedNumber<std::uint8_t>(in.at(key), most);
    };
    return {.stage = readStage(in.at("stage")),
            .spawn = number("spawn"),
            .room = number("room"),
            .hour = number("hour", kLastHour),
            .layer = number("layer", kLastLayer),
            .fade = number("fade"),
            .fadeSpeed = number("fadeSpeed", kLastSpeed)};
}

}  // namespace stagekit::level
