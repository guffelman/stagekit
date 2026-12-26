#include "courage/import/convert.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "courage/import/scene.hpp"
#include "courage/stage/room.hpp"
#include "stagekit/export/character.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/import/blender.hpp"
#include "stagekit/import/file_kinds.hpp"
#include "stagekit/preview/renderer.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr int kDrawnPixels = 512;
constexpr int kSmoothing = 4;
constexpr std::string_view kModelFolder = "bmdr";
constexpr std::string_view kModelName = "model.bmd";
constexpr std::array<std::pair<std::string_view, TextureFormat>, 5> kFormats{{
    {"CMPR", TextureFormat::CMPR},
    {"RGB5A3", TextureFormat::RGB5A3},
    {"RGBA8", TextureFormat::RGBA8},
    {"IA8", TextureFormat::IA8},
    {"I8", TextureFormat::I8},
}};

TextureFormat formatCalled(const std::string& name) {
    const auto found = std::ranges::find(kFormats, name, [](const auto& one) { return one.first; });
    if (found == kFormats.end()) {
        fail("there is no texture format {}, use CMPR, RGB5A3, RGBA8, IA8 or I8", name);
    }
    return found->second;
}

bool isSeeThrough(const Image& image) {
    return std::ranges::any_of(image.pixels,
                               [](const Color& pixel) { return pixel[3] >= 16 && pixel[3] < 240; });
}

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

void writePicture(const Image& image, const fs::path& target, const ConvertOptions& options) {
    const std::string kind = lowerExtension(target);
    if (kind == ".png") {
        writeFile(target, image.png(PngFormat::Rgba));
    } else if (kind == ".bti") {
        const TextureFormat format = !options.format.empty() ? formatCalled(options.format)
                                     : isSeeThrough(image)   ? TextureFormat::RGB5A3
                                                             : TextureFormat::CMPR;
        writeFile(target, encodeTexture(target.stem().string(), image, {.format = format}).write());
    } else {
        fail("a picture can become a .bti or .png, not {}", target.filename().string());
    }
}

Model readGameModel(const fs::path& file) {
    const Bytes data = readFile(file);
    if (lowerExtension(file) == ".bmd") {
        return Model::read(data);
    }
    const Archive archive = Archive::read(data);
    for (const auto& [name, held] : archive.files()) {
        if (name.ends_with(".bmd")) {
            return Model::read(held);
        }
    }
    fail("{} has no model in it", file.string());
}

void writeModel(const Model& model, const fs::path& target, const ConvertOptions& options) {
    const std::string kind = lowerExtension(target);
    const std::array<PlacedModel, 1> placed{{{model, Placement{}.matrix()}}};
    if (kind == ".bmd") {
        writeFile(target, model.write());
    } else if (kind == ".arc") {
        writeFile(target, modelArchive(model));
    } else if (kind == ".glb") {
        writeModels(target, placed);
    } else if (kind == ".blend") {
        convertToBlend(placed, target);
    } else if (kind == ".png" || kind == ".bti") {
        writePicture(drawModel(model, options.pixels > 0 ? options.pixels : kDrawnPixels), target,
                     options);
    } else {
        fail("a model can become a .bmd, .arc, .glb, .blend, .png or .bti, not {}",
             target.filename().string());
    }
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

Bytes modelArchive(const Model& model) {
    Archive archive;
    archive.add(std::string(kModelFolder), std::string(kModelName), model.write());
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

void convertFile(const fs::path& source, const fs::path& target, const ConvertOptions& options) {
    if (!fs::is_regular_file(source)) {
        fail("there is no file {}", source.string());
    }
    const std::string kind = lowerExtension(source);
    if (isPictureFile(source)) {
        writePicture(Image::read(source), target, options);
    } else if (kind == ".bti") {
        writePicture(Image::decode(Texture::read(source.stem().string(), readFile(source))), target,
                     options);
    } else if (kind == ".bmd" || kind == ".arc") {
        writeModel(readGameModel(source), target, options);
    } else if (isModelFile(source) && kind != ".blend" && lowerExtension(target) == ".blend") {
        convertToBlend(source, target);
    } else if (isModelFile(source)) {
        writeModel(gameModel(source, options.size), target, options);
    } else {
        fail("stagekit cannot convert {}. It reads models ({}, .bmd, .arc) and pictures ({}, .bti)",
             source.filename().string(), modelKinds(), pictureKinds());
    }
}

}  // namespace stagekit
