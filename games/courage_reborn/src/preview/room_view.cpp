#include "courage/preview/room_view.hpp"

namespace stagekit::preview {
namespace {

constexpr float kEyeHeight = 170;
constexpr float kBehind = 500;

}  // namespace

Camera cameraBehind(const Spawn& spawn) {
    const Vec3 ahead = Placement{{}, {0, spawn.yaw, 0}}.matrix().direction({0, 0, 1});
    Camera camera;
    camera.eye = spawn.position + ahead * -kBehind + Vec3{0, kEyeHeight * 1.6F, 0};
    camera.target = spawn.position + ahead * kBehind + Vec3{0, kEyeHeight, 0};
    return camera;
}

Image render(const Room& room, int width, int height, const Camera& camera) {
    Renderer renderer(width, height, camera);
    for (const ModelBatch& batch : room.models()) {
        renderer.draw(batch.model());
    }
    return renderer.image();
}

}  // namespace stagekit::preview
