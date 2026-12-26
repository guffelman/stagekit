#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/message.hpp"
#include "stagekit/game/game_data.hpp"

namespace stagekit {

inline constexpr std::uint8_t kOwnTalkGroup = 99;
inline constexpr std::uint16_t kFirstTalk = 2500;

struct TextBox {
    std::size_t width = 37;
    std::size_t usedLines = 0;
};

struct TalkStep;

struct TalkAnswer {
    std::string text;
    std::vector<TalkStep> steps;
};

enum class TalkKind { Say, Ask, Check, Do, Go };

struct TalkStep {
    TalkKind kind = TalkKind::Say;
    std::string text;
    std::string name;
    int value = 0;
    int count = 0;
    std::vector<TalkAnswer> answers;
};

struct Talk {
    std::string name;
    std::uint16_t number = kFirstTalk;
    std::uint8_t window = 0;
    std::uint8_t voice = 0;
    std::uint8_t mood = 0;
    std::vector<TalkStep> steps;
};

struct SpokenLine {
    std::uint16_t id = 0;
    std::string text;
    std::uint8_t voice = 0;
    std::uint8_t mood = 0;

    bool operator==(const SpokenLine&) const = default;
};

using TalkFiles = std::map<std::string, Bytes>;

[[nodiscard]] std::vector<Talk> readTalks(std::string_view text);
[[nodiscard]] std::string talkText(std::string_view text, const TextBox& box = {});
struct Spoken {
    std::vector<Talk> talks;
    std::vector<SpokenLine> lines;
};

void addSpoken(MessageFile& file, const Spoken& spoken);
[[nodiscard]] TalkFiles ownTalkFiles(const Spoken& spoken);
[[nodiscard]] TalkFiles gameTalkFiles(GameData& game, const std::vector<std::string>& stages,
                                      const Spoken& spoken);

}  // namespace stagekit
