#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/script_modules.hpp"
#include "stagekit/link/game_link.hpp"
#include "stagekit/link/link_setup.hpp"
#include "stagekit/link/live_game.hpp"

namespace stagekit::link {

class LinkMod {
public:
    LinkMod() = default;
    LinkMod(const std::filesystem::path& mods, LinkSetup setup);

    void write(std::uint16_t port, std::string_view key,
               const std::optional<StartPlace>& start) const;
    [[nodiscard]] const LinkSetup& setup() const { return setup_; }
    [[nodiscard]] bool isBeside(std::string_view mod) const;
    [[nodiscard]] std::string writeCommand(std::string_view code);
    [[nodiscard]] std::string writeTests(const std::vector<TestScript>& scripts,
                                         const ReadModule& read);

private:
    std::filesystem::path folder_;
    LinkSetup setup_;
    unsigned lastCommand_ = 0;
    unsigned lastSuite_ = 0;
};

}  // namespace stagekit::link
