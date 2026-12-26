#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/level/project_info.hpp"
#include "stagekit/level/stage_light.hpp"

namespace stagekit::level {

inline constexpr std::string_view kModFolder = "mod";
inline constexpr std::string_view kPlayFolder = "play";

class Project {
public:
    explicit Project(const std::filesystem::path& chosen, std::filesystem::path shapes = {},
                     StageLight firstLight = {});

    [[nodiscard]] Project at(const std::filesystem::path& chosen) const;
    [[nodiscard]] Project create(const std::filesystem::path& chosen) const;
    [[nodiscard]] Project copyTo(const std::filesystem::path& chosen) const;

    [[nodiscard]] const std::filesystem::path& root() const { return root_; }
    [[nodiscard]] const std::filesystem::path& file() const { return file_; }
    [[nodiscard]] const ProjectInfo& info() const { return info_; }
    [[nodiscard]] bool isSaved() const { return std::filesystem::exists(file_); }
    [[nodiscard]] bool has(const std::string& stage) const;
    [[nodiscard]] std::filesystem::path folder(const std::string& stage) const;
    [[nodiscard]] std::filesystem::path modFolder() const { return root_ / kModFolder; }
    [[nodiscard]] std::filesystem::path playFolder() const { return root_ / kPlayFolder; }
    [[nodiscard]] std::vector<std::string> customStages() const;
    [[nodiscard]] const StageLight& firstLight() const { return firstLight_; }

    void setMod(const ModInfo& mod);
    void add(const std::string& stage);
    void leaveOut(const std::string& stage);

    [[nodiscard]] std::string createStage() const;
    std::filesystem::path addShape(const std::string& stage, std::string_view file) const;
    void addPaints(const std::string& stage) const;

private:
    void update(const std::function<void(ProjectInfo&)>& change);

    std::filesystem::path root_;
    std::filesystem::path file_;
    std::filesystem::path shapes_;
    StageLight firstLight_;
    ProjectInfo info_;
};

}  // namespace stagekit::level
