#include "stagekit/preview/emitter.hpp"

#include <algorithm>
#include <cmath>

namespace stagekit {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr std::size_t kMostDots = 600;
constexpr float kFlickerStep = kPi / 2;

Matrix turnedBy(const Vec3& degrees) {
    return Placement{{}, {0, 0, degrees.z}}.matrix() * Placement{{}, {0, degrees.y, 0}}.matrix() *
           Placement{{}, {degrees.x, 0, 0}}.matrix();
}

Matrix aimedAt(const Vec3& direction) {
    const Vec3 up = std::fabs(direction.y) < 0.99F ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    const Vec3 side = normalized(cross(up, direction));
    return Matrix(side, cross(direction, side), direction, {});
}

Vec3 stretched(const Vec3& v, const Vec3& by) { return {v.x * by.x, v.y * by.y, v.z * by.z}; }

int frameIn(FrameOrder order, int frame, int offset, float time, int count) {
    const int last = count - 1;
    if (last <= 0) {
        return 0;
    }
    switch (order) {
        case FrameOrder::Once: return std::min(frame, last);
        case FrameOrder::Repeat: return (frame + offset) % count;
        case FrameOrder::Reverse: {
            const int at = (frame + offset) % (2 * last);
            return at > last ? 2 * last - at : at;
        }
        case FrameOrder::Lifetime: {
            const int at = std::min(static_cast<int>(time * static_cast<float>(count)), last);
            return (at + offset) % count;
        }
        case FrameOrder::Random: return offset % count;
    }
    return 0;
}

float scaleTime(FrameOrder order, const Dot& dot, int cycle) {
    if (order == FrameOrder::Once || cycle <= 0) {
        return dot.time;
    }
    const float part = static_cast<float>(dot.age % cycle) / static_cast<float>(cycle);
    const bool back = order == FrameOrder::Reverse && dot.age / cycle % 2 == 1;
    return back ? 1 - part : part;
}

Color dimmed(const Color& color, float by) {
    const auto part = [&](std::uint8_t value) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(value) * by, 0.0F, 255.0F));
    };
    return {part(color[0]), part(color[1]), part(color[2]), color[3]};
}

}  // namespace

Emitter::Emitter(const Particle& particle)
    : style_(readStyle(particle)),
      now_(style_.emitter),
      turned_(turnedBy(style_.emitter.degrees)),
      aimed_(aimedAt(style_.emitter.direction)) {
    for (const ForceStyle& force : style_.forces) {
        forces_.emplace_back(force, style_.emitter.position, turned_);
    }
}

void Emitter::applyCurves() {
    for (const EmitterCurve& curve : style_.curves) {
        const float value = curve.at(tick_);
        switch (curve.target) {
            case 0: now_.rate = value; break;
            case 1: now_.size = value; break;
            case 3: now_.hollow = value; break;
            case 4: now_.life = static_cast<int>(value); break;
            case 6: now_.centerSpeed = value; break;
            case 7: now_.axisSpeed = value; break;
            case 8: now_.forwardSpeed = value; break;
            case 9: now_.spread = value; break;
            case 10: scale_ = value; break;
            default: break;
        }
    }
}

void Emitter::step() {
    if (waited_ < now_.startFrame) {
        ++waited_;
        return;
    }
    const bool ended = now_.frames != 0 && tick_ >= now_.frames;
    if (ended && dots_.empty() && children_.empty()) {
        tick_ = 0;
        paused_ = 0;
        owed_ = 0;
    }
    applyCurves();
    if (now_.frames == 0 || tick_ < now_.frames) {
        emit();
    }
    std::erase_if(dots_, [&](Dot& dot) { return !age(dot); });
    std::erase_if(children_, [&](Dot& dot) { return !age(dot); });
    ++tick_;
}

int Emitter::birthCount() {
    if (now_.ordered) {
        const int rows = now_.divisions;
        return now_.volume == EmitterVolume::Sphere ? 4 * rows * rows + 2 : rows;
    }
    const float born = now_.rate * (now_.rateVariety * chance_.around() + 1);
    owed_ += born;
    const int count = static_cast<int>(owed_);
    owed_ -= static_cast<float>(count);
    return tick_ == 0 && born > 0 && born < 1 ? 1 : count;
}

void Emitter::emit() {
    if (paused_ > 0) {
        --paused_;
        return;
    }
    paused_ = now_.pause;
    const int count = birthCount();
    for (int index = 0; index < count && dots_.size() < kMostDots; ++index) {
        dots_.push_back(newDot(birth(index, count)));
    }
}

float Emitter::distance(int power) {
    const float part = chance_.part();
    const float far = now_.even ? 1 - std::pow(part, static_cast<float>(power)) : part;
    return now_.size * std::lerp(now_.hollow, 1.0F, far);
}

Emitter::Birth Emitter::onSphere(float up, float around) {
    const float far = distance(3);
    const Vec3 at{far * std::cos(up) * std::sin(around), -far * std::sin(up),
                  far * std::cos(up) * std::cos(around)};
    return {at, {at.x, 0, at.z}};
}

Emitter::Birth Emitter::sphereBirth(int index) {
    const int rows = now_.divisions * 2 + 1;
    int slots = 1;
    int row = 0;
    while (row + 1 < rows && index >= slots) {
        index -= slots;
        ++row;
        slots = std::max(1, 4 * std::min(row, rows - 1 - row));
    }
    const float up = kPi * static_cast<float>(row) / static_cast<float>(std::max(rows - 1, 1));
    const float around =
        2 * kPi * static_cast<float>(index) / static_cast<float>(std::max(slots - 1, 1));
    return onSphere(up + kPi / 2, around * now_.sweep + kPi);
}

Emitter::Birth Emitter::birth(int index, int count) {
    const float around = now_.sweep * chance_.angle();
    switch (now_.volume) {
        case EmitterVolume::Cube: {
            const Vec3 at = chance_.point() * now_.size;
            return {at, {at.x, 0, at.z}};
        }
        case EmitterVolume::Sphere:
            return now_.ordered ? sphereBirth(index) : onSphere(chance_.angle() / 2, around);
        case EmitterVolume::Cylinder: {
            const float far = distance(2);
            const Vec3 at{far * std::sin(around), now_.size * chance_.around(),
                          far * std::cos(around)};
            return {at, {at.x, 0, at.z}};
        }
        case EmitterVolume::Torus: {
            const float up = chance_.angle();
            const Vec3 out{std::sin(around), 0, std::cos(around)};
            const Vec3 tube =
                (out * std::cos(up) + Vec3{0, std::sin(up), 0}) * (now_.size * now_.hollow);
            return {out * now_.size + tube, tube};
        }
        case EmitterVolume::Circle: {
            const float turn = 2 * kPi * static_cast<float>(index) / static_cast<float>(count);
            const float angle = now_.ordered ? now_.sweep * std::remainder(turn, 2 * kPi) : around;
            const float far = distance(2);
            const Vec3 at{far * std::sin(angle), 0, far * std::cos(angle)};
            return {at, at};
        }
        case EmitterVolume::Line: {
            const float part =
                now_.ordered && count > 1
                    ? static_cast<float>(index) / static_cast<float>(count - 1) - 0.5F
                    : chance_.half();
            const Vec3 at{0, 0, now_.size * part};
            return {at, at};
        }
        case EmitterVolume::Point: break;
    }
    const Vec3 away = chance_.point();
    return {{}, {away.x, 0, away.z}};
}

Dot Emitter::newDot(const Birth& birth) {
    const ChangeStyle& change = style_.change;
    Dot out;
    const float life = static_cast<float>(now_.life) * (1 - now_.lifeVariety * chance_.part());
    out.life = std::max(1, static_cast<int>(life));
    out.place = turned_.direction(stretched(birth.place, now_.scale));

    const bool isPoint = now_.volume == EmitterVolume::Point;
    const Vec3 away = isPoint ? chance_.point() : stretched(birth.place, now_.scale);
    const float tilt = now_.spread * chance_.angle();
    const float around = chance_.angle();
    const Vec3 forward = aimed_.direction(
        {std::sin(tilt) * std::cos(around), std::sin(tilt) * std::sin(around), std::cos(tilt)});
    const Vec3 speed = normalized(away) * now_.centerSpeed +
                       normalized(birth.fromAxis) * now_.axisSpeed + forward * now_.forwardSpeed +
                       chance_.point() * now_.randomSpeed;
    const Vec3 varied = speed * (chance_.around() * now_.speedVariety + 1);
    out.speed = turned_.direction(now_.scalesSpeed ? stretched(varied, now_.scale) : varied);
    out.inertia = 1 - now_.dragVariety * chance_.part();

    const float size = scale_ * (change.scales ? chance_.around() * change.scaleVariety + 1 : 1);
    out.scale = out.fullScale = {size, size};
    out.variety = static_cast<unsigned>(chance_.part() * static_cast<float>(style_.draw.variety));
    out.flicker = chance_.around() * change.flickerVariety + 1;
    if (change.turns) {
        out.angle = change.angle + change.angleVariety * chance_.half();
        const float turning = change.turnSpeed * (change.turnVariety * chance_.around() + 1);
        out.turnSpeed = chance_.around() < change.turnBalance ? turning : -turning;
    }
    return out;
}

Dot Emitter::newChild(const Dot& parent) {
    const ChildStyle& child = *style_.child;
    Dot out;
    out.isChild = true;
    out.life = std::max(1, child.life);
    out.place = parent.place + normalized(chance_.point()) * (child.scatter * chance_.part());
    const float speed = child.speed * (child.speedVariety * chance_.around() + 1);
    out.speed = parent.speed * child.speedKept + normalized(chance_.point()) * speed;
    out.lasting = parent.moment * child.speedKept;
    out.inertia = parent.inertia;
    out.drag = child.feelsForces ? parent.drag : 1;
    out.velocity = (out.speed + out.lasting) * (out.inertia * out.drag);
    if (child.keepsScale) {
        out.fullScale = {parent.scale.u * child.scaleKept, parent.scale.v * child.scaleKept};
        out.scale = out.fullScale;
    }
    out.primary = child.keepsColor ? dimmed(parent.primary, child.colorKept) : child.primary;
    out.secondary = child.keepsColor ? dimmed(parent.secondary, child.colorKept) : child.secondary;
    out.primary[3] = child.primary[3];
    if (child.keepsAlpha) {
        const float alpha = static_cast<float>(parent.primary[3]) * parent.alpha * child.alphaKept;
        out.primary[3] = static_cast<std::uint8_t>(std::clamp(alpha, 0.0F, 255.0F));
    }
    out.angle = parent.angle;
    out.turnSpeed = child.turns ? child.turnSpeed : 0;
    out.texture = child.texture;
    return out;
}

void Emitter::push(Dot& dot) {
    dot.moment = {};
    if (dot.isChild) {
        dot.speed.y -= style_.child->gravity;
    }
    if (!dot.isChild || style_.child->feelsForces) {
        for (const Force& force : forces_) {
            force.apply(dot, chance_);
        }
    }
    dot.moment = dot.moment + dot.lasting;
    dot.speed = dot.speed * now_.airDrag;
    dot.velocity = (dot.speed + dot.moment) * (dot.inertia * dot.drag);
}

bool Emitter::age(Dot& dot) {
    ++dot.age;
    if (dot.age >= dot.life) {
        return false;
    }
    dot.time = static_cast<float>(dot.age) / static_cast<float>(dot.life);
    if (!dot.isChild || dot.age != 0) {
        push(dot);
    }
    if (dot.isChild) {
        changeChild(dot);
    } else {
        change(dot);
        paint(dot);
        addChildren(dot);
    }
    dot.angle += dot.turnSpeed;
    dot.place = dot.place + dot.velocity;
    return true;
}

void Emitter::change(Dot& dot) {
    const ChangeStyle& change = style_.change;
    if (change.scales) {
        const Vec2 full{1, 1};
        const float across = scaleTime(change.scaleOrder[0], dot, change.scaleCycle[0]);
        dot.scale.u = dot.fullScale.u * change.scale.at(across, full).u;
        dot.scale.v = dot.scale.u;
        if (change.scalesApart) {
            const float up = scaleTime(change.scaleOrder[1], dot, change.scaleCycle[1]);
            dot.scale.v = dot.fullScale.v * change.scale.at(up, full).v;
        }
    }
    if (change.fades) {
        dot.alpha = change.alpha.at(dot.time, {change.alphaMiddle, 0}).u;
    }
    if (change.fades && change.flickers) {
        const float turn = dot.flicker * static_cast<float>(dot.age) * kFlickerStep;
        const float wave = std::sin(turn * (1 - change.flickerRate));
        dot.alpha *= 1 + change.flickerDepth * (wave - 1) / 2;
    }
}

void Emitter::changeChild(Dot& dot) const {
    const float left = 1 - dot.time;
    if (style_.child->shrinks) {
        dot.scale = {dot.fullScale.u * left, dot.fullScale.v * left};
    }
    if (style_.child->fades) {
        dot.alpha = left;
    }
}

void Emitter::paint(Dot& dot) const {
    const DrawStyle& draw = style_.draw;
    const auto pick = [&](FrameOrder order, bool shared, unsigned variety, int count) {
        return shared ? frameIn(order, tick_, 0, 0, count)
                      : frameIn(order, dot.age, static_cast<int>(dot.variety & variety), dot.time,
                                count);
    };
    const int color =
        pick(draw.colorOrder, draw.sharedColor, draw.colorVariety, draw.colorFrames + 1);
    dot.primary = draw.primary.at(color);
    dot.secondary = draw.secondary.at(color);
    dot.texture = draw.texture;
    if (!draw.textures.empty()) {
        const int count = static_cast<int>(draw.textures.size());
        dot.texture = draw.textures[static_cast<std::size_t>(
            pick(draw.textureOrder, draw.sharedTexture, draw.textureVariety, count))];
    }
}

void Emitter::addChildren(const Dot& parent) {
    if (!style_.child) {
        return;
    }
    const ChildStyle& child = *style_.child;
    const int late =
        parent.age - static_cast<int>(static_cast<float>(parent.life - 1) * child.start);
    if (late < 0 || late % (child.pause + 1) != 0) {
        return;
    }
    for (int index = 0; index < child.count && children_.size() < kMostDots; ++index) {
        children_.push_back(newChild(parent));
    }
}

}  // namespace stagekit
