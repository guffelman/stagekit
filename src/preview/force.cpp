#include <cmath>

#include "stagekit/preview/emitter.hpp"

namespace stagekit {
namespace {

constexpr unsigned kHasLimit = 0x04;
constexpr unsigned kHasStart = 0x08;
constexpr unsigned kHasEnd = 0x10;
constexpr unsigned kFadesIn = 0x20;
constexpr unsigned kFadesOut = 0x40;
constexpr float kNewtonStrength = 10;

float part(float value, float from, float to) {
    return to == from ? value - from : (value - from) / (to - from);
}

Vec3 limited(const Vec3& value, float most) {
    const float size = length(value);
    return size > most ? value * (most / size) : value;
}

Vec3 spun(const Vec3& point, const Vec3& axis, float angle) {
    return point * std::cos(angle) + cross(axis, point) * std::sin(angle) +
           axis * (dot(axis, point) * (1 - std::cos(angle)));
}

}  // namespace

Force::Force(const ForceStyle& style, const Vec3& emitter, const Matrix& turned)
    : style_(style), center_(style.position - emitter) {
    const Vec3 across = cross(style.position, style.direction);
    axes_ = Matrix(normalized(turned.direction(cross(style.direction, across))),
                   normalized(turned.direction(style.direction)),
                   normalized(turned.direction(across)), {});
}

float Force::fade(float time) const {
    const auto has = [&](unsigned option) { return (style_.options & option) != 0; };
    if ((has(kHasStart) && time < style_.start) || (has(kHasEnd) && time >= style_.end)) {
        return 0;
    }
    if (has(kFadesOut) && time >= style_.fadeOutStart) {
        return 1 - part(time, style_.fadeOutStart, style_.end);
    }
    if (has(kFadesIn) && time < style_.fadeInEnd) {
        return part(time, style_.start, style_.fadeInEnd);
    }
    return 1;
}

Vec3 Force::pull(const Dot& dot, Chance& chance) const {
    const Vec3 toCenter = center_ - dot.place;
    const Vec3 axis = axes_.column(1);
    switch (style_.kind) {
        case ForceKind::Gravity: return style_.direction * style_.strength;
        case ForceKind::Air: return normalized(style_.direction) * style_.strength;
        case ForceKind::Magnet: return normalized(toCenter) * style_.strength;
        case ForceKind::Newton: {
            const float reach = style_.reach * style_.reach;
            const float far = std::fmax(stagekit::dot(toCenter, toCenter), reach);
            const float weaker = far > 0 ? reach / far : 1;
            return normalized(toCenter) * (style_.strength * kNewtonStrength * weaker);
        }
        case ForceKind::Vortex: {
            const Vec3 outward = dot.place - axis * stagekit::dot(axis, dot.place);
            const float size = style_.position.z * style_.position.z;
            const float far =
                size > 0 ? std::fmin(stagekit::dot(outward, outward) / size, 1.0F) : 1;
            return cross(normalized(outward), axis) *
                   std::lerp(style_.strength, style_.outerStrength, far);
        }
        case ForceKind::Convection: {
            const Vec3 across = axes_.column(0) * stagekit::dot(axes_.column(0), dot.place) +
                                axes_.column(2) * stagekit::dot(axes_.column(2), dot.place);
            const Vec3 ring = normalized(across) * style_.reach;
            return normalized(cross(cross(axis, ring), dot.place - ring)) * style_.strength;
        }
        case ForceKind::Random: return chance.point() * style_.strength;
        case ForceKind::Spin: return spun(dot.place, axis, style_.strength) - dot.place;
        case ForceKind::Drag: break;
    }
    return {};
}

void Force::apply(Dot& dot, Chance& chance) const {
    const float strength = dot.isChild ? 1 : fade(dot.time);
    if (style_.kind == ForceKind::Drag) {
        dot.drag *= 1 - strength * (1 - style_.strength);
        return;
    }
    const bool changesNow = style_.cycle != 0 && dot.age % style_.cycle == 0;
    if (style_.kind == ForceKind::Random && dot.age != 0 && !changesNow) {
        return;
    }
    const Vec3 by = pull(dot, chance) * strength;
    switch (style_.target) {
        case ForceTarget::Lasting: dot.lasting = dot.lasting + by; break;
        case ForceTarget::Speed: dot.speed = dot.speed + by; break;
        case ForceTarget::Moment: dot.moment = dot.moment + by; break;
    }
    if (style_.kind == ForceKind::Air && (style_.options & kHasLimit) != 0) {
        dot.speed = limited(dot.speed, style_.outerStrength);
    }
}

}  // namespace stagekit
