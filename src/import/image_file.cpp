#include "stagekit/import/image_file.hpp"

#include <algorithm>
#include <limits>
#include <memory>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_ONLY_PSD
#include <stb_image.h>

#include "stagekit/utility/files.hpp"

namespace stagekit::importer {

Image decodeImage(ByteView data) {
    if (data.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        fail("an image file is larger than 2 GB");
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(data.data(), static_cast<int>(data.size()), &width, &height,
                              &channels, 4),
        &stbi_image_free);
    if (!pixels || width <= 0 || height <= 0) {
        const char* const reason = pixels ? "it has no pixels" : stbi_failure_reason();
        fail("cannot read an image ({}), use PNG or JPEG of at most {} pixels a side",
             reason != nullptr ? reason : "it is damaged", STBI_MAX_DIMENSIONS);
    }
    Image out(width, height);
    for (std::size_t index = 0; index < out.pixels.size(); ++index) {
        std::copy_n(pixels.get() + index * 4, 4, out.pixels[index].begin());
    }
    return out;
}

}  // namespace stagekit::importer

namespace stagekit {

Image Image::read(const std::filesystem::path& path) {
    try {
        return importer::decodeImage(readFile(path));
    } catch (const Error& error) {
        fail("{}: {}", path.filename().string(), error.what());
    }
}

}  // namespace stagekit
