#pragma once

#include "stagekit/formats/image.hpp"

namespace stagekit::importer {

[[nodiscard]] Image decodeImage(ByteView data);

}  // namespace stagekit::importer
