#include "courage/mod/mod_effects.hpp"

#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>
#include <ranges>

#include "stagekit/formats/archive.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {
namespace {

using nlohmann::json;

constexpr unsigned kFirstOwnFile = 206;
constexpr unsigned kOwnFiles = 48;
constexpr std::string_view kUsualFile = "Pscene010";
constexpr std::string_view kRoomLayout = "room.dzr";
constexpr std::string_view kStageArchive = "Stg_00.arc";
constexpr std::size_t kMostBytes = 290000;

std::set<unsigned> effectsOf(const StageMod& stage) {
    std::set<unsigned> out;
    for (const auto& [path, data] : stage.overrides) {
        if (path.ends_with(".dzr")) {
            out.merge(effectsIn(data));
        } else if (path.ends_with(".arc")) {
            const Archive archive = Archive::read(data);
            if (const Bytes* layout = archive.find(kRoomLayout)) {
                out.merge(effectsIn(*layout));
            }
        }
    }
    std::erase_if(
        out, [](unsigned number) { return findEffect(number) == nullptr && !isOwnEffect(number); });
    return out;
}

std::string fileName(unsigned number) { return std::format("Pscene{:03}", number); }

void addMissing(std::vector<Particle>& out, const std::vector<Particle>& added) {
    for (const Particle& particle : added) {
        if (std::ranges::find(out, particle.number, &Particle::number) == out.end()) {
            out.push_back(particle);
        }
    }
}

void changeFile(Mod& mod, const std::string& name, std::string_view base,
                const std::set<unsigned>& used, const EffectSet& effects) {
    const auto original = effects.files().find(base);
    if (original == effects.files().end()) {
        fail("effects need the files of the game");
    }
    const std::string path = std::format("res/Particle/{}.jpc", name);
    const auto held = mod.overrides.find(path);
    std::vector<Particle> particles =
        held == mod.overrides.end() ? original->second : readParticles(held->second);
    for (const unsigned number : used) {
        if (!effects.find(number)->isAlwaysLoaded()) {
            addMissing(particles, effects.particles(number));
        }
    }
    Bytes data = writeParticles(particles);
    if (data.size() > kMostBytes) {
        fail("the effects of {} take {} KB, the game has room for {} KB", name, data.size() / 1024,
             kMostBytes / 1024);
    }
    mod.overrides[path] = std::move(data);
}

unsigned freeFile(const Mod& mod, const std::string& stage) {
    const std::string name = mod.info.id + stage;
    const auto start = static_cast<unsigned>(xxHash64(Bytes(name.begin(), name.end())) % kOwnFiles);
    for (unsigned step = 0; step < kOwnFiles; ++step) {
        const unsigned number = kFirstOwnFile + (start + step) % kOwnFiles;
        if (!mod.overrides.contains(std::format("res/Particle/{}.jpc", fileName(number)))) {
            return number;
        }
    }
    fail("a mod can have {} stages with effects", kOwnFiles);
}

void addTo(Mod& mod, StageMod& stage, const std::set<unsigned>& used, const EffectSet& effects) {
    if (!stage.isNew) {
        for (const unsigned number : particleFilesOf(stage.stage)) {
            changeFile(mod, fileName(number), fileName(number), used, effects);
        }
        return;
    }
    const unsigned number = freeFile(mod, stage.stage);
    changeFile(mod, fileName(number), kUsualFile, used, effects);
    Bytes& archive = stage.overrides.at(std::format("res/Stage/{}/{}", stage.stage, kStageArchive));
    archive = withParticleFile(archive, number);
}

}  // namespace

bool usesEffects(const Mod& mod) {
    return std::ranges::any_of(mod.stages,
                               [](const StageMod& stage) { return !effectsOf(stage).empty(); });
}

void addEffects(Mod& mod, const EffectSet& effects) {
    json played = json::object();
    for (StageMod& stage : mod.stages) {
        std::set<unsigned> used = effectsOf(stage);
        std::erase_if(used, [&](unsigned number) { return effects.find(number) == nullptr; });
        if (used.empty()) {
            continue;
        }
        addTo(mod, stage, used, effects);
        for (const unsigned number : used) {
            played[std::to_string(number)] = effects.find(number)->parts;
        }
    }
    mod.effects = played.empty() ? "" : played.dump();
}

}  // namespace stagekit
