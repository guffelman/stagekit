#include "courage/stage/own_effects.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <utility>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/json_text.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr unsigned kFirst = 0x9000;
constexpr unsigned kStep = 16;
constexpr unsigned kMost = 256;
constexpr float kLeastShare = 0.05F;
constexpr float kMostShare = 20;
constexpr std::size_t kColorText = 7;

std::optional<Color> readColor(const std::string& text) {
    if (text.empty()) {
        return std::nullopt;
    }
    const bool isHex = text.size() == kColorText && text[0] == '#' &&
                       text.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
    if (!isHex) {
        fail("{} is not a color", text);
    }
    const auto part = [&](std::size_t at) {
        return static_cast<std::uint8_t>(std::stoi(text.substr(at, 2), nullptr, 16));
    };
    return Color{part(1), part(3), part(5), 255};
}

float readShare(const json& in, const char* name) {
    const float share = in.at(name);
    if (share < kLeastShare || share > kMostShare) {
        fail("{} of {} must be {} to {}", name, in.at("name").get<std::string>(), kLeastShare,
             kMostShare);
    }
    return share;
}

OwnEffect readEffect(const json& in) {
    OwnEffect out{.number = in.at("number"),
                  .name = in.at("name"),
                  .from = in.at("from"),
                  .color = readColor(in.at("color")),
                  .size = readShare(in, "size"),
                  .amount = readShare(in, "amount"),
                  .speed = readShare(in, "speed"),
                  .life = readShare(in, "life"),
                  .area = readShare(in, "area")};
    if (!isOwnEffect(out.number)) {
        fail("{} has the number {}, which is not for own effects", out.name, out.number);
    }
    if (findEffect(out.from) == nullptr) {
        fail("{} is made from an effect the game does not have", out.name);
    }
    return out;
}

}  // namespace

bool isOwnEffect(unsigned number) {
    return number >= kFirst && number < kFirst + kStep * kMost && number % kStep == 0;
}

void checkOwnEffects(std::string_view effects) {
    std::set<unsigned> taken;
    for (const json& in : parseJson(effects)) {
        (void)in.at("picture").get<std::string>();
        if (const OwnEffect effect = readEffect(in); !taken.insert(effect.number).second) {
            fail("two effects have the number {}", effect.number);
        }
    }
}

std::vector<OwnEffect> readOwnEffects(std::string_view effects,
                                      const std::filesystem::path& assets) {
    std::vector<OwnEffect> out;
    for (const json& in : parseJson(effects)) {
        OwnEffect& effect = out.emplace_back(readEffect(in));
        if (const std::string picture = in.at("picture"); !picture.empty()) {
            effect.picture = Image::read(assets / picture);
        }
    }
    return out;
}

EffectSet::EffectSet(std::shared_ptr<const ParticleFiles> files, std::vector<OwnEffect> own)
    : files_(std::move(files)), own_(std::move(own)) {
    for (const OwnEffect& effect : own_) {
        GameEffect& known = known_.emplace_back();
        known.title = effect.name;
        for (unsigned part = 0; part < findEffect(effect.from)->parts.size(); ++part) {
            known.parts.push_back(effect.number + part);
        }
    }
}

const GameEffect* EffectSet::find(unsigned number) const {
    const auto found = std::ranges::find(known_, number, &GameEffect::number);
    return found == known_.end() ? findEffect(number) : &*found;
}

std::vector<Particle> EffectSet::particles(unsigned number) const {
    const auto own = std::ranges::find(own_, number, &OwnEffect::number);
    if (own == own_.end()) {
        return particlesOf(*findEffect(number), *files_);
    }
    const GameEffect& from = *findEffect(own->from);
    std::vector<Particle> out = particlesOf(from, *files_);
    for (Particle& particle : out) {
        const auto part = std::ranges::find(from.parts, particle.number) - from.parts.begin();
        particle = changed(std::move(particle), *own);
        particle.number = static_cast<std::uint16_t>(number + part);
    }
    return out;
}

}  // namespace stagekit
