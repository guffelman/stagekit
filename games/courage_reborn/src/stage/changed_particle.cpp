#include <algorithm>
#include <array>
#include <cmath>
#include <set>

#include "courage/stage/own_effects.hpp"
#include "stagekit/formats/particle_blocks.hpp"
#include "stagekit/formats/particle_style.hpp"
#include "stagekit/formats/texture_encoder.hpp"

namespace stagekit {
namespace {

using particle::kBlockHeader;

constexpr unsigned kPictureOnly = 0;
constexpr unsigned kPictureTimesColor = 1;
constexpr unsigned kColorModeShift = 15;
constexpr unsigned kColorModeBits = 7;
constexpr int kMostPicture = 64;
constexpr const char* kPictureName = "own_picture";
constexpr Color kWhite{255, 255, 255, 255};

class BlockEdit {
public:
    explicit BlockEdit(ByteView data) { out_.putBytes(data); }

    template <Scalar T>
    [[nodiscard]] T at(std::size_t offset) const {
        return Reader(out_.view()).at<T>(offset - kBlockHeader);
    }
    template <Scalar T>
    void put(std::size_t offset, T value) {
        out_.patch<T>(offset - kBlockHeader, value);
    }
    void scale(std::size_t offset, float by) { put(offset, at<float>(offset) * by); }
    template <std::integral T>
    void scaleWhole(std::size_t offset, float by) {
        const float most = std::numeric_limits<T>::max();
        const float value = std::round(static_cast<float>(at<T>(offset)) * by);
        put(offset, static_cast<T>(std::clamp(value, 1.0F, most)));
    }
    void tint(std::size_t offset, const Color& color) {
        const std::array old{at<std::uint8_t>(offset), at<std::uint8_t>(offset + 1),
                             at<std::uint8_t>(offset + 2)};
        const int brightness = *std::ranges::max_element(old);
        for (std::size_t index = 0; index < old.size(); ++index) {
            put(offset + index, static_cast<std::uint8_t>(color[index] * brightness / 255));
        }
    }
    [[nodiscard]] Bytes take() { return out_.take(); }

private:
    Writer out_;
};

void changeEmitter(BlockEdit& block, const EmitterStyle& style, const OwnEffect& effect) {
    for (const std::size_t speed : {0x34, 0x38, 0x3C, 0x40}) {
        block.scale(speed, effect.speed);
    }
    block.scale(0x4C, effect.amount);
    block.scaleWhole<std::int16_t>(0x72, effect.life);
    if (style.size > 0) {
        block.scaleWhole<std::uint16_t>(0x74, effect.area);
    }
    if (style.ordered) {
        const bool isSphere = style.volume == EmitterVolume::Sphere;
        block.scaleWhole<std::uint16_t>(0x76, isSphere ? std::sqrt(effect.amount) : effect.amount);
    }
}

float curveShare(unsigned target, const OwnEffect& effect) {
    switch (target) {
        case 0: return effect.amount;
        case 1: return effect.area;
        case 4: return effect.life;
        case 6:
        case 7:
        case 8: return effect.speed;
        default: return 1;
    }
}

void changeCurve(BlockEdit& block, const OwnEffect& effect) {
    constexpr std::size_t kKeys = 0x0C;
    const float share = curveShare(block.at<std::uint8_t>(8), effect);
    for (std::size_t index = 0; index < block.at<std::uint8_t>(9); ++index) {
        const std::size_t key = kKeys + index * sizeof(CurveKey);
        for (const std::size_t part : {offsetof(CurveKey, value), offsetof(CurveKey, slopeIn),
                                       offsetof(CurveKey, slopeOut)}) {
            block.scale(key + part, share);
        }
    }
}

void setColorMode(BlockEdit& block, unsigned mode) {
    const auto flags = block.at<std::uint32_t>(8) & ~(kColorModeBits << kColorModeShift);
    block.put<std::uint32_t>(8, flags | mode << kColorModeShift);
}

void tintKeys(BlockEdit& block, std::size_t at, std::size_t count, const Color& color) {
    constexpr std::size_t kKeySize = 6;
    for (std::size_t index = 0; index < count; ++index) {
        block.tint(at + index * kKeySize + 2, color);
    }
}

void changeShape(BlockEdit& block, const DrawStyle& style, const OwnEffect& effect) {
    block.scale(0x10, effect.size);
    block.scale(0x14, effect.size);
    if (effect.picture || (effect.color && style.colorMode == kPictureOnly)) {
        setColorMode(block, kPictureTimesColor);
    }
    if (effect.picture || effect.color) {
        const Color color = effect.color.value_or(kWhite);
        block.tint(0x26, color);
        block.tint(0x2A, color);
        tintKeys(block, block.at<std::uint16_t>(0x0C), style.primary.keys.size(), color);
        tintKeys(block, block.at<std::uint16_t>(0x0E), style.secondary.keys.size(), color);
    }
}

void changeChild(BlockEdit& block, const OwnEffect& effect) {
    block.scale(0x20, effect.size);
    block.scale(0x24, effect.size);
    block.scale(0x10, effect.speed);
    block.scaleWhole<std::int16_t>(0x40, effect.life);
    if (effect.color) {
        block.tint(0x34, *effect.color);
        block.tint(0x38, *effect.color);
    }
}

void paint(Particle& particle, const DrawStyle& style, const Image& picture) {
    const float shrink =
        std::min(1.0F, static_cast<float>(kMostPicture) /
                           static_cast<float>(std::max(picture.width, picture.height)));
    const auto side = [&](int size) {
        return std::max(1, static_cast<int>(static_cast<float>(size) * shrink));
    };
    const Image small = picture.scaled(side(picture.width), side(picture.height));
    std::set<std::size_t> used(style.textures.begin(), style.textures.end());
    if (used.empty()) {
        used.insert(style.texture);
    }
    for (const std::size_t index : used) {
        Texture& texture = particle.textures.at(index);
        texture = encodeTexture(kPictureName, small,
                                {static_cast<Wrap>(texture.wrapS()),
                                 static_cast<Wrap>(texture.wrapT()), TextureFormat::RGB5A3});
    }
}

}  // namespace

Particle changed(Particle particle, const OwnEffect& effect) {
    const ParticleStyle style = readStyle(particle);
    for (ParticleBlock& block : particle.blocks) {
        BlockEdit edit(block.data);
        switch (block.kind) {
            case particle::kEmitter: changeEmitter(edit, style.emitter, effect); break;
            case particle::kCurve: changeCurve(edit, effect); break;
            case particle::kShape: changeShape(edit, style.draw, effect); break;
            case particle::kChild: changeChild(edit, effect); break;
            default: continue;
        }
        block.data = edit.take();
    }
    if (effect.picture) {
        paint(particle, style.draw, *effect.picture);
    }
    return particle;
}

}  // namespace stagekit
