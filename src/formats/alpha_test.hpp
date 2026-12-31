#pragma once

#include <cstdint>
#include <optional>

#include "stagekit/formats/model.hpp"

namespace stagekit {

struct AlphaRange {
    std::uint8_t first = 0;
    std::uint8_t last = 0xFF;
};

struct AlphaTest {
    std::optional<AlphaRange> shown;
    std::optional<AlphaRange> alsoShown;

    [[nodiscard]] static AlphaTest of(const Material& material);
    [[nodiscard]] bool showsAll() const {
        return shown && shown->first <= 1 && shown->last == 0xFF;
    }
    [[nodiscard]] bool hidesSome() const {
        return shown && (shown->first != 0 || shown->last != 0xFF);
    }
};

}  // namespace stagekit
