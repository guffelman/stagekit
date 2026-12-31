#include "courage/import/convert.hpp"

#include <algorithm>

#include "courage/import/scene.hpp"
#include "courage/import/texture_list.hpp"
#include "courage/stage/room.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/preview/renderer.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr int kSmoothing = 4;
constexpr std::string_view kModelFolder = "bmdr";
constexpr std::string_view kModelName = "model.bmd";
Image trimmed(const Image& image) {
    int left = image.width;
    int top = image.height;
    int right = 0;
    int bottom = 0;
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            if (image.at(x, y)[3] > 0) {
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x + 1);
                bottom = std::max(bottom, y + 1);
            }
        }
    }
    if (right <= left) {
        return image;
    }
    Image out(right - left, bottom - top);
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            out.at(x - left, y - top) = image.at(x, y);
        }
    }
    return out;
}

}  // namespace

Model gameModel(const fs::path& file, float size) {
    ModelBatch whole;
    for (const SceneObject& object : Scene::read(file, Lighting::World).objects) {
        if (object.drawn) {
            whole.add(object.model, object.matrix);
        }
    }
    const Bounds bounds = whole.model().bounds();
    if (bounds.empty()) {
        fail("{} holds nothing to show", file.filename().string());
    }
    if (size <= 0) {
        return whole.model();
    }
    const Vec3 wide = bounds.size();
    const float scale = size / std::max({wide.x, wide.y, wide.z});
    const Vec3 middle = bounds.center();
    ModelBatch out;
    out.add(whole.model(), Placement{.position = Vec3{middle.x, bounds.low.y, middle.z} * -scale,
                                     .scale = {scale, scale, scale}}
                               .matrix());
    return out.model();
}

Bytes modelArchive(const Model& model, std::string_view place) {
    Archive archive;
    archive.add(std::string(kModelFolder), std::string(kModelName), model.write());
    addTextureList(archive, std::string(kModelName), model, place);
    return archive.write();
}

Image drawModel(const Model& model, int pixels) {
    const int side = pixels * kSmoothing;
    Image out = squared(trimmed(preview::renderCutout(model, side, side))).scaled(pixels, pixels);
    for (Color& pixel : out.pixels) {
        for (std::size_t channel = 0; channel < 3 && pixel[3] > 0; ++channel) {
            pixel[channel] =
                static_cast<std::uint8_t>(std::min(255, pixel[channel] * 255 / pixel[3]));
        }
    }
    return out;
}

Image squared(const Image& image) {
    const int side = std::max(image.width, image.height);
    Image out(side, side, {0, 0, 0, 0});
    out.paste(image, (side - image.width) / 2, (side - image.height) / 2);
    return out;
}

}  // namespace stagekit
