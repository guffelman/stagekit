#include "courage/game/shared_textures.hpp"

#include <algorithm>
#include <filesystem>

#include "stagekit/utility/text.hpp"

namespace stagekit {

SharedTextures::SharedTextures(Disc& disc) {
    for (const std::string& path : disc.files()) {
        if (!path.ends_with("/STG_00.arc")) {
            continue;
        }
        const std::string stage = std::filesystem::path(path).parent_path().filename().string();
        const Archive archive = disc.archive(path);
        for (const auto& [name, data] : archive.files()) {
            if (name.ends_with(".bti")) {
                entries_[lower(name)].push_back({stage, data});
            }
        }
    }
}

bool SharedTextures::contains(std::string_view name, std::string_view stage) const {
    const std::vector<Entry>* const entries = find(name);
    return entries != nullptr &&
           std::ranges::find(*entries, stage, &Entry::stage) != entries->end();
}

Texture SharedTextures::get(const std::string& name, std::string_view stage) const {
    const std::vector<Entry>* const entries = find(name);
    if (entries == nullptr) {
        fail("texture {} is not in any stage", name);
    }
    if (const auto match = std::ranges::find(*entries, stage, &Entry::stage);
        match != entries->end()) {
        return Texture::read(name, match->data);
    }
    const Bytes& first = entries->front().data;
    if (!std::ranges::all_of(*entries, [&](const Entry& entry) { return entry.data == first; })) {
        std::string stages;
        for (const Entry& entry : *entries) {
            stages += (stages.empty() ? "" : ", ") + entry.stage;
        }
        fail("texture {} differs between stages, name one of: {}", name, stages);
    }
    return Texture::read(name, first);
}

const std::vector<SharedTextures::Entry>* SharedTextures::find(std::string_view name) const {
    const auto found = entries_.find(lower(name) + ".bti");
    return found != entries_.end() ? &found->second : nullptr;
}

}  // namespace stagekit
