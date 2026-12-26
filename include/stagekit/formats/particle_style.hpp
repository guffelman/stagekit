#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "stagekit/formats/particles.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

enum class EmitterVolume : std::uint8_t { Cube, Sphere, Cylinder, Torus, Point, Circle, Line };

struct EmitterStyle {
    EmitterVolume volume = EmitterVolume::Point;
    bool even = false;
    bool ordered = false;
    bool scalesSpeed = false;
    Vec3 scale{1, 1, 1};
    Vec3 position;
    Vec3 direction{0, 1, 0};
    Vec3 degrees;
    float centerSpeed = 0;
    float axisSpeed = 0;
    float randomSpeed = 0;
    float forwardSpeed = 0;
    float spread = 0;
    float speedVariety = 0;
    float rate = 0;
    float rateVariety = 0;
    float lifeVariety = 0;
    float sweep = 1;
    float hollow = 0;
    float airDrag = 1;
    float dragVariety = 0;
    int frames = 0;
    int startFrame = 0;
    int life = 1;
    float size = 0;
    int divisions = 0;
    int pause = 0;
};

enum class ForceKind : std::uint8_t {
    Gravity,
    Air,
    Magnet,
    Newton,
    Vortex,
    Random,
    Drag,
    Convection,
    Spin
};
enum class ForceTarget : std::uint8_t { Lasting, Speed, Moment };

struct ForceStyle {
    ForceKind kind = ForceKind::Gravity;
    ForceTarget target = ForceTarget::Lasting;
    unsigned options = 0;
    Vec3 position;
    Vec3 direction;
    float strength = 0;
    float outerStrength = 0;
    float reach = 0;
    float fadeInEnd = 0;
    float fadeOutStart = 1;
    float start = 0;
    float end = 1;
    int cycle = 0;
};

struct CurveKey {
    float time = 0;
    float value = 0;
    float slopeIn = 0;
    float slopeOut = 0;
};

struct EmitterCurve {
    unsigned target = 0;
    bool repeats = false;
    std::vector<CurveKey> keys;

    [[nodiscard]] float at(int frame) const;
};

enum class FrameOrder : std::uint8_t { Once, Repeat, Reverse, Lifetime, Random };

struct ColorKey {
    int frame = 0;
    Color color{};
};

struct ColorTrack {
    Color still{};
    std::vector<ColorKey> keys;

    [[nodiscard]] Color at(int frame) const;
};

enum class ParticleShape : std::uint8_t {
    Point,
    Line,
    Billboard,
    Direction,
    DirectionCross,
    Stripe,
    StripeCross,
    Rotation,
    RotationCross,
    DirectionBillboard,
    UprightBillboard
};
enum class ParticleHeading : std::uint8_t { Speed, Outward, Inward, Emitter, Previous };
enum class ParticleTurn : std::uint8_t { Y, X, Z, Diagonal };

struct FaceStyle {
    ParticleShape shape = ParticleShape::Billboard;
    ParticleHeading heading = ParticleHeading::Speed;
    ParticleTurn turn = ParticleTurn::Y;
    bool flat = false;
    bool hidden = false;
};

struct UvMotion {
    Vec2 offset;
    Vec2 scale{1, 1};
    float turn = 0;
    Vec2 offsetStep;
    Vec2 scaleStep;
    float turnStep = 0;
};

struct ParticleBlend {
    std::uint8_t mode = 0;
    std::uint8_t source = 0;
    std::uint8_t target = 0;
    bool depthTest = true;
    bool depthWrite = false;
    auto operator<=>(const ParticleBlend&) const = default;
};

struct DrawStyle {
    FaceStyle face;
    Vec2 size{1, 1};
    unsigned colorMode = 0;
    bool plainAlpha = false;
    bool newestLast = false;
    bool childrenFirst = false;
    ParticleBlend blend;
    Vec2 tiles{1, 1};
    std::optional<UvMotion> uvMotion;
    std::size_t texture = 0;
    std::optional<std::size_t> cover;
    std::vector<std::uint8_t> textures;
    FrameOrder textureOrder = FrameOrder::Once;
    bool sharedTexture = false;
    unsigned textureVariety = 0;
    ColorTrack primary;
    ColorTrack secondary;
    FrameOrder colorOrder = FrameOrder::Once;
    bool sharedColor = false;
    int colorFrames = 0;
    unsigned colorVariety = 0;
    unsigned variety = 0;
};

struct FadeStyle {
    float inEnd = 0;
    float outStart = 1;
    Vec2 in;
    Vec2 out;

    [[nodiscard]] Vec2 at(float time, const Vec2& middle) const;
};

struct ChangeStyle {
    bool scales = false;
    bool scalesApart = false;
    bool fades = false;
    bool flickers = false;
    bool turns = false;
    std::array<FrameOrder, 2> scaleOrder{};
    std::array<int, 2> scaleCycle{1, 1};
    std::array<int, 2> center{1, 1};
    FadeStyle scale;
    float scaleVariety = 0;
    FadeStyle alpha;
    float alphaMiddle = 1;
    float flickerRate = 0;
    float flickerVariety = 0;
    float flickerDepth = 0;
    float angle = 0;
    float angleVariety = 0;
    float turnSpeed = 0;
    float turnVariety = 0;
    float turnBalance = 0;
};

struct ChildStyle {
    FaceStyle face;
    Vec2 size{1, 1};
    bool keepsScale = false;
    bool keepsAlpha = false;
    bool keepsColor = false;
    bool feelsForces = false;
    bool shrinks = false;
    bool fades = false;
    bool turns = false;
    float scatter = 0;
    float speed = 0;
    float speedVariety = 0;
    float speedKept = 0;
    float gravity = 0;
    float scaleKept = 1;
    float alphaKept = 1;
    float colorKept = 1;
    Color primary{};
    Color secondary{};
    float start = 0;
    int life = 1;
    int count = 0;
    int pause = 0;
    std::size_t texture = 0;
    float turnSpeed = 0;
};

struct ParticleStyle {
    EmitterStyle emitter;
    std::vector<ForceStyle> forces;
    std::vector<EmitterCurve> curves;
    DrawStyle draw;
    ChangeStyle change;
    std::optional<ChildStyle> child;
};

[[nodiscard]] ParticleStyle readStyle(const Particle& particle);

}  // namespace stagekit
