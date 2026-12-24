#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "stagekit/link/live_game.hpp"

namespace stagekit::link {

class LinkMod {
public:
    LinkMod() = default;
    explicit LinkMod(const std::filesystem::path& mods);

    void write(std::uint16_t port, std::string_view key,
               const std::optional<StartPlace>& start) const;
    [[nodiscard]] std::string writeCommand(std::string_view code);

private:
    std::filesystem::path folder_;
    unsigned lastCommand_ = 0;
};

}  // namespace stagekit::link
