#pragma once

#include <string>
#include <vector>

#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

struct ScriptProblem {
    unsigned line = 0;
    std::string text;
    bool operator==(const ScriptProblem&) const = default;
};

struct ScriptHint {
    std::string name;
    std::string detail;
    bool operator==(const ScriptHint&) const = default;
};

struct ScriptSpot {
    unsigned line = 0;
    unsigned column = 0;
};

class IScriptGuide {
public:
    virtual ~IScriptGuide() = default;

    [[nodiscard]] virtual std::vector<ScriptProblem> problems(const std::string& script,
                                                              const ScriptTexts& shared) = 0;
    [[nodiscard]] virtual std::vector<ScriptHint> hints(const std::string& script,
                                                        ScriptSpot spot) = 0;
};

}  // namespace stagekit
