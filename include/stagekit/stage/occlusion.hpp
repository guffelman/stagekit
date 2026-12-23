#pragma once

#include <memory>

#include "stagekit/formats/model.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

class Bvh;

class Occlusion {
public:
    Occlusion();
    ~Occlusion();
    Occlusion(const Occlusion&) = delete;
    Occlusion& operator=(const Occlusion&) = delete;

    void addOccluder(const Model& model, const Matrix& matrix = {}, float opacity = 1);
    void bake(Model& model, const Matrix& matrix = {});

private:
    std::unique_ptr<Bvh> tree_;
};

}  // namespace stagekit
