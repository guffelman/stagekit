#include "stagekit/framework/item_looks.hpp"

#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>

#include "formats/texture_encoder.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/image.hpp"
#include "stagekit/import/scene.hpp"
#include "stagekit/stage/room.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr float kHeldSize = 40;
constexpr int kPictureSize = 48;

Bytes heldModel(const fs::path& file) {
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
    const Vec3 size = bounds.high - bounds.low;
    const float scale = kHeldSize / std::max({size.x, size.y, size.z});
    const Vec3 middle = (bounds.low + bounds.high) * 0.5F;
    ModelBatch held;
    held.add(whole.model(), Placement{.position = Vec3{middle.x, bounds.low.y, middle.z} * -scale,
                                      .scale = {scale, scale, scale}}
                                .matrix());
    Archive archive;
    archive.add("bmdr", "model.bmd", held.model().write());
    return archive.write();
}

Bytes boxPicture(const fs::path& file) {
    const Image image = Image::read(file);
    const int side = std::max(image.width, image.height);
    Image square(side, side, {0, 0, 0, 0});
    square.paste(image, (side - image.width) / 2, (side - image.height) / 2);
    return encodeIcon(square.scaled(kPictureSize, kPictureSize)).write();
}

}  // namespace

std::string itemArchive(int number) { return std::format("OwnItem{}", number); }

std::string itemPicture(int number) { return std::format("items/{}.bti", number); }

ItemLooks itemLooks(std::string_view items, const fs::path& assets) {
    ItemLooks out;
    for (const nlohmann::json& item : nlohmann::json::parse(items)) {
        const int number = item.at("number");
        if (const auto& model = item.at("model"); model.is_string()) {
            out.overrides[std::format("res/Object/{}.arc", itemArchive(number))] =
                heldModel(safePath(assets, model.get<std::string>()));
        }
        if (const auto& picture = item.at("picture"); picture.is_string()) {
            out.pictures[itemPicture(number)] =
                boxPicture(safePath(assets, picture.get<std::string>()));
        }
    }
    return out;
}

}  // namespace stagekit
