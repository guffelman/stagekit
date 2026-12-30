#include "body.hpp"

namespace body {
namespace {

constexpr float kReelTime = 0.75F;
constexpr float kRiseTime = 0.6F;
constexpr float kMomentum = 11000;
constexpr Hold kReel = {.first = 4, .last = 45, .gravity = 0, .drag = 8, .pinned = true};
constexpr Hold kCollapse = {.first = 40, .last = 5, .gravity = 1, .drag = 25, .pinned = false};

constexpr float kMostOffset = 1.6F;
constexpr float kMostPace = 12;
constexpr float kMostRootOffset = 30;

Vec3 limited(Vec3 v, float most) {
    const float size = length(v);
    return size > most ? v * (most / size) : v;
}

struct Decay {
    float time;
    float speed;
    float left;
};

Decay decayFor(float seconds, float halfTime) {
    const float speed = 1.678F / halfTime;
    const float x = speed * seconds;
    return {seconds, speed, 1 / (1 + x + 0.48F * x * x + 0.235F * x * x * x)};
}

void decay(Vec3& offset, Vec3& drift, Decay by) {
    const Vec3 pull = drift + offset * by.speed;
    offset = (offset + pull * by.time) * by.left;
    drift = (drift - pull * (by.speed * by.time)) * by.left;
}

float eased(float amount) { return amount * amount * (3 - 2 * amount); }

}  // namespace

void Body::start(int joints) {
    joints_ = joints;
    mode_ = Mode::Animated;
    lastStep_ = 0;
    halfTime_ = 0;
    easing_ = 0;
    lean_ = {};
    for (int joint = 0; joint < kMaxJoints; ++joint) {
        parents_[joint] = -1;
        flesh_[joint] = {};
        states_[joint] = {};
    }
}

Pose Body::pose() const { return {joints_, parents_, flesh_, input_}; }

void Body::loosen(Mode mode) {
    if (lastStep_ > 0) {
        ragdoll_.begin(pose(), output_, before_, lastStep_,
                       mode == Mode::Reeling ? kReel : kCollapse);
        mode_ = mode;
        lying_ = 1;
        for (int joint = 0; joint < joints_; ++joint) {
            fallen_[joint] = input_[joint];
        }
    }
}

void Body::reel() {
    if (mode_ == Mode::Animated || mode_ == Mode::Reeling) {
        loosen(Mode::Reeling);
    }
}

void Body::collapse() {
    if (mode_ != Mode::Physical) {
        loosen(Mode::Physical);
    }
}

void Body::rise() {
    if (mode_ != Mode::Physical) {
        return;
    }
    mode_ = Mode::Rising;
    lyingAt_ = position(output_[0]);
    for (int joint = 0; joint < joints_; ++joint) {
        const int parent = parents_[joint];
        const Quat own = states_[joint].turn;
        states_[joint].lying = parent < 0 ? own : conjugate(states_[parent].turn) * own;
    }
}

void Body::fade(float seconds) {
    if (mode_ == Mode::Reeling || mode_ == Mode::Rising) {
        lying_ -= seconds / (mode_ == Mode::Reeling ? kReelTime : kRiseTime);
        mode_ = lying_ > 0 ? mode_ : Mode::Animated;
    }
}

void Body::tilt() {
    if (dot(lean_, lean_) <= 0 || mode_ == Mode::Physical) {
        return;
    }
    const Quat by = turn({0, 0, 0, 1}, lean_);
    for (int joint = 0; joint < joints_; ++joint) {
        const Vec3 scale = scaleOf(input_[joint]);
        const Vec3 at = pivot_ + rotate(by, position(input_[joint]) - pivot_);
        input_[joint] = compose(by * rotationOf(input_[joint], scale), scale, at);
    }
}

void Body::smoothRoot(float seconds, bool changed) {
    const Vec3 at = position(input_[0]);
    if (changed) {
        const Vec3 gap = rootShown_ + rootPace_ * seconds - at;
        rootOffset_ = limited({gap.x, gap.y, gap.z}, kMostRootOffset);
        rootDrift_ = {};
    }
    decay(rootOffset_, rootDrift_, decayFor(seconds, halfTime_));
    const Vec3 shown = at + rootOffset_;
    rootPace_ = (shown - rootShown_) * (1 / seconds);
    rootShown_ = shown;
}

void Body::smooth(float seconds) {
    if (mode_ == Mode::Physical || seconds <= 0) {
        return;
    }
    const bool changed = easing_ > 0 && lastStep_ > 0;
    if (changed) {
        halfTime_ = easing_;
    }
    easing_ = 0;
    const bool active = halfTime_ > 0;
    if (active) {
        smoothRoot(seconds, changed);
    } else {
        rootPace_ = (position(input_[0]) - rootShown_) * (1 / seconds);
        rootShown_ = position(input_[0]);
    }
    Matrix eased[kMaxJoints];
    Quat turns[kMaxJoints];
    for (int joint = 0; joint < joints_; ++joint) {
        State& state = states_[joint];
        const int parent = parents_[joint];
        const Vec3 scale = scaleOf(input_[joint]);
        const Quat own = rotationOf(input_[joint], scale);
        const Quat held =
            parent < 0 ? Quat{0, 0, 0, 1} : rotationOf(input_[parent], scaleOf(input_[parent]));
        const Quat local = conjugate(held) * own;
        if (changed) {
            state.offset =
                limited(between(local, turn(state.shown, state.pace * seconds)), kMostOffset);
            state.drift = {};
        }
        Quat shown = local;
        if (active) {
            decay(state.offset, state.drift, decayFor(seconds, halfTime_));
            shown = turn(local, state.offset);
        }
        state.pace = lastStep_ > 0 ? limited(between(state.shown, shown) * (1 / seconds), kMostPace)
                                   : Vec3{};
        state.shown = shown;
        turns[joint] = parent < 0 ? shown : turns[parent] * shown;
        const Vec3 at =
            parent < 0 ? rootShown_
                       : transform(eased[parent], toLocal(input_[parent], position(input_[joint])));
        eased[joint] = compose(turns[joint], scale, at);
    }
    for (int joint = 0; active && joint < joints_; ++joint) {
        input_[joint] = eased[joint];
    }
}

void Body::stepRoot(int joint) {
    const Vec3 scale = scaleOf(input_[joint]);
    Quat turned = rotationOf(input_[joint], scale);
    Vec3 at = position(input_[joint]);
    if (mode_ == Mode::Physical) {
        turned = ragdoll_.turnOf(joint);
        at = ragdoll_.placeOf(joint);
    } else if (mode_ == Mode::Rising) {
        const float amount = eased(lying_);
        turned = blend(turned, states_[joint].lying, amount);
        at = at + (lyingAt_ - at) * amount;
    }
    states_[joint].turn = turned;
    output_[joint] = compose(turned, scale, at);
}

Quat Body::goalOf(int joint, Quat animated) const {
    const int parent = parents_[joint];
    if (mode_ == Mode::Physical && ragdoll_.holds(joint)) {
        return ragdoll_.turnOf(joint);
    }
    const Quat held = states_[parent].turn;
    const Quat carried = held * conjugate(rotationOf(input_[parent], scaleOf(input_[parent])));
    const Quat goal = normalize(carried * animated);
    if (mode_ == Mode::Rising) {
        return blend(goal, held * states_[joint].lying, eased(lying_));
    }
    if (mode_ == Mode::Reeling && ragdoll_.holds(joint)) {
        return blend(animated, ragdoll_.turnOf(joint), eased(lying_));
    }
    return goal;
}

void Body::step(float seconds) {
    for (int joint = 0; joint < joints_; ++joint) {
        before_[joint] = output_[joint];
        if (mode_ == Mode::Physical) {
            input_[joint] = fallen_[joint];
        }
    }
    tilt();
    smooth(seconds);
    fade(seconds);
    if (mode_ == Mode::Physical || mode_ == Mode::Reeling) {
        ragdoll_.step(pose(), seconds);
    }
    for (int joint = 0; joint < joints_; ++joint) {
        const int parent = parents_[joint];
        if (parent < 0) {
            stepRoot(joint);
            continue;
        }
        const Vec3 scale = scaleOf(input_[joint]);
        states_[joint].turn = goalOf(joint, rotationOf(input_[joint], scale));
        const Vec3 at =
            transform(output_[parent], toLocal(input_[parent], position(input_[joint])));
        output_[joint] = compose(states_[joint].turn, scale, at);
    }
    lastStep_ = seconds;
}

void Body::hit(const Hit& hit) {
    if (mode_ == Mode::Physical || mode_ == Mode::Reeling) {
        ragdoll_.strike(hit.point, hit.push * kMomentum);
    }
}

void Body::carry(Vec3 speed, float share, float poise, Vec3 tilt) {
    if (mode_ == Mode::Physical) {
        ragdoll_.carry(speed, share);
        ragdoll_.poise(pose(), poise, tilt);
    }
}

}  // namespace body
