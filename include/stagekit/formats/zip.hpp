#pragma once

#include <map>
#include <string>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] Bytes writeZip(const std::map<std::string, Bytes>& files);

}  // namespace stagekit
