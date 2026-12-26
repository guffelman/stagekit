#pragma once

#include <cstdint>
#include <vector>

#include "stagekit/formats/model.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct ParticleBlock {
    std::uint32_t kind = 0;
    Bytes data;
    bool operator==(const ParticleBlock&) const = default;
};

struct Particle {
    std::uint16_t number = 0;
    std::vector<ParticleBlock> blocks;
    std::vector<Texture> textures;

    [[nodiscard]] const ParticleBlock* find(std::uint32_t kind) const;
    [[nodiscard]] ParticleBlock* find(std::uint32_t kind);
    [[nodiscard]] bool bendsScreen() const;
    bool operator==(const Particle&) const = default;
};

[[nodiscard]] std::vector<Particle> readParticles(ByteView data);
[[nodiscard]] Bytes writeParticles(const std::vector<Particle>& particles);

}  // namespace stagekit
