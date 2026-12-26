#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/particles.hpp"

namespace stagekit {

class Disc;

inline constexpr std::string_view kEffectActor = "SmkEmt";
inline constexpr unsigned kEffectNumber = 0xFFFF;

struct GameEffect {
    std::string code;
    std::string title;
    std::string file;
    std::vector<unsigned> parts;

    [[nodiscard]] unsigned number() const { return parts.front(); }
    [[nodiscard]] bool isAlwaysLoaded() const;
};

using ParticleFiles = std::map<std::string, std::vector<Particle>, std::less<>>;

[[nodiscard]] const std::vector<GameEffect>& gameEffects();
[[nodiscard]] const GameEffect* findEffect(unsigned number);
[[nodiscard]] ParticleFiles readParticleFiles(Disc& disc);
[[nodiscard]] std::vector<Particle> particlesOf(const GameEffect& effect,
                                                const ParticleFiles& files);

[[nodiscard]] float effectSize(std::uint32_t params);
[[nodiscard]] std::set<unsigned> effectsIn(ByteView layout);
[[nodiscard]] std::vector<unsigned> particleFilesOf(std::string_view stage);
[[nodiscard]] Bytes withParticleFile(ByteView stageArchive, unsigned number);

}  // namespace stagekit
