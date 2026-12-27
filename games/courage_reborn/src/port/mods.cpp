#include "port/mods.hpp"

#include "courage/mod/built_mod.hpp"
#include "courage/mod/features.hpp"
#include "mod/mod_files.hpp"
#include "mod/other_mods.hpp"
#include "mod/shader_code.hpp"
#include "mod/texture_files.hpp"

namespace stagekit::courage {

namespace fs = std::filesystem;

void writeWhole(const Mod& mod, const fs::path& folder) {
    writeMod(mod, folder);
    writeTextures(mod, folder);
}

ShaderCode Mods::shaderCode(std::string_view snippet) const { return courage::shaderCode(snippet); }

fs::path Mods::featuresFolder() const { return courage::featuresFolder(); }

void Mods::writeMod(const IMod& mod, const fs::path& folder) const {
    writeWhole(courageMod(mod), folder);
}

ModInfo Mods::readMod(const fs::path& folder) const { return courage::readMod(folder); }

std::vector<fs::path> Mods::modFiles(const fs::path& folder) const {
    return courage::modFiles(folder);
}

void Mods::packMod(const fs::path& folder, const fs::path& file) const {
    courage::packMod(folder, file);
}

std::vector<std::string> Mods::modClaims(const fs::path& folder) const {
    return courage::modClaims(folder);
}

}  // namespace stagekit::courage
