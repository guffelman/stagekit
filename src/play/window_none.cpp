#include "stagekit/play/window.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit::play {

void captureWindow(long, const std::filesystem::path&) {
    fail("pictures of the game only work on macOS for now");
}

}  // namespace stagekit::play
