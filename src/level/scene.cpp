#include "stagekit/level/scene.hpp"

#include "stagekit/level/layout_patch.hpp"

namespace stagekit::level {

Scene::Scene(std::string stage, std::vector<LayoutFile> files)
    : stage_(std::move(stage)), files_(std::move(files)) {
    for (std::size_t file = 0; file < files_.size(); ++file) {
        for (Object& object : readObjects(files_[file].original)) {
            object.file = file;
            add(std::move(object));
        }
    }
}

void Scene::add(Object object) {
    object.id = nextId();
    objects_.emplace(object.id, std::move(object));
}

Placement Object::placement() const {
    const auto degrees = [&](std::size_t axis) {
        return static_cast<float>(angle[axis]) * kDegreesPerUnit;
    };
    return {position, {degrees(0), degrees(1), degrees(2)}, scale};
}

const Object* Scene::find(ObjectId id) const {
    const auto found = objects_.find(id);
    return found == objects_.end() ? nullptr : &found->second;
}

void Scene::replace(const std::vector<Object>& before, const std::vector<Object>& after) {
    for (const Object& object : before) {
        objects_.erase(object.id);
    }
    for (const Object& object : after) {
        objects_.insert_or_assign(object.id, object);
    }
}

void Scene::leaveGame() {
    std::erase_if(objects_, [](const auto& entry) { return entry.second.onlyInGame; });
    for (auto& [id, object] : objects_) {
        object = object.asSaved();
    }
}

void Object::setScript(const std::string& name) {
    script = name;
    scriptValues.clear();
    scriptLinks.clear();
}

Object Object::asSaved() const {
    Object out = *this;
    if (saved) {
        out.position = saved->position;
        out.angle = saved->angle;
        out.saved.reset();
    }
    return out;
}

std::optional<unsigned> layerOf(std::string_view list) {
    if (list.size() != 4) {
        return std::nullopt;
    }
    const std::size_t layer = kLayers.find(list.back());
    if (layer == kLayers.npos) {
        return std::nullopt;
    }
    return static_cast<unsigned>(layer);
}

unsigned Scene::firstLayer() const {
    std::optional<unsigned> first;
    for (const auto& [id, object] : objects_) {
        if (const auto layer = layerOf(object.tag); layer && (!first || *layer < *first)) {
            first = layer;
        }
    }
    return first.value_or(0);
}

}  // namespace stagekit::level
