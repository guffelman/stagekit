#include "games/built_in.hpp"

#include "courage/port/courage_reborn.hpp"

namespace stagekit {

Frameworks builtInFrameworks() {
    Frameworks out;
    out.push_back(std::make_unique<CourageReborn>());
    return out;
}

}  // namespace stagekit
