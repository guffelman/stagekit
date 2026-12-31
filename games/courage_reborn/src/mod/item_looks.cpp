#include "courage/mod/item_looks.hpp"

#include <format>
#include <nlohmann/json.hpp>

#include "courage/import/convert.hpp"
#include "stagekit/formats/image.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr float kHeldSize = 40;
constexpr int kPictureSize = 48;

Bytes picture(const Image& image) {
    return encodeIcon(squared(image).scaled(kPictureSize, kPictureSize)).write();
}

}  // namespace

std::string itemArchive(int number) { return std::format("OwnItem{}", number); }

std::string itemPicture(int number) { return std::format("items/{}.bti", number); }

ItemLooks itemLooks(std::string_view items, const fs::path& assets) {
    ItemLooks out;
    for (const nlohmann::json& item : parseJson(items)) {
        const int number = item.at("number");
        const nlohmann::json& look = item.at("picture");
        const bool isDrawn = look.is_string() && look.get<std::string>().empty();
        if (look.is_string() && !isDrawn) {
            out.pictures[itemPicture(number)] =
                picture(Image::read(safePath(assets, look.get<std::string>())));
        }
        if (!item.at("model").is_string()) {
            continue;
        }
        const Model model =
            gameModel(safePath(assets, item.at("model").get<std::string>()), kHeldSize);
        const std::string archive = std::format("res/Object/{}.arc", itemArchive(number));
        out.overrides[archive] = modelArchive(model, archive);
        if (isDrawn) {
            out.pictures[itemPicture(number)] = picture(drawModel(model, kPictureSize));
        }
    }
    return out;
}

}  // namespace stagekit
