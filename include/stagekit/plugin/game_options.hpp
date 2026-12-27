#pragma once

#include <filesystem>
#include <string>

#include "stagekit/framework/options.hpp"

namespace stagekit {

struct GamePlace {
    std::filesystem::path program;
    std::filesystem::path home;
};

class IGameOptions {
public:
    virtual ~IGameOptions() = default;

    [[nodiscard]] virtual GameOptions readOptions(const GamePlace& place) const = 0;
    virtual void setOption(const GamePlace& place, const std::string& id,
                           const OptionValue& value) const = 0;
    [[nodiscard]] virtual GameOptions readModOptions(const std::filesystem::path& home,
                                                     const std::filesystem::path& folder) const = 0;
    virtual void setModOption(const std::filesystem::path& home,
                              const std::filesystem::path& folder, const std::string& id,
                              const OptionValue& value) const = 0;
    virtual void resetModOptions(const std::filesystem::path& home,
                                 const std::filesystem::path& folder) const = 0;
};

}  // namespace stagekit
