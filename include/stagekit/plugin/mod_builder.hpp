#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/plugin/mod.hpp"

namespace stagekit {

struct ShaderCode {
    std::string metal;
    std::string hlsl;
    bool vertex = false;
};

class IModBuilder {
public:
    virtual ~IModBuilder() = default;

    [[nodiscard]] virtual std::filesystem::path featuresFolder() const = 0;
    [[nodiscard]] virtual ShaderCode shaderCode(std::string_view snippet) const = 0;
    virtual void writeMod(const IMod& mod, const std::filesystem::path& folder) const = 0;
    [[nodiscard]] virtual std::string modFileType() const = 0;
    virtual void packMod(const std::filesystem::path& folder,
                         const std::filesystem::path& file) const = 0;
    [[nodiscard]] virtual ModInfo readMod(const std::filesystem::path& folder) const = 0;
    [[nodiscard]] virtual std::vector<std::filesystem::path> modFiles(
        const std::filesystem::path& folder) const = 0;
    [[nodiscard]] virtual std::vector<std::string> modClaims(
        const std::filesystem::path& folder) const = 0;
};

}  // namespace stagekit
