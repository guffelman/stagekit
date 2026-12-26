#include "framework/courage_reborn/shader_code.hpp"

#include <format>
#include <string>

#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"

namespace stagekit::courage {

bool movesVertices(std::string_view snippet) {
    return snippet.find("INJECT_BEFORE_TRANSFORM") != std::string_view::npos;
}

ShaderCode shaderCode(std::string_view snippet) {
    const bool vertex = movesVertices(snippet);
    std::string metal(vertex ? embedded::kVertexShader : embedded::kPixelShader);
    replaceAll(metal, "@snippet@", snippet);
    return {std::move(metal), vertex};
}

std::string onlyWorld(std::string_view snippet) {
    return std::format("if (u_fogParams.x != 0.0) {{\n{}\n}}\n", snippet);
}

}  // namespace stagekit::courage
