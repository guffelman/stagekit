#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/save_card.hpp"
#include "stagekit/framework/crash.hpp"
#include "stagekit/framework/log_line.hpp"
#include "stagekit/framework/mod.hpp"
#include "stagekit/framework/options.hpp"
#include "stagekit/framework/script_guide.hpp"
#include "stagekit/framework/start_place.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {

class GameLink;

struct ShaderCode {
    std::string metal;
    std::string hlsl;
    bool vertex = false;
};

struct SaveChoice {
    std::filesystem::path file;
    unsigned slot = 0;
};

struct Launch {
    Mod mod;
    std::vector<std::filesystem::path> otherMods;
    StartPlace start;
    std::filesystem::path program;
    std::filesystem::path disc;
    std::filesystem::path home;
    std::filesystem::path gameFiles;
    std::optional<SaveChoice> save;
    GameLink* link = nullptr;
};

struct GamePlace {
    std::filesystem::path program;
    std::filesystem::path home;
};

struct ScriptTemplates {
    std::string_view actor;
    std::string_view stage;
    std::string_view test;
};

class IFramework {
public:
    virtual ~IFramework() = default;

    [[nodiscard]] virtual std::string id() const = 0;
    [[nodiscard]] virtual std::string title() const = 0;
    [[nodiscard]] virtual ScriptTemplates templates() const = 0;
    [[nodiscard]] virtual std::unique_ptr<IScriptGuide> scriptGuide() const = 0;
    [[nodiscard]] virtual std::filesystem::path featuresFolder() const = 0;
    [[nodiscard]] virtual ShaderCode shaderCode(std::string_view snippet) const = 0;
    virtual void writeMod(const Mod& mod, const std::filesystem::path& folder) const = 0;

    [[nodiscard]] virtual std::string modFileType() const = 0;
    virtual void packMod(const std::filesystem::path& folder,
                         const std::filesystem::path& file) const = 0;

    [[nodiscard]] virtual ModInfo readMod(const std::filesystem::path& folder) const = 0;
    [[nodiscard]] virtual std::vector<std::filesystem::path> modFiles(
        const std::filesystem::path& folder) const = 0;

    [[nodiscard]] virtual std::vector<std::string> modClaims(
        const std::filesystem::path& folder) const = 0;

    [[nodiscard]] virtual std::vector<std::filesystem::path> defaultPaths() const = 0;
    [[nodiscard]] virtual std::filesystem::path findProgram(
        const std::filesystem::path& chosen) const = 0;
    [[nodiscard]] virtual std::filesystem::path savesFolder(
        const std::filesystem::path& program) const = 0;
    [[nodiscard]] virtual bool isSave(const std::filesystem::path& file) const = 0;
    [[nodiscard]] virtual std::vector<SavedGame> savedGames(
        const std::filesystem::path& file) const = 0;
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
    [[nodiscard]] virtual Command prepare(const Launch& launch) const = 0;
    virtual void refresh(const Mod& mod, const std::filesystem::path& home) const = 0;
    virtual void installLink(GameLink& link, const std::filesystem::path& program) const = 0;
    [[nodiscard]] virtual LogLine readLogLine(std::string_view line) const = 0;
    [[nodiscard]] virtual std::optional<std::string> findProblem(std::string_view line) const = 0;
    [[nodiscard]] virtual std::optional<Crash> findCrash(
        const std::filesystem::path& home, std::filesystem::file_time_type since) const = 0;
    [[nodiscard]] virtual std::string explainCrash(const Crash& crash,
                                                   const Doing& doing) const = 0;
};

using Frameworks = std::vector<std::unique_ptr<const IFramework>>;

}  // namespace stagekit
