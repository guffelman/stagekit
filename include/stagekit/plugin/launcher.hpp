#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include "stagekit/framework/start_place.hpp"
#include "stagekit/plugin/mod.hpp"
#include "stagekit/plugin/saves.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {

class GameLink;

struct Launch {
    std::shared_ptr<const IMod> mod;
    std::vector<std::filesystem::path> otherMods;
    StartPlace start;
    std::filesystem::path program;
    std::filesystem::path disc;
    std::filesystem::path home;
    std::filesystem::path gameFiles;
    std::filesystem::path projectFiles;
    std::optional<SaveChoice> save;
    GameLink* link = nullptr;
};

class ILauncher {
public:
    virtual ~ILauncher() = default;

    [[nodiscard]] virtual std::vector<std::filesystem::path> defaultPaths() const = 0;
    [[nodiscard]] virtual std::filesystem::path findProgram(
        const std::filesystem::path& chosen) const = 0;
    [[nodiscard]] virtual Command prepare(const Launch& launch) const = 0;
    virtual void refresh(const IMod& mod, const std::filesystem::path& home) const = 0;
    virtual void installLink(GameLink& link, const std::filesystem::path& program) const = 0;
};

}  // namespace stagekit
