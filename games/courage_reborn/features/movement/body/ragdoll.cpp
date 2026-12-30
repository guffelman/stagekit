#include "ragdoll.hpp"

namespace body {
namespace {

constexpr int kSubsteps = 20;
constexpr float kGravity = 1700;
constexpr float kGripLoss = 5;
constexpr float kFriction = 0.7F;
constexpr float kRiseSpeed = 20;
constexpr float kAirDrag = 0.4F;
constexpr float kSpinDrag = 1.5F;
constexpr float kRestDrag = 6;
constexpr float kStopGrip = 0.03F;
constexpr float kStopDrag = 120;
constexpr float kMostSpeed = 1100;
constexpr float kMostSpin = 22;
constexpr float kRoundness = 0.4F;
constexpr float kMostSteadied = 2;
constexpr float kReturn = 9;

float least(float a, float b) { return a < b ? a : b; }
float most(float a, float b) { return a > b ? a : b; }

Quat hinged(Quat q, float furthest) {
    const float size = __builtin_sqrtf(q.z * q.z + q.w * q.w);
    if (size <= 0) {
        return {0, 0, 0, 1};
    }
    const float side = q.w < 0 ? -1 / size : 1 / size;
    const float z = least(most(q.z * side, 0), furthest);
    return {0, 0, z, __builtin_sqrtf(1 - z * z)};
}

Vec3 limited(Vec3 v, float size) {
    const float long_ = length(v);
    return long_ > size ? v * (size / long_) : v;
}

}  // namespace

Vec3 Ragdoll::placeOf(int joint) const {
    const Part& part = parts_[partOf_[joint]];
    return part.place + rotate(part.turn, part.start);
}

void Ragdoll::addPart(const Pose& pose, const Matrix* now, const Matrix* before, int joint,
                      float seconds) {
    const Flesh flesh = pose.flesh[joint];
    Vec3 tip;
    int children = 0;
    for (int child = joint + 1; child < pose.joints; ++child) {
        if (pose.parents[child] == joint && pose.flesh[child].mass > 0) {
            tip = tip + position(now[child]);
            ++children;
        }
    }
    const Vec3 origin = position(now[joint]);
    const bool root = pose.parents[joint] < 0;
    tip = children > 0 && !root ? tip * (1.0F / children) : origin;
    const Quat turned = rotationOf(now[joint], scaleOf(now[joint]));
    const Quat wasTurned = rotationOf(before[joint], scaleOf(before[joint]));
    const Vec3 middle = (origin + tip) * 0.5F;
    const Vec3 toMiddle = rotate(conjugate(turned), middle - origin);
    const Vec3 wasMiddle = position(before[joint]) + rotate(wasTurned, toMiddle);
    const Vec3 along = tip - origin;
    const bool pinned = hold_.pinned && flesh.pinned > 0;
    const float inertia =
        flesh.mass * (dot(along, along) / 12 + flesh.radius * flesh.radius * kRoundness);

    int parent = pose.parents[joint];
    while (parent >= 0 && partOf_[parent] < 0) {
        parent = pose.parents[parent];
    }
    Part& part = parts_[count_];
    part = {.joint = joint,
            .parent = parent < 0 ? -1 : partOf_[parent],
            .lightness = pinned ? 0 : 1 / flesh.mass,
            .ease = pinned ? 0 : 1 / inertia,
            .radius = flesh.radius,
            .limit = flesh.limit,
            .twist = flesh.twist,
            .hinge = flesh.hinge,
            .start = toMiddle * -1,
            .end = toMiddle,
            .anchor = {},
            .rest = {0, 0, 0, 1},
            .place = middle,
            .turn = turned,
            .oldPlace = middle,
            .oldTurn = turned,
            .speed = limited((middle - wasMiddle) * (1 / seconds), kMostSpeed),
            .spin = limited(between(wasTurned, turned) * (1 / seconds), kMostSpin),
            .pinned = pinned,
            .resting = false,
            .stopped = false,
            .nextPlace = middle,
            .nextTurn = turned};
    if (part.parent >= 0) {
        const Part& held = parts_[part.parent];
        part.anchor = rotate(conjugate(held.turn), origin - held.place);
    }
    partOf_[joint] = count_++;
}

void Ragdoll::begin(const Pose& pose, const Matrix* now, const Matrix* before, float seconds,
                    Hold hold) {
    count_ = 0;
    hold_ = hold;
    grip_ = hold.first;
    for (int& part : partOf_) {
        part = -1;
    }
    for (int joint = 0; joint < pose.joints && count_ < kMaxParts; ++joint) {
        if (pose.flesh[joint].mass > 0) {
            addPart(pose, now, before, joint, seconds);
        }
    }
    steady();
}

void Ragdoll::steady() {
    float carried[kMaxParts] = {};
    for (int index = count_ - 1; index > 0; --index) {
        Part& part = parts_[index];
        if (part.pinned) {
            continue;
        }
        const float inertia = 1 / part.ease;
        const float steadied = least(most(inertia, carried[index]), inertia * kMostSteadied);
        part.ease = 1 / steadied;
        if (part.parent >= 0) {
            carried[part.parent] += inertia + carried[index];
        }
    }
}

void Ragdoll::aim(const Pose& pose) {
    for (int index = 0; index < count_; ++index) {
        Part& part = parts_[index];
        const Matrix& own = pose.animated[part.joint];
        const Quat turned = rotationOf(own, scaleOf(own));
        if (part.pinned) {
            part.nextTurn = turned;
            part.nextPlace = position(own) - rotate(turned, part.start);
        }
        if (part.parent >= 0) {
            const Matrix& held = pose.animated[parts_[part.parent].joint];
            part.rest = conjugate(rotationOf(held, scaleOf(held))) * turned;
        }
    }
}

void Ragdoll::strike(Vec3 point, Vec3 momentum) {
    int struck = 0;
    for (int index = 1; index < count_; ++index) {
        if (length(parts_[index].place - point) < length(parts_[struck].place - point)) {
            struck = index;
        }
    }
    for (int index = struck; index >= 0 && length(momentum) > 1; index = parts_[index].parent) {
        Part& part = parts_[index];
        if (part.pinned) {
            return;
        }
        const Vec3 taken = limited(momentum, kMostSpeed / part.lightness);
        part.speed = limited(part.speed + taken * part.lightness, kMostSpeed);
        const Vec3 arm = limited(point - part.place, part.radius * 2);
        part.spin = limited(part.spin + cross(arm, taken) * part.ease, kMostSpin);
        momentum = momentum - taken;
    }
}

void Ragdoll::carry(Vec3 speed, float share) {
    Vec3 momentum;
    float mass = 0;
    for (int index = 0; index < count_; ++index) {
        if (!parts_[index].pinned) {
            momentum = momentum + parts_[index].speed * (1 / parts_[index].lightness);
            mass += 1 / parts_[index].lightness;
        }
    }
    if (mass <= 0) {
        return;
    }
    const Vec3 change = (speed - momentum * (1 / mass)) * share;
    for (int index = 0; index < count_; ++index) {
        if (!parts_[index].pinned) {
            parts_[index].speed = limited(parts_[index].speed + change, kMostSpeed);
        }
    }
}

void Ragdoll::poise(const Pose& pose, float share, Vec3 tilt) {
    for (int index = 0; index < count_; ++index) {
        Part& part = parts_[index];
        const Matrix& own = pose.animated[part.joint];
        const Vec3 back = between(part.turn, turn(rotationOf(own, scaleOf(own)), tilt)) * kReturn;
        part.spin = part.spin + (back - part.spin) * share;
    }
}

void Ragdoll::step(const Pose& pose, float seconds) {
    aim(pose);
    const float time = seconds / kSubsteps;
    grip_ += (hold_.last - grip_) * least(kGripLoss * seconds, 1);
    const float grip = grip_ * time * time * kSubsteps;
    for (int substep = 0; substep < kSubsteps; ++substep) {
        move(time, 1.0F / static_cast<float>(kSubsteps - substep));
        for (int index = 1; index < count_; ++index) {
            holdJoint(parts_[index], grip / (1 + grip));
        }
        for (int index = 0; index < count_; ++index) {
            touchGround(parts_[index], parts_[index].start, time);
            touchGround(parts_[index], parts_[index].end, time);
        }
        settle(time);
    }
}

void Ragdoll::move(float time, float share) {
    for (int index = 0; index < count_; ++index) {
        Part& part = parts_[index];
        part.oldPlace = part.place;
        part.oldTurn = part.turn;
        if (part.pinned) {
            part.place = part.place + (part.nextPlace - part.place) * share;
            part.turn = blend(part.turn, part.nextTurn, share);
            continue;
        }
        part.speed.y -= kGravity * hold_.gravity * time;
        part.place = part.place + part.speed * time;
        part.turn = turn(part.turn, part.spin * time);
    }
}

void Ragdoll::holdJoint(Part& part, float grip) {
    if (part.parent < 0 || part.pinned) {
        return;
    }
    Part& held = parts_[part.parent];
    turnBack(part, between(held.turn * part.rest, part.turn), grip);
    if (part.hinge > 0) {
        const Quat allowed = hinged(conjugate(held.turn) * part.turn, part.hinge);
        stop(part, between(held.turn * allowed, part.turn));
    } else {
        const Vec3 bend = between(held.turn * part.rest, part.turn);
        const Vec3 bone = rotate(part.turn, {1, 0, 0});
        const float along = dot(bend, bone);
        const Vec3 twist = bone * along;
        const Vec3 swing = bend - twist;
        const float twisted = along < 0 ? -along : along;
        const float swung = length(swing);
        if (twisted > part.twist) {
            stop(part, twist * (1 - part.twist / twisted));
        }
        if (swung > part.limit) {
            stop(part, swing * (1 - part.limit / swung));
        }
    }
    const Vec3 heldArm = rotate(held.turn, part.anchor);
    const Vec3 arm = rotate(part.turn, part.start);
    const Vec3 gap = part.place + arm - held.place - heldArm;
    const float apart = length(gap);
    if (apart > 0) {
        const Vec3 way = gap * (1 / apart);
        const Vec3 heldTwist = cross(heldArm, way);
        const Vec3 twist = cross(arm, way);
        const float pull =
            apart / (held.lightness + part.lightness + dot(heldTwist, heldTwist) * held.ease +
                     dot(twist, twist) * part.ease);
        held.place = held.place + way * (pull * held.lightness);
        held.turn = turn(held.turn, heldTwist * (pull * held.ease));
        part.place = part.place - way * (pull * part.lightness);
        part.turn = turn(part.turn, twist * (-pull * part.ease));
    }
}

void Ragdoll::stop(Part& part, Vec3 past) {
    if (dot(past, past) > 0) {
        part.stopped = true;
        turnBack(part, past, kStopGrip);
    }
}

void Ragdoll::turnBack(Part& part, Vec3 bend, float amount) {
    Part& held = parts_[part.parent];
    const Vec3 back = bend * (amount / (part.ease + held.ease));
    held.turn = turn(held.turn, back * held.ease);
    part.turn = turn(part.turn, back * -part.ease);
}

void Ragdoll::touchGround(Part& part, Vec3 offset, float time) {
    const Vec3 arm = rotate(part.turn, offset);
    const Vec3 point = part.place + arm;
    const float depth = part.radius - dot(point - ground_, up_);
    if (depth <= 0 || part.pinned) {
        return;
    }
    const Vec3 moved = point - part.oldPlace - rotate(part.oldTurn, offset);
    const float fallen = dot(moved, up_);
    const float rise = least(depth, most(-fallen, 0) + kRiseSpeed * time);
    part.resting = true;
    const auto push = [&](Vec3 way, float distance) {
        const Vec3 twist = cross(arm, way);
        const float force = distance / (part.lightness + dot(twist, twist) * part.ease);
        part.place = part.place + way * (force * part.lightness);
        part.turn = turn(part.turn, twist * (force * part.ease));
    };
    push(up_, rise);
    const Vec3 slide = moved - up_ * fallen;
    const float slid = length(slide);
    if (slid > 0) {
        push(slide * (-1 / slid), least(slid, rise * kFriction));
    }
}

void Ragdoll::settle(float time) {
    for (int index = 0; index < count_; ++index) {
        Part& part = parts_[index];
        const float drag = part.resting ? kRestDrag : 0;
        part.resting = false;
        part.speed = limited((part.place - part.oldPlace) * ((1 - (kAirDrag + drag) * time) / time),
                             kMostSpeed);
        part.spin =
            limited(between(part.oldTurn, part.turn) * ((1 - (kSpinDrag + drag * 2) * time) / time),
                    kMostSpin);
    }
    for (int index = 1; index < count_; ++index) {
        Part& part = parts_[index];
        if (part.parent >= 0 && !part.pinned) {
            Part& held = parts_[part.parent];
            const Vec3 drag =
                (part.spin - held.spin) *
                ((hold_.drag + (part.stopped ? kStopDrag : 0)) * time / (part.ease + held.ease));
            part.spin = part.spin - drag * part.ease;
            held.spin = held.spin + drag * held.ease;
        }
        part.stopped = false;
    }
}

}  // namespace body
