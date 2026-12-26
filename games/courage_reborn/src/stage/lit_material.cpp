#include "stage/lit_material.hpp"

#include <algorithm>

#include "stagekit/formats/image.hpp"
#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/tev_stage.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kColorSource = 1;
constexpr std::size_t kShadeSource = 5;
constexpr std::uint8_t kFromVertex = 1;
constexpr std::uint8_t kSecondUvs = 5;
constexpr std::uint8_t kIdentity = 0x3C;
constexpr std::size_t kLightSlot = 1;

bool isDrawnOnce(const Material& material) {
    return material.byte(field::kTexGenNum, 0) == 1 && material.byte(field::kTevStageNum, 0) == 1;
}

}  // namespace

bool isLit(const Material& material) { return material.byte(field::kColorChan, 0) != 0; }

bool isSolid(const Material& material) {
    return isLit(material) && material.byte(field::kBlend, 0) == 0;
}

bool takesLightmap(const Material& material) {
    return isSolid(material) && isDrawnOnce(material) && material.textures[0] &&
           !material.textures[kLightSlot];
}

Vec3 middleColor(const Model& model, const Material& material) {
    const auto slot = material.baseTexture();
    if (!slot || model.textures.at(*slot).external()) {
        return {0.5F, 0.5F, 0.5F};
    }
    const Color color = Image::decode(model.textures[*slot]).scaled(1, 1).at(0, 0);
    return Vec3{static_cast<float>(color[0]), static_cast<float>(color[1]),
                static_cast<float>(color[2])} *
           (1.0F / 255);
}

void usePaintedColor(Mesh& mesh, const Material& material) {
    if (mesh.hasColors[0] && material.byte(field::kColorChan, kColorSource) == kFromVertex) {
        return;
    }
    Color plain{0xFF, 0xFF, 0xFF, 0xFF};
    if (const auto found = material.values.find(field::kMatColor); found != material.values.end()) {
        std::ranges::copy(found->second, plain.begin());
    }
    for (Vertex& vertex : mesh.vertices) {
        vertex.colors[0] = plain;
    }
    mesh.hasColors[0] = true;
}

void colorFromVertices(Material& material) {
    Bytes& channel = material.values.at(field::kColorChan);
    channel.at(kColorSource) = kFromVertex;
    channel.at(kShadeSource) = 0;
}

void addLightmap(Material& material, std::size_t texture) {
    material.textures[kLightSlot] = texture;
    material.values[field::kTexGenNum] = {2};
    material.values[field::kTevStageNum] = {2};
    material.values[field::kTexCoord + kLightSlot * 2] = {1, kSecondUvs, kIdentity, 0xFF};
    tev::setStage(material, 0,
                  {.color = {tev::kNoColor, tev::kTexelColor, tev::kRasterColor, tev::kNoColor},
                   .alpha = {tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha, tev::kRasterAlpha},
                   .texture = kLightSlot,
                   .coordinate = kLightSlot,
                   .channel = tev::kFirstChannel});
    tev::setStage(material, 1,
                  {.color = {tev::kNoColor, tev::kTexelColor, tev::kPreviousColor, tev::kNoColor},
                   .alpha = {tev::kNoAlpha, tev::kTexelAlpha, tev::kPreviousAlpha, tev::kNoAlpha},
                   .texture = 0,
                   .coordinate = 0,
                   .scale = tev::kScale4});
}

}  // namespace stagekit
