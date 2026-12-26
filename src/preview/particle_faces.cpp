#include "stagekit/preview/particle_faces.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace stagekit {
namespace {

constexpr float kHalf = 25;

struct Corner {
    Vec2 at;
    Vec2 uv;
};
using Square = std::array<Corner, 4>;

struct Axes {
    Vec3 across;
    Vec3 up;
    Vec3 depth;
};

bool isStripe(ParticleShape shape) {
    return shape == ParticleShape::Stripe || shape == ParticleShape::StripeCross;
}

bool isCross(ParticleShape shape) {
    return shape == ParticleShape::DirectionCross || shape == ParticleShape::RotationCross;
}

Color faded(Color color, float alpha) {
    const float value = static_cast<float>(color[3]) * alpha;
    color[3] = static_cast<std::uint8_t>(std::clamp(value, 0.0F, 255.0F));
    return color;
}

Vec2 moved(const Vec2& uv, const UvMotion& motion, const Vec2& tiles, int frame) {
    const float time = static_cast<float>(frame);
    const Vec2 middle{tiles.u / 2, tiles.v / 2};
    const float u = uv.u - middle.u - motion.offset.u - time * motion.offsetStep.u;
    const float v = uv.v - middle.v - motion.offset.v - time * motion.offsetStep.v;
    const float turn = motion.turn + time * motion.turnStep;
    const float sine = std::sin(turn);
    const float cosine = std::cos(turn);
    return {(motion.scale.u + time * motion.scaleStep.u) * (u * cosine - v * sine) + middle.u,
            (motion.scale.v + time * motion.scaleStep.v) * (u * sine + v * cosine) + middle.v};
}

Axes turned(const Axes& axes, ParticleTurn turn, float angle) {
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    switch (turn) {
        case ParticleTurn::Y:
            return {axes.across * cosine + axes.depth * sine, axes.up,
                    axes.depth * cosine - axes.across * sine};
        case ParticleTurn::X:
            return {axes.across, axes.up * cosine + axes.depth * sine,
                    axes.depth * cosine - axes.up * sine};
        case ParticleTurn::Z:
            return {axes.across * cosine + axes.up * sine, axes.up * cosine - axes.across * sine,
                    axes.depth};
        case ParticleTurn::Diagonal: break;
    }
    const float third = (1 - cosine) / 3;
    const float side = sine / std::numbers::sqrt3_v<float>;
    const float same = third + cosine;
    const float next = third + side;
    const float last = third - side;
    return {axes.across * same + axes.up * next + axes.depth * last,
            axes.across * last + axes.up * same + axes.depth * next,
            axes.across * next + axes.up * last + axes.depth * same};
}

class FaceMaker {
public:
    FaceMaker(const Emitter& emitter, const Matrix& place, const ParticleView& view)
        : emitter_(emitter),
          style_(emitter.style()),
          place_(place),
          view_(view),
          grown_(length(place.column(0))) {}

    void addDots(const std::vector<Dot>& dots, const FaceStyle& face, const Vec2& size) {
        if (face.hidden || dots.empty()) {
            return;
        }
        if (isStripe(face.shape)) {
            addStripe(dots, face, size, false);
            if (face.shape == ParticleShape::StripeCross) {
                addStripe(dots, face, size, true);
            }
            return;
        }
        for (std::size_t index = 0; index < dots.size(); ++index) {
            const std::size_t at = style_.draw.newestLast ? index : dots.size() - 1 - index;
            addDot(dots, at, face, size);
        }
    }

    [[nodiscard]] std::vector<ParticleRun> take() { return std::move(runs_); }

private:
    [[nodiscard]] Vec3 placeOf(const Dot& dot) const {
        return place_.point(style_.emitter.position + dot.place);
    }

    [[nodiscard]] Square square(const Dot& dot) const {
        const Vec2 tiles = dot.isChild ? Vec2{1, 1} : style_.draw.tiles;
        const std::array<int, 2> center = dot.isChild ? std::array{1, 1} : style_.change.center;
        const float left = -kHalf * static_cast<float>(center[0]);
        const float top = kHalf * static_cast<float>(center[1]);
        const float right = left + 2 * kHalf;
        const float bottom = top - 2 * kHalf;
        return {{{{left, top}, {0, 0}},
                 {{right, top}, {tiles.u, 0}},
                 {{right, bottom}, tiles},
                 {{left, bottom}, {0, tiles.v}}}};
    }

    [[nodiscard]] Vec3 heading(const std::vector<Dot>& dots, std::size_t at,
                               ParticleHeading heading) const {
        const Dot& dot = dots[at];
        switch (heading) {
            case ParticleHeading::Speed: return dot.velocity;
            case ParticleHeading::Outward: return dot.place;
            case ParticleHeading::Inward: return dot.place * -1;
            case ParticleHeading::Emitter: return emitter_.direction();
            case ParticleHeading::Previous: break;
        }
        const bool first = at + 1 == dots.size();
        return first ? dot.place * -1 : dots[at + 1].place - dot.place;
    }

    [[nodiscard]] std::optional<Axes> headed(const Vec3& heading) const {
        const Vec3 up = normalized(heading);
        const Vec3 side = normalized(cross({0, 1, 0}, up));
        if (up == Vec3{} || side == Vec3{}) {
            return std::nullopt;
        }
        return Axes{cross(up, side), up, side};
    }

    [[nodiscard]] std::optional<Axes> axesOf(const std::vector<Dot>& dots, std::size_t at,
                                             const FaceStyle& face) const {
        const float angle = dots[at].angle;
        const Vec3 screenUp = view_.up;
        switch (face.shape) {
            case ParticleShape::Direction:
            case ParticleShape::DirectionCross: {
                const auto axes = headed(place_.direction(heading(dots, at, face.heading)));
                return axes ? std::optional(turned(*axes, face.turn, angle)) : std::nullopt;
            }
            case ParticleShape::Rotation:
            case ParticleShape::RotationCross: {
                const Axes own{normalized(place_.column(0)), normalized(place_.column(1)),
                               normalized(place_.column(2))};
                return turned(own, face.turn, angle);
            }
            case ParticleShape::DirectionBillboard: {
                const Vec3 to = place_.direction(heading(dots, at, face.heading));
                const Vec3 across = normalized(cross(to, view_.back));
                return across == Vec3{}
                           ? std::nullopt
                           : std::optional(Axes{across, cross(view_.back, across), view_.back});
            }
            case ParticleShape::UprightBillboard:
                return turned({view_.right, {0, 1, 0}, cross(view_.right, {0, 1, 0})},
                              ParticleTurn::Z, angle);
            default: return turned({view_.right, screenUp, view_.back}, ParticleTurn::Z, angle);
        }
    }

    void addDot(const std::vector<Dot>& dots, std::size_t at, const FaceStyle& face,
                const Vec2& size) {
        const auto axes = axesOf(dots, at, face);
        if (!axes) {
            return;
        }
        const Dot& dot = dots[at];
        const float width = size.u * dot.scale.u * grown_;
        const float height = size.v * dot.scale.v * grown_;
        const Vec3 across = axes->across * width;
        const Vec3 up = face.flat ? axes->depth * -height : axes->up * height;
        addSquare(dot, across, up);
        if (isCross(face.shape)) {
            addSquare(dot, axes->depth * width, axes->up * height);
        }
    }

    void addSquare(const Dot& dot, const Vec3& across, const Vec3& up) {
        const Vec3 center = placeOf(dot);
        const Color primary = faded(dot.primary, dot.alpha);
        std::array<ParticleVertex, 4> corners;
        std::ranges::transform(square(dot), corners.begin(), [&](const Corner& corner) {
            const bool moves = style_.draw.uvMotion && !dot.isChild;
            const Vec2 uv =
                moves ? moved(corner.uv, *style_.draw.uvMotion, style_.draw.tiles, dot.age)
                      : corner.uv;
            return ParticleVertex{center + across * corner.at.u + up * corner.at.v, uv, corner.uv,
                                  primary, dot.secondary};
        });
        addQuad(dot.texture, corners);
    }

    void addStripe(const std::vector<Dot>& dots, const FaceStyle& face, const Vec2& size,
                   bool upright) {
        const float step = 1 / static_cast<float>(std::max<std::size_t>(dots.size() - 1, 1));
        const float center = static_cast<float>(style_.change.center[0]);
        std::array<ParticleVertex, 2> previous;
        for (std::size_t index = 0; index < dots.size(); ++index) {
            const std::size_t at = dots.size() - 1 - index;
            const Dot& dot = dots[at];
            const Axes axes = headed(place_.direction(heading(dots, at, face.heading)))
                                  .value_or(Axes{{0, 0, 1}, {0, 1, 0}, {1, 0, 0}});
            const float angle = dot.angle + (upright ? std::numbers::pi_v<float> / 2 : 0);
            const Vec3 side = axes.depth * std::cos(angle) + axes.across * std::sin(angle);
            const float width = (upright ? size.v * dot.scale.v : size.u * dot.scale.u) * grown_;
            const Vec3 reach = side * (width * kHalf);
            const float along = static_cast<float>(index) * step;
            const std::array edge{stripeCorner(dot, reach * -center, {0, along}),
                                  stripeCorner(dot, reach * (2 - center), {1, along})};
            if (index > 0) {
                addQuad(stripeTexture(dot), {previous[0], previous[1], edge[1], edge[0]});
            }
            previous = edge;
        }
    }

    [[nodiscard]] ParticleVertex stripeCorner(const Dot& dot, const Vec3& offset,
                                              const Vec2& uv) const {
        const DrawStyle& draw = style_.draw;
        const bool moves = draw.uvMotion && !dot.isChild;
        const bool still = !dot.isChild && !draw.sharedColor;
        return {placeOf(dot) + offset,
                moves ? moved(uv, *draw.uvMotion, draw.tiles, emitter_.tick()) : uv, uv,
                still ? draw.primary.still : dot.primary,
                still ? draw.secondary.still : dot.secondary};
    }

    [[nodiscard]] std::size_t stripeTexture(const Dot& dot) const {
        return dot.isChild || style_.draw.sharedTexture ? dot.texture : style_.draw.texture;
    }

    void addQuad(std::size_t texture, const std::array<ParticleVertex, 4>& corners) {
        if (runs_.empty() || runs_.back().texture != texture) {
            runs_.push_back({texture, {}});
        }
        for (const std::size_t index : {0U, 1U, 2U, 0U, 2U, 3U}) {
            runs_.back().corners.push_back(corners[index]);
        }
    }

    const Emitter& emitter_;
    const ParticleStyle& style_;
    const Matrix& place_;
    const ParticleView& view_;
    float grown_;
    std::vector<ParticleRun> runs_;
};

}  // namespace

std::vector<ParticleRun> particleFaces(const Emitter& emitter, const Matrix& place,
                                       const ParticleView& view) {
    const ParticleStyle& style = emitter.style();
    FaceMaker maker(emitter, place, view);
    const auto addChildren = [&] {
        if (style.child) {
            const Vec2& size = style.child->keepsScale ? style.draw.size : style.child->size;
            maker.addDots(emitter.children(), style.child->face, size);
        }
    };
    if (style.draw.childrenFirst) {
        addChildren();
    }
    maker.addDots(emitter.dots(), style.draw.face, style.draw.size);
    if (!style.draw.childrenFirst) {
        addChildren();
    }
    return maker.take();
}

}  // namespace stagekit
