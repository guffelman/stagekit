#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

struct SoundMoment {
    std::string name;
    bool isVoice = false;
    std::vector<std::string> sounds;
};

[[nodiscard]] std::vector<SoundMoment> readSounds(const std::string& script,
                                                  const ReadModule& read);
[[nodiscard]] bool hasSounds(std::string_view script, bool isVoice);
[[nodiscard]] std::string setSounds(std::string_view script, const SoundMoment& moment);

}  // namespace stagekit
