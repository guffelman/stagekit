#pragma once

#include "stagekit/plugin/scripting.hpp"

namespace stagekit::courage {

class Scripting final : public IScripting {
public:
    [[nodiscard]] ScriptTemplates templates() const override;
    [[nodiscard]] std::unique_ptr<IScriptGuide> scriptGuide() const override;
};

}  // namespace stagekit::courage
