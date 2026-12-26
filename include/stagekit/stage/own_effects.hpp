#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/formats/image.hpp"
#include "stagekit/stage/effects.hpp"

namespace stagekit {

struct OwnEffect {
    unsigned number = 0;
    std::string name;
    unsigned from = 0;
    std::optional<Color> color;
    std::optional<Image> picture;
    float size = 1;
    float amount = 1;
    float speed = 1;
    float life = 1;
    float area = 1;
};

[[nodiscard]] bool isOwnEffect(unsigned number);
void checkOwnEffects(std::string_view effects);
[[nodiscard]] std::vector<OwnEffect> readOwnEffects(std::string_view effects,
                                                    const std::filesystem::path& assets);
[[nodiscard]] Particle changed(Particle particle, const OwnEffect& effect);

class EffectSet {
public:
    explicit EffectSet(std::shared_ptr<const ParticleFiles> files, std::vector<OwnEffect> own = {});

    [[nodiscard]] const ParticleFiles& files() const { return *files_; }
    [[nodiscard]] const GameEffect* find(unsigned number) const;
    [[nodiscard]] std::vector<Particle> particles(unsigned number) const;

private:
    std::shared_ptr<const ParticleFiles> files_;
    std::vector<OwnEffect> own_;
    std::vector<GameEffect> known_;
};

}  // namespace stagekit
