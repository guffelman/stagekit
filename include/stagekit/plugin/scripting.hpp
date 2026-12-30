#pragma once

#include <memory>
#include <string_view>

#include "stagekit/framework/script_guide.hpp"

namespace stagekit {

struct ScriptTemplates {
    std::string_view actor;
    std::string_view stage;
    std::string_view test;
};

class IScripting {
public:
    virtual ~IScripting() = default;

    [[nodiscard]] virtual ScriptTemplates templates() const = 0;
    [[nodiscard]] virtual std::unique_ptr<IScriptGuide> scriptGuide() const = 0;
};

}  // namespace stagekit
