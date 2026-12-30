#pragma once

#include <functional>
#include <memory>

#include "stagekit/plugin/format.hpp"

namespace stagekit {

using ModelPicture = std::function<Image(const Asset& asset, const OptionValues& options)>;

[[nodiscard]] std::shared_ptr<const IFormat> pictureFormat(ModelPicture draw);

}  // namespace stagekit
