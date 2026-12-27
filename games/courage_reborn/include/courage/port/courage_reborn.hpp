#pragma once

#include "stagekit/framework/framework.hpp"

namespace stagekit {

class CourageReborn final : public IFramework {
public:
    [[nodiscard]] std::string id() const override { return "courage-reborn"; }
    [[nodiscard]] std::string title() const override { return "Courage Reborn"; }
    [[nodiscard]] ScriptTemplates templates() const override;
    [[nodiscard]] std::unique_ptr<IScriptGuide> scriptGuide() const override;
    [[nodiscard]] std::filesystem::path featuresFolder() const override;
    [[nodiscard]] ShaderCode shaderCode(std::string_view snippet) const override;
    void writeMod(const Mod& mod, const std::filesystem::path& folder) const override;
    [[nodiscard]] std::string modFileType() const override { return "crm"; }
    void packMod(const std::filesystem::path& folder,
                 const std::filesystem::path& file) const override;
    [[nodiscard]] ModInfo readMod(const std::filesystem::path& folder) const override;
    [[nodiscard]] std::vector<std::filesystem::path> modFiles(
        const std::filesystem::path& folder) const override;
    [[nodiscard]] std::vector<std::string> modClaims(
        const std::filesystem::path& folder) const override;

    [[nodiscard]] std::vector<std::filesystem::path> defaultPaths() const override;
    [[nodiscard]] std::filesystem::path findProgram(
        const std::filesystem::path& chosen) const override;
    [[nodiscard]] std::filesystem::path savesFolder(
        const std::filesystem::path& program) const override;
    [[nodiscard]] bool isSave(const std::filesystem::path& file) const override;
    [[nodiscard]] std::vector<SavedGame> savedGames(
        const std::filesystem::path& file) const override;
    [[nodiscard]] GameOptions readOptions(const GamePlace& place) const override;
    void setOption(const GamePlace& place, const std::string& id,
                   const OptionValue& value) const override;
    [[nodiscard]] GameOptions readModOptions(const std::filesystem::path& home,
                                             const std::filesystem::path& folder) const override;
    void setModOption(const std::filesystem::path& home, const std::filesystem::path& folder,
                      const std::string& id, const OptionValue& value) const override;
    void resetModOptions(const std::filesystem::path& home,
                         const std::filesystem::path& folder) const override;
    [[nodiscard]] Command prepare(const Launch& launch) const override;
    void refresh(const Mod& mod, const std::filesystem::path& home) const override;
    void installLink(GameLink& link, const std::filesystem::path& program) const override;
    [[nodiscard]] LogLine readLogLine(std::string_view line) const override;
    [[nodiscard]] std::optional<std::string> findProblem(std::string_view line) const override;
    [[nodiscard]] std::optional<Crash> findCrash(
        const std::filesystem::path& home, std::filesystem::file_time_type since) const override;
    [[nodiscard]] std::string explainCrash(const Crash& crash, const Doing& doing) const override;
};

}  // namespace stagekit
