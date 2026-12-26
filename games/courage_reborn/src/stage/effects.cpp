#include "courage/stage/effects.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "courage/embedded.hpp"
#include "stagekit/formats/archive.hpp"
#include "stagekit/formats/layout.hpp"
#include "stagekit/game/disc.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {
namespace {

using nlohmann::json;
using StageFiles = std::map<std::string, std::vector<unsigned>, std::less<>>;

constexpr std::string_view kAlwaysLoaded = "common";
constexpr std::string_view kFolder = "/res/Particle/";
constexpr std::string_view kFileType = ".jpc";
constexpr std::string_view kLayoutFile = "stage.dzs";
constexpr std::string_view kSettings = "STAG";
constexpr std::size_t kFlagsAt = 0x0A;
constexpr unsigned kNumberShift = 3;
constexpr unsigned kNumberBits = 0xFF;

std::vector<GameEffect> readEffects() {
    std::vector<GameEffect> out;
    for (const json& in : json::parse(courage::embedded::kEffects)) {
        out.push_back({in.at("code"), in.at("title"), in.at("file"), in.at("parts")});
    }
    return out;
}

Bytes withNumber(ByteView layout, unsigned number) {
    const auto nodes = readNodes(layout);
    const auto node = std::ranges::find(nodes, kSettings, &LayoutNode::tag);
    if (node == nodes.end()) {
        fail("the stage has no settings");
    }
    const std::size_t at = node->offset + kFlagsAt;
    const unsigned flags = Reader(layout).at<std::uint16_t>(at) & ~(kNumberBits << kNumberShift);
    Writer out;
    out.putBytes(layout);
    out.patch<std::uint16_t>(at, flags | number << kNumberShift);
    return out.take();
}

}  // namespace

bool GameEffect::isAlwaysLoaded() const { return file == kAlwaysLoaded; }

const std::vector<GameEffect>& gameEffects() {
    static const std::vector<GameEffect> kEffects = readEffects();
    return kEffects;
}

const GameEffect* findEffect(unsigned number) {
    const auto& effects = gameEffects();
    const auto found = std::ranges::lower_bound(effects, number, {}, &GameEffect::number);
    return found != effects.end() && found->number() == number ? &*found : nullptr;
}

ParticleFiles readParticleFiles(Disc& disc) {
    ParticleFiles out;
    for (const std::string& path : disc.files()) {
        if (path.starts_with(kFolder) && path.ends_with(kFileType)) {
            const std::string name =
                path.substr(kFolder.size(), path.size() - kFolder.size() - kFileType.size());
            out[name] = readParticles(disc.read(path));
        }
    }
    return out;
}

std::vector<Particle> particlesOf(const GameEffect& effect, const ParticleFiles& files) {
    const auto file = files.find(effect.file);
    if (file == files.end()) {
        fail("the effect '{}' needs the files of the game", effect.title);
    }
    std::vector<Particle> out;
    std::ranges::copy_if(file->second, std::back_inserter(out), [&](const Particle& particle) {
        return std::ranges::find(effect.parts, particle.number) != effect.parts.end();
    });
    return out;
}

float effectSize(std::uint32_t params) {
    constexpr unsigned kUsual = 255;
    constexpr float kSteps = 10;
    const unsigned size = params >> 24U;
    return size == kUsual ? 1 : static_cast<float>(size) / kSteps;
}

std::set<unsigned> effectsIn(ByteView layout) {
    std::set<unsigned> out;
    for (const LayoutNode& node : readNodes(layout)) {
        if (!node.tag.starts_with("ACT")) {
            continue;
        }
        for (std::size_t index = 0; index < node.count; ++index) {
            const auto actor = ActorRecord::read(
                Reader(layout).slice(node.offset + index * kActorSize, kActorSize));
            if (actor.name == kEffectActor) {
                out.insert(actor.params & kEffectNumber);
            }
        }
    }
    return out;
}

std::vector<unsigned> particleFilesOf(std::string_view stage) {
    static const auto kFiles = json::parse(courage::embedded::kStageEffects).get<StageFiles>();
    const auto found = kFiles.find(stage);
    return found == kFiles.end() ? std::vector<unsigned>{} : found->second;
}

Bytes withParticleFile(ByteView stageArchive, unsigned number) {
    Archive archive = Archive::read(stageArchive);
    archive.replace(kLayoutFile, withNumber(archive.get(kLayoutFile), number));
    return archive.write();
}

}  // namespace stagekit
