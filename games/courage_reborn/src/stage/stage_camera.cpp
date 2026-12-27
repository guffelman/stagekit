#include "courage/stage/stage_camera.hpp"

#include <algorithm>

#include "stagekit/utility/error.hpp"

namespace stagekit {

std::uint8_t cameraNumber(std::string_view name) {
    const auto found = std::ranges::find(kStageCameras, name, &StageCamera::name);
    if (found == kStageCameras.end()) {
        fail("there is no camera called '{}'", name);
    }
    return static_cast<std::uint8_t>(found - kStageCameras.begin());
}

}  // namespace stagekit
