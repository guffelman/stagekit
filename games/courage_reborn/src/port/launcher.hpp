#pragma once

#include "stagekit/plugin/launcher.hpp"

namespace stagekit::courage {

class Launcher final : public ILauncher {
public:
    [[nodiscard]] std::vector<std::filesystem::path> defaultPaths() const override;
    [[nodiscard]] std::filesystem::path findProgram(
        const std::filesystem::path& chosen) const override;
    [[nodiscard]] Command prepare(const Launch& launch) const override;
    void refresh(const IMod& mod, const std::filesystem::path& home) const override;
    void installLink(GameLink& link, const std::filesystem::path& program) const override;
};

}  // namespace stagekit::courage
