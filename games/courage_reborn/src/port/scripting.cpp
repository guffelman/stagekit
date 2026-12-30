#include "port/scripting.hpp"

#include "courage/embedded.hpp"
#include "courage/mod/script_guide.hpp"

namespace stagekit::courage {

ScriptTemplates Scripting::templates() const {
    return {embedded::kActorScript, embedded::kStageScript, embedded::kFirstTest};
}

std::unique_ptr<IScriptGuide> Scripting::scriptGuide() const {
    return std::make_unique<ScriptGuide>();
}

}  // namespace stagekit::courage
