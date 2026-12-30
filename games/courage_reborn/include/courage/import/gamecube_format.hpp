#pragma once

#include <memory>

#include "stagekit/plugin/format.hpp"

namespace stagekit {

[[nodiscard]] Image drawAsset(const Asset& asset, const OptionValues& options);
[[nodiscard]] std::shared_ptr<const IFormat> gameCubeFormat();

}  // namespace stagekit
