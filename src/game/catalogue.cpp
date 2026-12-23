#include "stagekit/game/catalogue.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <sstream>

#include "utility/text.hpp"

namespace stagekit {
namespace {

bool matches(const ModelEntry& entry, std::string_view words) {
    std::string text = entry.archive + ' ' + entry.name;
    for (const std::string& material : entry.materials) {
        text += ' ' + material;
    }
    text = lower(text);
    std::istringstream in(lower(words));
    for (std::string word; in >> word;) {
        if (text.find(word) == std::string::npos) {
            return false;
        }
    }
    return true;
}

ModelEntry readEntry(const std::string& archive, const std::string& name, ByteView data) {
    const Model model = Model::read(data);
    ModelEntry entry{archive, name, model.triangleCount(), model.bounds(), {}, {}};
    for (const Material& material : model.materials) {
        entry.materials.push_back(material.name);
    }
    return entry;
}

std::string jsonList(const std::vector<std::string>& items) {
    std::string out = "[";
    for (const std::string& item : items) {
        out += (out.size() > 1 ? ", " : "") + jsonText(item);
    }
    return out + "]";
}

bool isModel(ByteView data) {
    return Reader(data).hasMagic("J3D2bmd") || Reader(data).hasMagic("J3D2bdl");
}

std::vector<std::string> collisionsIn(const Archive& archive) {
    std::vector<std::string> out;
    for (const auto& [name, data] : archive.files()) {
        if (name.ends_with(".dzb") || name.ends_with(".kcl")) {
            out.push_back(name);
        }
    }
    return out;
}

std::vector<ModelEntry> modelsIn(const std::string& path, const Archive& archive,
                                 std::string_view words) {
    std::vector<ModelEntry> out;
    const std::vector<std::string> collisions = collisionsIn(archive);
    for (const auto& [name, data] : archive.files()) {
        if (!isModel(data)) {
            continue;
        }
        try {
            ModelEntry entry = readEntry(path, name, data);
            if (matches(entry, words)) {
                entry.collisions = collisions;
                out.push_back(std::move(entry));
            }
        } catch (const Error& error) {
            std::cerr << "skipped " << path << ' ' << name << ": " << error.what() << '\n';
        }
    }
    return out;
}

}  // namespace

std::vector<ModelEntry> findModels(GameData& game, std::string_view words) {
    std::vector<ModelEntry> out;
    for (const std::string& path : game.disc().files()) {
        if (!path.ends_with(".arc")) {
            continue;
        }
        try {
            std::ranges::move(modelsIn(path, game.disc().archive(path), words),
                              std::back_inserter(out));
        } catch (const Error& error) {
            std::cerr << "skipped " << path << ": " << error.what() << '\n';
        }
    }
    return out;
}

std::string toJson(const std::vector<ModelEntry>& entries) {
    std::string out = "[";
    for (const ModelEntry& entry : entries) {
        const Vec3 size = entry.bounds.size();
        const Vec3 low = entry.bounds.empty() ? Vec3{} : entry.bounds.low;
        out += out.size() > 1 ? ",\n" : "\n";
        out += std::format(
            "{{\"archive\": {}, \"model\": {}, \"triangles\": {}, "
            "\"size\": [{:.0f}, {:.0f}, {:.0f}], \"low\": [{:.0f}, {:.0f}, {:.0f}], "
            "\"materials\": {}, \"collisions\": {}}}",
            jsonText(entry.archive), jsonText(entry.name), entry.triangles, size.x, size.y, size.z,
            low.x, low.y, low.z, jsonList(entry.materials), jsonList(entry.collisions));
    }
    return out + "\n]\n";
}

}  // namespace stagekit
