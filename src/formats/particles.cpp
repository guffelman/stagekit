#include "stagekit/formats/particles.hpp"

#include <algorithm>

#include "stagekit/formats/particle_blocks.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using particle::kBlockHeader;

constexpr std::string_view kVersion = "JPAC2-10";
constexpr std::string_view kTextureMagic = "TEX1";
constexpr std::string_view kScreenCopy = "dummy";
constexpr std::size_t kHeader = 0x10;
constexpr std::size_t kNameAt = 0x0C;
constexpr std::size_t kNameSize = 0x14;
constexpr std::size_t kImageAt = 0x20;
constexpr std::size_t kAlign = 0x20;

std::vector<Texture> readTextures(const Reader& in) {
    std::vector<Texture> out;
    std::size_t at = in.at<std::uint32_t>(0xC);
    const auto count = in.at<std::uint16_t>(0xA);
    for (unsigned index = 0; index < count; ++index) {
        const auto size = in.at<std::uint32_t>(at + 4);
        out.push_back(Texture::read(in.text(at + kNameAt, kNameSize),
                                    in.slice(at + kImageAt, size - kImageAt)));
        at += size;
    }
    return out;
}

Bytes writeTexture(const Texture& texture) {
    Writer out;
    out.putText(kTextureMagic);
    out.put<std::uint32_t>(0);
    out.put<std::uint32_t>(0);
    out.putFixedText(texture.name, kNameSize);
    out.putBytes(texture.write());
    out.align(kAlign);
    out.patch<std::uint32_t>(4, out.size());
    return out.take();
}

std::size_t indexIn(std::vector<Texture>& all, const Texture& texture) {
    const auto found = std::ranges::find(all, texture);
    const auto index = static_cast<std::size_t>(found - all.begin());
    if (found == all.end()) {
        all.push_back(texture);
    }
    return index;
}

void writeBlock(Writer& out, std::uint32_t kind, ByteView data) {
    out.put<std::uint32_t>(kind);
    out.put<std::uint32_t>(data.size() + kBlockHeader);
    out.putBytes(data);
}

void writeParticle(const Particle& particle, std::vector<Texture>& textures, Writer& out) {
    const auto count = [&](std::uint32_t kind) {
        return std::ranges::count(particle.blocks, kind, &ParticleBlock::kind);
    };
    out.put<std::uint16_t>(particle.number);
    out.put<std::uint16_t>(particle.blocks.size() + 1);
    out.put<std::uint8_t>(count(particle::kField));
    out.put<std::uint8_t>(count(particle::kCurve));
    out.put<std::uint8_t>(particle.textures.size());
    out.put<std::uint8_t>(0);
    for (const ParticleBlock& block : particle.blocks) {
        writeBlock(out, block.kind, block.data);
    }
    Writer indices;
    for (const Texture& texture : particle.textures) {
        indices.put<std::uint16_t>(indexIn(textures, texture));
    }
    indices.align(4);
    writeBlock(out, particle::kTextures, indices.view());
}

}  // namespace

bool Particle::bendsScreen() const {
    return std::ranges::find(textures, kScreenCopy, &Texture::name) != textures.end();
}

const ParticleBlock* Particle::find(std::uint32_t kind) const {
    const auto found = std::ranges::find(blocks, kind, &ParticleBlock::kind);
    return found == blocks.end() ? nullptr : &*found;
}

ParticleBlock* Particle::find(std::uint32_t kind) {
    const auto found = std::ranges::find(blocks, kind, &ParticleBlock::kind);
    return found == blocks.end() ? nullptr : &*found;
}

std::vector<Particle> readParticles(ByteView data) {
    const Reader in(data);
    if (!in.hasMagic(kVersion)) {
        fail("this is not a particle file");
    }
    const std::vector<Texture> textures = readTextures(in);
    std::vector<Particle> out(in.at<std::uint16_t>(8));
    std::size_t at = kHeader;
    for (Particle& particle : out) {
        particle.number = in.at<std::uint16_t>(at);
        const auto blocks = in.at<std::uint16_t>(at + 2);
        const auto textureCount = in.at<std::uint8_t>(at + 6);
        at += kBlockHeader;
        for (unsigned index = 0; index < blocks; ++index) {
            const auto kind = in.at<std::uint32_t>(at);
            const auto size = in.at<std::uint32_t>(at + 4);
            const ByteView held = in.slice(at + kBlockHeader, size - kBlockHeader);
            if (kind != particle::kTextures) {
                particle.blocks.push_back({kind, Bytes(held.begin(), held.end())});
            }
            for (std::size_t slot = 0; kind == particle::kTextures && slot < textureCount; ++slot) {
                particle.textures.push_back(textures.at(Reader(held).at<std::uint16_t>(slot * 2)));
            }
            at += size;
        }
    }
    return out;
}

Bytes writeParticles(const std::vector<Particle>& particles) {
    std::vector<Texture> textures;
    Writer out;
    out.putText(kVersion);
    out.put<std::uint16_t>(particles.size());
    out.fill(6);
    for (const Particle& particle : particles) {
        writeParticle(particle, textures, out);
    }
    out.align(kAlign);
    out.patch<std::uint16_t>(0xA, textures.size());
    out.patch<std::uint32_t>(0xC, out.size());
    for (const Texture& texture : textures) {
        out.putBytes(writeTexture(texture));
    }
    return out.take();
}

}  // namespace stagekit
