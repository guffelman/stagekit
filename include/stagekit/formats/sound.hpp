#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

inline constexpr std::string_view kStreamFolder = "/Audiores/Stream/";

struct SoundLoop {
    std::size_t start = 0;
    std::size_t end = 0;
    bool operator==(const SoundLoop&) const = default;
};

struct Sound {
    unsigned rate = 44100;
    unsigned channels = 2;
    std::vector<std::int16_t> samples;
    std::optional<SoundLoop> loop;

    [[nodiscard]] std::size_t frames() const { return samples.size() / channels; }
    [[nodiscard]] float seconds() const {
        return static_cast<float>(frames()) / static_cast<float>(rate);
    }
};

[[nodiscard]] Sound readStream(ByteView data);
[[nodiscard]] Bytes writeStream(const Sound& sound);
[[nodiscard]] Bytes writeWave(const Sound& sound);

}  // namespace stagekit
