#include "stagekit/formats/particle_style.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "stagekit/formats/particle_blocks.hpp"

namespace stagekit {
namespace {

using particle::kBlockHeader;

constexpr float kRadiansPerUnit = 2 * std::numbers::pi_v<float> / 65536;
constexpr std::size_t kShapeSize = 0x34;
constexpr std::size_t kUvMotionSize = 0x28;
constexpr std::size_t kCurveKeys = 0x0C;

class Block {
public:
    explicit Block(ByteView data) : in_(data) {}

    template <Scalar T>
    [[nodiscard]] T at(std::size_t offset) const {
        return in_.at<T>(offset - kBlockHeader);
    }
    [[nodiscard]] float number(std::size_t offset) const { return at<float>(offset); }
    [[nodiscard]] float angle(std::size_t offset) const { return number(offset) * kRadiansPerUnit; }
    [[nodiscard]] Vec2 pair(std::size_t offset) const {
        return {number(offset), number(offset + 4)};
    }
    [[nodiscard]] Vec3 vec3(std::size_t offset) const { return in_.vec3(offset - kBlockHeader); }
    [[nodiscard]] Color color(std::size_t offset) const {
        return {at<std::uint8_t>(offset), at<std::uint8_t>(offset + 1),
                at<std::uint8_t>(offset + 2), at<std::uint8_t>(offset + 3)};
    }
    [[nodiscard]] unsigned bits(unsigned shift, unsigned mask) const {
        return at<std::uint32_t>(8) >> shift & mask;
    }
    [[nodiscard]] bool flag(unsigned bit) const { return bits(bit, 1) != 0; }

private:
    Reader in_;
};

EmitterStyle readEmitter(const Block& in) {
    return {.volume = static_cast<EmitterVolume>(in.bits(8, 7)),
            .even = in.flag(0),
            .ordered = in.flag(1),
            .scalesSpeed = in.flag(2),
            .scale = in.vec3(0x10),
            .position = in.vec3(0x1C),
            .direction = normalized(in.vec3(0x28)),
            .degrees = {static_cast<float>(in.at<std::int16_t>(0x68)),
                        static_cast<float>(in.at<std::int16_t>(0x6A)),
                        static_cast<float>(in.at<std::int16_t>(0x6C))},
            .centerSpeed = in.number(0x34),
            .axisSpeed = in.number(0x38),
            .randomSpeed = in.number(0x3C),
            .forwardSpeed = in.number(0x40),
            .spread = in.number(0x44),
            .speedVariety = in.number(0x48),
            .rate = in.number(0x4C),
            .rateVariety = in.number(0x50),
            .lifeVariety = in.number(0x54),
            .sweep = in.number(0x58),
            .hollow = in.number(0x5C),
            .airDrag = in.number(0x60),
            .dragVariety = in.number(0x64),
            .frames = in.at<std::int16_t>(0x6E),
            .startFrame = in.at<std::int16_t>(0x70),
            .life = in.at<std::int16_t>(0x72),
            .size = static_cast<float>(in.at<std::uint16_t>(0x74)),
            .divisions = in.at<std::uint16_t>(0x76),
            .pause = in.at<std::uint8_t>(0x78)};
}

ForceStyle readForce(const Block& in) {
    return {.kind = static_cast<ForceKind>(in.bits(0, 0xF)),
            .target = static_cast<ForceTarget>(in.bits(8, 3)),
            .options = in.bits(16, 0xFFFF),
            .position = in.vec3(0x0C),
            .direction = in.vec3(0x18),
            .strength = in.number(0x24),
            .outerStrength = in.number(0x28),
            .reach = in.number(0x2C),
            .fadeInEnd = in.number(0x30),
            .fadeOutStart = in.number(0x34),
            .start = in.number(0x38),
            .end = in.number(0x3C),
            .cycle = in.at<std::uint8_t>(0x40)};
}

EmitterCurve readCurve(const Block& in) {
    EmitterCurve out{.target = in.at<std::uint8_t>(8), .repeats = in.at<std::uint8_t>(0xB) != 0};
    for (std::size_t index = 0; index < in.at<std::uint8_t>(9); ++index) {
        const std::size_t at = kCurveKeys + index * sizeof(CurveKey);
        out.keys.push_back(
            {in.number(at), in.number(at + 4), in.number(at + 8), in.number(at + 12)});
    }
    return out;
}

FaceStyle readFace(const Block& in) {
    constexpr unsigned kTurns = 4;
    return {.shape = static_cast<ParticleShape>(in.bits(0, 0xF)),
            .heading = static_cast<ParticleHeading>(in.bits(4, 7)),
            .turn = static_cast<ParticleTurn>(in.bits(7, 7) % kTurns),
            .flat = in.flag(10)};
}

UvMotion readUvMotion(const Block& in) {
    return {.offset = in.pair(kShapeSize),
            .scale = in.pair(kShapeSize + 0x08),
            .turn = in.angle(kShapeSize + 0x10),
            .offsetStep = in.pair(kShapeSize + 0x14),
            .scaleStep = in.pair(kShapeSize + 0x1C),
            .turnStep = in.angle(kShapeSize + 0x24)};
}

std::vector<ColorKey> readColors(const Block& in, std::size_t at, std::size_t count) {
    constexpr std::size_t kKeySize = 6;
    std::vector<ColorKey> out;
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t key = at + index * kKeySize;
        out.push_back({in.at<std::int16_t>(key), in.color(key + 2)});
    }
    return out;
}

ParticleBlend readBlend(const Block& in) {
    const auto blend = in.at<std::uint16_t>(0x18);
    const auto depth = in.at<std::uint8_t>(0x1D);
    return {.mode = static_cast<std::uint8_t>(blend & 3U),
            .source = static_cast<std::uint8_t>(blend >> 2U & 0xFU),
            .target = static_cast<std::uint8_t>(blend >> 6U & 0xFU),
            .depthTest = (depth & 1U) != 0,
            .depthWrite = (depth >> 4U & 1U) != 0};
}

DrawStyle readDraw(const Block& in) {
    const auto textureFlags = in.at<std::uint8_t>(0x1E);
    const auto colorFlags = in.at<std::uint8_t>(0x21);
    DrawStyle out{
        .face = readFace(in),
        .size = in.pair(0x10),
        .colorMode = in.bits(15, 7),
        .plainAlpha = in.flag(18),
        .newestLast = in.flag(21),
        .childrenFirst = in.flag(22),
        .blend = readBlend(in),
        .tiles = {1 + static_cast<float>(in.bits(25, 1)), 1 + static_cast<float>(in.bits(26, 1))},
        .texture = in.at<std::uint8_t>(0x20),
        .textureOrder = static_cast<FrameOrder>(textureFlags >> 2U & 7U),
        .sharedTexture = in.flag(14),
        .textureVariety = in.at<std::uint8_t>(0x30),
        .primary = {in.color(0x26)},
        .secondary = {in.color(0x2A)},
        .colorOrder = static_cast<FrameOrder>(colorFlags >> 4U & 7U),
        .sharedColor = in.flag(12),
        .colorFrames = in.at<std::int16_t>(0x24),
        .colorVariety = in.at<std::uint8_t>(0x2F),
        .variety = in.at<std::uint8_t>(0x2E)};
    out.face.hidden = in.flag(27);
    std::size_t at = kShapeSize;
    if (in.flag(24)) {
        out.uvMotion = readUvMotion(in);
        at += kUvMotionSize;
    }
    if ((textureFlags & 1U) != 0) {
        for (std::size_t index = 0; index < in.at<std::uint8_t>(0x1F); ++index) {
            out.textures.push_back(in.at<std::uint8_t>(at + index));
        }
    }
    if ((colorFlags & 2U) != 0) {
        out.primary.keys = readColors(in, in.at<std::uint16_t>(0x0C), in.at<std::uint8_t>(0x22));
    }
    if ((colorFlags & 8U) != 0) {
        out.secondary.keys = readColors(in, in.at<std::uint16_t>(0x0E), in.at<std::uint8_t>(0x23));
    }
    return out;
}

ChangeStyle readChange(const Block& in) {
    return {.scales = in.flag(0),
            .scalesApart = in.flag(1),
            .fades = in.flag(16),
            .flickers = in.flag(17),
            .turns = in.flag(24),
            .scaleOrder = {static_cast<FrameOrder>(in.bits(8, 3)),
                           static_cast<FrameOrder>(in.bits(10, 3))},
            .scaleCycle = {in.at<std::int16_t>(0x28), in.at<std::int16_t>(0x2A)},
            .center = {static_cast<int>(in.bits(12, 3)), static_cast<int>(in.bits(14, 3))},
            .scale = {in.number(0x0C),
                      in.number(0x10),
                      {in.number(0x14), in.number(0x1C)},
                      {in.number(0x18), in.number(0x20)}},
            .scaleVariety = in.number(0x24),
            .alpha = {in.number(0x2C), in.number(0x30), {in.number(0x34)}, {in.number(0x3C)}},
            .alphaMiddle = in.number(0x38),
            .flickerRate = in.number(0x40),
            .flickerVariety = in.number(0x44),
            .flickerDepth = in.number(0x48),
            .angle = in.angle(0x4C),
            .angleVariety = in.angle(0x50),
            .turnSpeed = in.angle(0x54),
            .turnVariety = in.number(0x58),
            .turnBalance = in.number(0x5C)};
}

ChildStyle readChild(const Block& in) {
    return {.face = readFace(in),
            .size = in.pair(0x20),
            .keepsScale = in.flag(16),
            .keepsAlpha = in.flag(17),
            .keepsColor = in.flag(18),
            .feelsForces = in.flag(21),
            .shrinks = in.flag(22),
            .fades = in.flag(23),
            .turns = in.flag(24),
            .scatter = in.number(0x0C),
            .speed = in.number(0x10),
            .speedVariety = in.number(0x14),
            .speedKept = in.number(0x18),
            .gravity = in.number(0x1C),
            .scaleKept = in.number(0x28),
            .alphaKept = in.number(0x2C),
            .colorKept = in.number(0x30),
            .primary = in.color(0x34),
            .secondary = in.color(0x38),
            .start = in.number(0x3C),
            .life = in.at<std::int16_t>(0x40),
            .count = in.at<std::int16_t>(0x42),
            .pause = in.at<std::uint8_t>(0x44),
            .texture = in.at<std::uint8_t>(0x45),
            .turnSpeed = static_cast<float>(in.at<std::int16_t>(0x46)) * kRadiansPerUnit};
}

float hermite(float time, const CurveKey& from, const CurveKey& to) {
    const float span = to.time - from.time;
    const float t = (time - from.time) / span;
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * from.value + (3 * t2 - 2 * t3) * to.value +
           (t3 - 2 * t2 + t) * span * from.slopeOut + (t3 - t2) * span * to.slopeIn;
}

}  // namespace

float EmitterCurve::at(int frame) const {
    if (keys.empty()) {
        return 0;
    }
    float time = static_cast<float>(frame);
    if (repeats) {
        time = std::fmod(time, std::floor(keys.back().time) + 1);
    }
    const auto next = std::ranges::upper_bound(keys, time, {}, &CurveKey::time);
    if (next == keys.begin()) {
        return keys.front().value;
    }
    return next == keys.end() ? keys.back().value : hermite(time, *std::prev(next), *next);
}

Color ColorTrack::at(int frame) const {
    if (keys.empty()) {
        return still;
    }
    const auto next = std::ranges::upper_bound(keys, frame, {}, &ColorKey::frame);
    if (next == keys.begin() || next == keys.end()) {
        return next == keys.begin() ? keys.front().color : keys.back().color;
    }
    const auto from = std::prev(next);
    const float part =
        static_cast<float>(frame - from->frame) / static_cast<float>(next->frame - from->frame);
    Color out{};
    for (std::size_t index = 0; index < out.size(); ++index) {
        out[index] = static_cast<std::uint8_t>(std::lerp(
            static_cast<float>(from->color[index]), static_cast<float>(next->color[index]), part));
    }
    return out;
}

Vec2 FadeStyle::at(float time, const Vec2& middle) const {
    if (time < inEnd) {
        const float part = time / inEnd;
        return {std::lerp(in.u, middle.u, part), std::lerp(in.v, middle.v, part)};
    }
    if (time > outStart && outStart < 1) {
        const float part = (time - outStart) / (1 - outStart);
        return {std::lerp(middle.u, out.u, part), std::lerp(middle.v, out.v, part)};
    }
    return middle;
}

ParticleStyle readStyle(const Particle& particle) {
    ParticleStyle out;
    for (const ParticleBlock& block : particle.blocks) {
        const Block in(block.data);
        switch (block.kind) {
            case particle::kEmitter: out.emitter = readEmitter(in); break;
            case particle::kField: out.forces.push_back(readForce(in)); break;
            case particle::kCurve: out.curves.push_back(readCurve(in)); break;
            case particle::kShape: out.draw = readDraw(in); break;
            case particle::kChange: out.change = readChange(in); break;
            case particle::kChild: out.child = readChild(in); break;
            default: break;
        }
    }
    if (const ParticleBlock* cover = particle.find(particle::kCover)) {
        if (const Block in(cover->data); in.flag(8)) {
            out.draw.cover = in.at<std::uint8_t>(0x26);
        }
    }
    if (const ParticleBlock* shape = particle.find(particle::kShape); shape && out.child) {
        out.child->face.hidden = Block(shape->data).flag(28);
    }
    return out;
}

}  // namespace stagekit
