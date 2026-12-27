#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "stagekit/framework/mod_info.hpp"

namespace stagekit {

struct ModChange {
    bool any = false;
    bool files = false;
    bool textures = false;
};

class IMod {
public:
    virtual ~IMod() = default;

    [[nodiscard]] virtual const ModInfo& info() const = 0;
    [[nodiscard]] virtual std::unique_ptr<IMod> copy() const = 0;
    [[nodiscard]] virtual ModChange changedFrom(const IMod& before) const = 0;
    virtual void replaceScript(std::string_view text, const std::string& with) = 0;
};

}  // namespace stagekit
