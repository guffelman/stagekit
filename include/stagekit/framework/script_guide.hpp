#pragma once

#include <memory>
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

class ScriptGuide {
public:
    ScriptGuide();
    ~ScriptGuide();
    ScriptGuide(const ScriptGuide&) = delete;
    ScriptGuide& operator=(const ScriptGuide&) = delete;

    [[nodiscard]] std::vector<ScriptProblem> problems(const std::string& script,
                                                      const ScriptTexts& shared = {});
    [[nodiscard]] std::vector<ScriptHint> hints(const std::string& script, ScriptSpot spot);

private:
    class Checker;
    std::unique_ptr<Checker> checker_;
};

}  // namespace stagekit
