#pragma once

#include "math.hpp"

namespace body {

inline constexpr int kMaxJoints = 48;
inline constexpr int kMaxParts = 24;

struct Flesh {
    float mass = 0;
    float radius = 0;
    float limit = 0;
    float twist = 0;
    float hinge = 0;
    float pinned = 0;
};

struct Hold {
    float first;
    float last;
    float gravity;
    float drag;
    bool pinned;
};

struct Pose {
    int joints;
    const int* parents;
    const Flesh* flesh;
    const Matrix* animated;
};

class Ragdoll {
public:
    void begin(const Pose& pose, const Matrix* now, const Matrix* before, float seconds, Hold hold);
    void step(const Pose& pose, float seconds);
    void strike(Vec3 point, Vec3 momentum);
    void carry(Vec3 speed, float share);
    void poise(const Pose& pose, float share, Vec3 tilt);
    void setGround(Vec3 point, Vec3 normal) {
        ground_ = point;
        up_ = normal;
    }

    [[nodiscard]] bool holds(int joint) const { return partOf_[joint] >= 0; }
    [[nodiscard]] Quat turnOf(int joint) const { return parts_[partOf_[joint]].turn; }
    [[nodiscard]] Vec3 placeOf(int joint) const;

private:
    struct Part {
        int joint;
        int parent;
        float lightness;
        float ease;
        float radius;
        float limit;
        float twist;
        float hinge;
        Vec3 start;
        Vec3 end;
        Vec3 anchor;
        Quat rest;
        Vec3 place;
        Quat turn;
        Vec3 oldPlace;
        Quat oldTurn;
        Vec3 speed;
        Vec3 spin;
        bool pinned;
        bool resting;
        bool stopped;
        Vec3 nextPlace;
        Quat nextTurn;
    };

    void addPart(const Pose& pose, const Matrix* now, const Matrix* before, int joint,
                 float seconds);
    void steady();
    void aim(const Pose& pose);
    void move(float time, float share);
    void holdJoint(Part& part, float grip);
    void stop(Part& part, Vec3 past);
    void turnBack(Part& part, Vec3 bend, float amount);
    void touchGround(Part& part, Vec3 arm, float time);
    void settle(float time);

    int count_ = 0;
    int partOf_[kMaxJoints] = {};
    Vec3 ground_ = {0, -1e9F, 0};
    Vec3 up_ = {0, 1, 0};
    float grip_ = 0;
    Hold hold_ = {};
    Part parts_[kMaxParts] = {};
};

}  // namespace body
