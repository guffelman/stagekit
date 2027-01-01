#pragma once

#include <filesystem>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

[[nodiscard]] bool createFile(const std::filesystem::path& path, ByteView data);

}
