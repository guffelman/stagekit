#pragma once

#include "courage/mod/mod.hpp"
#include "stagekit/plugin/mod_builder.hpp"

namespace stagekit::courage {

void writeWhole(const Mod& mod, const std::filesystem::path& folder);

class Mods final : public IModBuilder {
public:
    [[nodiscard]] std::filesystem::path featuresFolder() const override;
    [[nodiscard]] ShaderCode shaderCode(std::string_view snippet) const override;
    void writeMod(const IMod& mod, const std::filesystem::path& folder) const override;
    [[nodiscard]] std::string modFileType() const override { return "crm"; }
    void packMod(const std::filesystem::path& folder,
                 const std::filesystem::path& file) const override;
    [[nodiscard]] ModInfo readMod(const std::filesystem::path& folder) const override;
    [[nodiscard]] std::vector<std::filesystem::path> modFiles(
        const std::filesystem::path& folder) const override;
    [[nodiscard]] std::vector<std::string> modClaims(
        const std::filesystem::path& folder) const override;
};

}  // namespace stagekit::courage
