#include "courage/stage/mixed_ground.hpp"

#include <utility>

#include "stagekit/formats/material_fields.hpp"
#include "stagekit/formats/plain_material.hpp"
#include "stagekit/formats/tev_stage.hpp"
#include "stagekit/utility/numbers.hpp"

namespace stagekit {
namespace {

constexpr std::array<std::uint8_t, 4> kOpaque{tev::kNoAlpha, tev::kNoAlpha, tev::kNoAlpha,
                                              tev::kConstantAlpha};

Material mixedMaterial() {
    Material out = plainMaterial("mixed_ground", {.lighting = Lighting::World});
    out.values[field::kColorChanNum] = {2};
    out.values[field::kColorChan + 4] = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kColorChan + 6] = {0, 1, 0, 2, 1, 0, 0xFF, 0xFF};
    out.values[field::kTevStageNum] = {kMixedTextures + 1};
    tev::setStage(out, 0,
                  {.color = {tev::kNoColor, tev::kNoColor, tev::kNoColor, tev::kTexelColor},
                   .alpha = kOpaque,
                   .texture = 0,
                   .coordinate = 0});
    for (std::uint8_t index = 1; index < kMixedTextures; ++index) {
        const std::uint8_t channel = index - 1;
        const std::uint8_t swap = index % 4;
        tev::setStage(out, index,
                      {.color = {tev::kPreviousColor, tev::kTexelColor, tev::kRasterAlphaColor,
                                 tev::kNoColor},
                       .alpha = kOpaque,
                       .texture = index,
                       .coordinate = 0,
                       .channel = tev::kSecondChannel,
                       .swap = swap});
        out.values[field::kTevSwapTable + swap * 2U] = {0, 1, 2, channel};
    }
    tev::setStage(out, kMixedTextures,
                  {.color = {tev::kNoColor, tev::kPreviousColor, tev::kRasterColor, tev::kNoColor},
                   .alpha = kOpaque,
                   .channel = tev::kFirstChannel,
                   .scale = tev::kScale4});
    for (std::size_t slot = 0; slot < kMixedTextures; ++slot) {
        out.textures[slot] = slot;
    }
    return out;
}

}  // namespace

Look mixedLook(std::vector<Texture> textures) {
    if (textures.size() != kMixedTextures) {
        fail("mixed ground needs {} textures, not {}", kMixedTextures, textures.size());
    }
    return {.material = mixedMaterial(), .textures = std::move(textures)};
}

Color mixColor(const TextureShares& shares) {
    Color out{};
    float below = shares[0];
    for (std::size_t index = 1; index < shares.size(); ++index) {
        below += shares[index];
        const float share = below > 0 ? shares[index] / below : 0;
        out[index - 1] = toByte(share);
    }
    return out;
}

}  // namespace stagekit
