#include "mod/shader_code.hpp"

#include <format>
#include <string>

#include "courage/embedded.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit::courage {

bool movesVertices(std::string_view snippet) {
    return snippet.find("INJECT_BEFORE_TRANSFORM") != std::string_view::npos;
}

ShaderCode shaderCode(std::string_view snippet) {
    const bool vertex = movesVertices(snippet);
    ShaderCode code{.metal = std::string(vertex ? embedded::kVertexMetal : embedded::kPixelMetal),
                    .hlsl = std::string(vertex ? embedded::kVertexHlsl : embedded::kPixelHlsl),
                    .vertex = vertex};
    replaceAll(code.metal, "@snippet@", snippet);
    replaceAll(code.hlsl, "@snippet@", snippet);
    return code;
}

std::string onlyWorld(std::string_view snippet) {
    return std::format("if (u_fogParams.x != 0.0) {{\n{}\n}}\n", snippet);
}

}  // namespace stagekit::courage
