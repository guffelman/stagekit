#pragma once

#include "courage/stage/stage.hpp"
#include "stagekit/preview/renderer.hpp"

namespace stagekit::preview {

[[nodiscard]] Camera cameraBehind(const Spawn& spawn);
[[nodiscard]] Image render(const Room& room, int width, int height, const Camera& camera);

}  // namespace stagekit::preview
