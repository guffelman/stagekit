#include "stagekit/plugin/picture_format.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include "stagekit/import/file_kinds.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::string_view, 4> kStarts{"\x89PNG", "\xFF\xD8", "BM", "8BPS"};
constexpr const char* kPixels = "--pixels";
constexpr std::array<std::uint8_t, 6> kTgaKinds{1, 2, 3, 9, 10, 11};

bool isTga(ByteView start) {
    return start.size() > 2 && start[1] <= 1 &&
           std::ranges::find(kTgaKinds, start[2]) != kTgaKinds.end();
}

class PictureFormat final : public IFormat {
public:
    explicit PictureFormat(ModelPicture draw) : draw_(std::move(draw)) {}

    FormatInfo info() const override {
        return {.id = "picture",
                .title = "Pictures",
                .reads = pictureEndings(),
                .writes = {".png"},
                .options = {{kPixels, "how wide a picture of a model gets"}}};
    }

    bool recognises(ByteView start) const override {
        const std::string_view text(reinterpret_cast<const char*>(start.data()), start.size());
        return isTga(start) ||
               std::ranges::any_of(kStarts, [&](auto one) { return text.starts_with(one); });
    }

    Asset read(const std::filesystem::path& file, const OptionValues&) const override {
        return {file, PictureAsset{Image::read(file)}, {}};
    }

    std::vector<std::string> write(const Asset& asset, const std::filesystem::path& file,
                                   const OptionValues& options) const override {
        const auto* picture = std::get_if<PictureAsset>(&asset.content);
        if (picture != nullptr && options.contains(kPixels)) {
            fail("{} is only for a picture of a model", kPixels);
        }
        const Image image = picture != nullptr ? picture->image : draw_(asset, options);
        writeFile(file, image.png(PngFormat::Rgba));
        return {};
    }

private:
    ModelPicture draw_;
};

}  // namespace

std::shared_ptr<const IFormat> pictureFormat(ModelPicture draw) {
    return std::make_shared<PictureFormat>(std::move(draw));
}

}  // namespace stagekit
