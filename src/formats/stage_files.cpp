#include "formats/stage_files.hpp"

namespace stagekit {

std::vector<std::filesystem::path> modStages(const std::filesystem::path& mod) {
    const std::filesystem::path folder = mod / kModStages;
    std::vector<std::filesystem::path> out;
    if (!std::filesystem::is_directory(folder)) {
        return out;
    }
    for (const auto& stage : std::filesystem::directory_iterator(folder)) {
        out.push_back(stage.path());
    }
    return out;
}

}  // namespace stagekit
