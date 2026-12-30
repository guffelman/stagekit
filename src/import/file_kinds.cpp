#include "stagekit/import/file_kinds.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 11> kModels{
    ".blend", ".glb", ".gltf", ".fbx", ".obj", ".ply", ".stl", ".usd", ".usda", ".usdc", ".usdz"};
constexpr std::array<std::string_view, 6> kPictures{".png", ".jpg", ".jpeg",
                                                    ".tga", ".bmp", ".psd"};

std::string listed(std::span<const std::string_view> kinds) {
    std::string out;
    for (const std::string_view kind : kinds) {
        out += out.empty() ? "" : ", ";
        out += kind;
    }
    return out;
}

}  // namespace

bool isModelFile(const std::filesystem::path& file) {
    return std::ranges::find(kModels, lowerExtension(file)) != kModels.end();
}

bool isPictureFile(const std::filesystem::path& file) {
    return std::ranges::find(kPictures, lowerExtension(file)) != kPictures.end();
}

std::vector<std::string> modelEndings() { return {kModels.begin(), kModels.end()}; }

std::vector<std::string> pictureEndings() { return {kPictures.begin(), kPictures.end()}; }

std::string modelKinds() { return listed(kModels); }

std::string pictureKinds() { return listed(kPictures); }

}  // namespace stagekit
