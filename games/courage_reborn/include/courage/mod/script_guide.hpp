#pragma once

#include <memory>
#include <string>
#include <vector>

#include "stagekit/framework/script_guide.hpp"

namespace stagekit {

class ScriptGuide final : public IScriptGuide {
public:
    ScriptGuide();
    ~ScriptGuide() override;
    ScriptGuide(const ScriptGuide&) = delete;
    ScriptGuide& operator=(const ScriptGuide&) = delete;

    [[nodiscard]] std::vector<ScriptProblem> problems(const std::string& script,
                                                      const ScriptTexts& shared = {}) override;
    [[nodiscard]] std::vector<ScriptHint> hints(const std::string& script,
                                                ScriptSpot spot) override;

private:
    class Checker;
    std::unique_ptr<Checker> checker_;
};

}  // namespace stagekit
