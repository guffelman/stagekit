#pragma once

#include "stagekit/plugin/game_options.hpp"

namespace stagekit::courage {

class Options final : public IGameOptions {
public:
    [[nodiscard]] GameOptions readOptions(const GamePlace& place) const override;
    void setOption(const GamePlace& place, const std::string& id,
                   const OptionValue& value) const override;
    [[nodiscard]] GameOptions readModOptions(const std::filesystem::path& home,
                                             const std::filesystem::path& folder) const override;
    void setModOption(const std::filesystem::path& home, const std::filesystem::path& folder,
                      const std::string& id, const OptionValue& value) const override;
    void resetModOptions(const std::filesystem::path& home,
                         const std::filesystem::path& folder) const override;
};

}  // namespace stagekit::courage
