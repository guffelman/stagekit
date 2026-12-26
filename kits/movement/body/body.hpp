#pragma once

#include "math.hpp"
#include "ragdoll.hpp"

namespace body {

inline constexpr int kMaxBodies = 16;

struct Hit {
    Vec3 point;
    Vec3 push;
};

class Body {
public:
    void start(int joints);
    void stop() { joints_ = 0; }
    void step(float seconds);
    void hit(const Hit& hit);
    void carry(Vec3 speed, float share, float poise, Vec3 tilt);
    void ease(float seconds) { easing_ = seconds; }
    void lean(Vec3 pivot, Vec3 angle) {
        pivot_ = pivot;
        lean_ = angle;
    }
    void reel();
    void collapse();
    void rise();
    void setGround(Vec3 point, Vec3 normal) { ragdoll_.setGround(point, normal); }

    [[nodiscard]] bool used() const { return joints_ > 0; }
    [[nodiscard]] int* parents() { return parents_; }
    [[nodiscard]] Flesh* flesh() { return flesh_; }
    [[nodiscard]] Matrix* input() { return input_; }
    [[nodiscard]] Matrix* output() { return output_; }

private:
    struct State {
        Quat turn;
        Quat lying;
        Quat shown;
        Vec3 pace;
        Vec3 offset;
        Vec3 drift;
    };

    enum class Mode { Animated, Reeling, Physical, Rising };

    void loosen(Mode mode);
    void stepRoot(int joint);
    void fade(float seconds);
    void tilt();
    void smooth(float seconds);
    void smoothRoot(float seconds, bool changed);
    [[nodiscard]] Quat goalOf(int joint, Quat animated) const;
    [[nodiscard]] Pose pose() const;


    int joints_ = 0;
    Mode mode_ = Mode::Animated;
    float lying_ = 0;
    float easing_ = 0;
    float halfTime_ = 0;
    Vec3 pivot_;
    Vec3 lean_;
    Vec3 rootShown_;
    Vec3 rootPace_;
    Vec3 rootOffset_;
    Vec3 rootDrift_;
    float lastStep_ = 0;
    Vec3 lyingAt_;
    Ragdoll ragdoll_;
    Flesh flesh_[kMaxJoints] = {};
    int parents_[kMaxJoints] = {};
    State states_[kMaxJoints] = {};
    Matrix input_[kMaxJoints] = {};
    Matrix output_[kMaxJoints] = {};
    Matrix before_[kMaxJoints] = {};
    Matrix fallen_[kMaxJoints] = {};
};

}  // namespace body
