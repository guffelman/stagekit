#include "courage/import/gamecube_format.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "courage/import/convert.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/texture_encoder.hpp"
#include "stagekit/import/file_kinds.hpp"
#include "stagekit/plugin/gltf_format.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

constexpr int kDrawnPixels = 512;
constexpr float kMetersPerUnit = 1 / kUnitsPerMeter;
constexpr std::string_view kModelMagic = "J3D2";
constexpr std::string_view kArchiveMagic = "RARC";
constexpr std::string_view kPackedMagic = "Yaz0";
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

bool isGameModel(const fs::path& file) {
    const std::string kind = lowerExtension(file);
    return kind == ".bmd" || kind == ".arc";
}

AssetMaterial assetMaterial(const Material& material,
                            const std::vector<std::optional<std::size_t>>& pictures) {
    AssetMaterial out;
    out.name = material.name;
    out.bothSides = true;
    out.alpha = AlphaMode::Mask;
    if (const auto slot = material.baseTexture()) {
        out.colorPicture = pictures.at(*slot);
    }
    return out;
}

AssetMesh assetMesh(const Mesh& mesh, const std::vector<Matrix>& bones) {
    AssetMesh out;
    out.material = mesh.material;
    out.hasNormals = mesh.hasNormals;
    out.hasColors[0] = mesh.hasColors[0];
    out.uvSets = mesh.hasUvs[1] ? 2 : 1;
    out.vertices = mesh.vertices;
    for (std::size_t index = 0; index < out.vertices.size(); ++index) {
        const std::size_t bone = index < mesh.matrixIndices.size() ? mesh.matrixIndices[index] : 0;
        const Matrix place = bone < bones.size() ? bones[bone] : Matrix();
        Vertex& vertex = out.vertices[index];
        vertex.position = place.point(vertex.position) * kMetersPerUnit;
        vertex.normal = normalized(place.direction(vertex.normal));
        out.triangles.push_back(static_cast<std::uint32_t>(index));
    }
    for (std::size_t corner = 0; corner + 2 < out.vertices.size(); corner += 3) {
        std::swap(out.vertices[corner + 1], out.vertices[corner + 2]);
    }
    return out;
}

Asset assetOf(const Model& model, const fs::path& file) {
    ModelAsset out;
    std::vector<std::string> lost;
    std::vector<std::optional<std::size_t>> pictures;
    for (const Texture& texture : model.textures) {
        if (texture.external()) {
            pictures.emplace_back();
            continue;
        }
        pictures.emplace_back(out.pictures.size());
        out.pictures.push_back({"", Image::decode(texture)});
    }
    for (const Material& material : model.materials) {
        out.materials.push_back(assetMaterial(material, pictures));
    }
    AssetPart part{.name = "model 1"};
    const std::vector<Matrix> bones = model.skeleton.skinMatrices(model.skeleton.rest());
    for (const Mesh& mesh : model.meshes) {
        part.meshes.push_back(assetMesh(mesh, bones));
    }
    out.parts.push_back(std::move(part));
    if (model.skeleton.joints.size() > 1) {
        lost.emplace_back("the skeleton");
    }
    if (std::ranges::any_of(model.materials, [](const Material& material) {
            return std::ranges::count_if(material.textures,
                                         [](const auto& slot) { return slot.has_value(); }) > 1;
        })) {
        lost.emplace_back("all but the first picture of a material");
    }
    return {file, std::move(out), std::move(lost)};
}

Model modelOf(const Asset& asset, float size) {
    if (isGameModel(asset.source)) {
        return readGameModel(asset.source);
    }
    if (isModelFile(asset.source)) {
        return gameModel(asset.source, size);
    }
    const TemporaryFolder work;
    const fs::path exported = work.path() / "model.glb";
    writeGltf(std::get<ModelAsset>(asset.content), exported);
    return gameModel(exported, size);
}

void writePicture(const Image& image, const fs::path& file, const OptionValues& options) {
    const auto wanted = options.find("--format");
    TextureFormat format = isSeeThrough(image) ? TextureFormat::RGB5A3 : TextureFormat::CMPR;
    if (wanted != options.end()) {
        format = formatCalled(wanted->second);
    }
    writeFile(file, encodeTexture(file.stem().string(), image, {.format = format}).write());
}

class GameCubeFormat final : public IFormat {
public:
    FormatInfo info() const override {
        return {.id = "gamecube",
                .title = "GameCube models and pictures",
                .reads = {".bmd", ".arc", ".bti"},
                .writes = {".bmd", ".arc", ".bti"},
                .options = {{"--size", "how many units the longest side of a model gets"},
                            {"--pixels", "how wide a picture of a model gets"},
                            {"--format", "CMPR, RGB5A3, RGBA8, IA8 or I8"}}};
    }

    bool recognises(ByteView start) const override {
        const std::string_view text(reinterpret_cast<const char*>(start.data()), start.size());
        return text.starts_with(kModelMagic) || text.starts_with(kArchiveMagic) ||
               text.starts_with(kPackedMagic);
    }

    Asset read(const fs::path& file, const OptionValues&) const override {
        if (lowerExtension(file) == ".bti") {
            const Texture texture = Texture::read(file.stem().string(), readFile(file));
            return {file, PictureAsset{Image::decode(texture)}, {}};
        }
        return assetOf(readGameModel(file), file);
    }

    std::vector<std::string> write(const Asset& asset, const fs::path& file,
                                   const OptionValues& options) const override {
        const auto* picture = std::get_if<PictureAsset>(&asset.content);
        const std::string kind = lowerExtension(file);
        if (kind == ".bti") {
            writePicture(picture != nullptr ? picture->image : drawAsset(asset, options), file,
                         options);
            return {};
        }
        if (picture != nullptr) {
            fail("a picture cannot become a model like {}", file.filename().string());
        }
        const Model model = modelOf(asset, static_cast<float>(numberIn(options, "--size", 0)));
        writeFile(file, kind == ".arc" ? modelArchive(model) : model.write());
        const bool usedSource = isGameModel(asset.source) || isModelFile(asset.source);
        return usedSource ? std::vector<std::string>() : asset.lost;
    }
};

}  // namespace

Image drawAsset(const Asset& asset, const OptionValues& options) {
    const float size = static_cast<float>(numberIn(options, "--size", 0));
    return drawModel(modelOf(asset, size), numberIn(options, "--pixels", kDrawnPixels));
}

std::shared_ptr<const IFormat> gameCubeFormat() { return std::make_shared<GameCubeFormat>(); }

}  // namespace stagekit
