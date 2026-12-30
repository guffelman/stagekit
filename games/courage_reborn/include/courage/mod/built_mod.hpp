#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "courage/mod/mod.hpp"
#include "stagekit/plugin/mod.hpp"

namespace stagekit {

class BuiltMod final : public IMod {
public:
    explicit BuiltMod(Mod mod) : mod_(std::move(mod)) {}

    [[nodiscard]] const Mod& mod() const { return mod_; }
    [[nodiscard]] const ModInfo& info() const override { return mod_.info; }
    [[nodiscard]] std::unique_ptr<IMod> copy() const override;
    [[nodiscard]] ModChange changedFrom(const IMod& before) const override;
    void replaceScript(std::string_view text, const std::string& with) override;

private:
    Mod mod_;
};

[[nodiscard]] const Mod& courageMod(const IMod& mod);

}  // namespace stagekit
