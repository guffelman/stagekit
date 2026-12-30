#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

#include "stagekit/formats/image.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

void append(void* out, void* data, int size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    static_cast<Bytes*>(out)->assign(bytes, bytes + size);
}

}  // namespace

Bytes Image::png(PngFormat format) const {
    const std::size_t channels = format == PngFormat::Rgba ? 4 : 3;
    Bytes packed;
    packed.reserve(pixels.size() * channels);
    for (const Color& pixel : pixels) {
        packed.insert(packed.end(), pixel.begin(),
                      pixel.begin() + static_cast<std::ptrdiff_t>(channels));
    }
    const int parts = static_cast<int>(channels);
    Bytes out;
    if (stbi_write_png_to_func(append, &out, width, height, parts, packed.data(), width * parts) ==
        0) {
        fail("cannot write a picture of {} by {} pixels", width, height);
    }
    return out;
}

void Image::savePng(const std::filesystem::path& path) const {
    writeFile(path, png(PngFormat::Rgb));
}

}  // namespace stagekit
