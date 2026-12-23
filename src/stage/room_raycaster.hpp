#pragma once

#include <optional>
#include <string>
#include <vector>

#include "stage/bvh.hpp"
#include "stagekit/stage/stage.hpp"

namespace stagekit {

enum class Opacity { Translucent, Cutout, Opaque };

struct Floor {
    float height;
    bool walkable;
};

struct RayHits {
    std::optional<RayHit> wall;
    std::optional<RayHit> drawn;
    std::optional<RayHit> opaque;

    [[nodiscard]] static float distanceOf(const std::optional<RayHit>& hit);
    [[nodiscard]] bool hasInvisibleWall() const;
    [[nodiscard]] bool lacksCollision() const;
};

class RoomRaycaster {
public:
    explicit RoomRaycaster(const Room& room);

    [[nodiscard]] std::optional<Floor> floorAt(const Vec3& point, float from) const;
    [[nodiscard]] bool isBlocked(const Vec3& feet, const Vec3& direction, float distance) const;
    [[nodiscard]] RayHits cast(const Vec3& eye, const Vec3& ray) const;
    [[nodiscard]] std::optional<RayHit> backfaceAt(const Vec3& eye, const Vec3& ray) const;
    [[nodiscard]] const std::string& materialOf(const RayHit& hit) const;

private:
    struct DrawStyle {
        std::string material;
        Opacity opacity;
        bool doubleSided;
    };

    void addDrawn(const Model& model);
    [[nodiscard]] const DrawStyle& styleOf(const RayHit& hit) const;
    [[nodiscard]] bool isVisible(const RayHit& hit, const Vec3& ray) const;

    Bvh solid_, water_, drawn_;
    std::vector<DrawStyle> styles_;
};

}  // namespace stagekit
