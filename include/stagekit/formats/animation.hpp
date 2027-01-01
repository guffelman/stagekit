#pragma once

#include <array>
#include <span>
#include <string>
#include <vector>

#include "stagekit/formats/skeleton.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

inline constexpr float kFramesPerSecond = 30;

class Track {
public:
    struct Key {
        float frame = 0;
        float value = 0;
        float slopeIn = 0;
        float slopeOut = 0;
    };

    Track() = default;
    explicit Track(std::vector<Key> keys) : keys_(std::move(keys)) {}

    [[nodiscard]] static Track fit(std::span<const float> samples, float tolerance, float step = 0);
    [[nodiscard]] float at(float frame, float fallback) const;
    [[nodiscard]] const std::vector<Key>& keys() const { return keys_; }

private:
    std::vector<Key> keys_;
};

struct AxisTracks {
    Track scale;
    Track angle;
    Track position;
};

struct Playback {
    float frames = 0;
    bool loops = false;

    [[nodiscard]] float frameAt(float seconds) const;
};

struct JointAnimation {
    Playback playback;
    std::vector<std::array<AxisTracks, 3>> joints;

    [[nodiscard]] static JointAnimation read(ByteView data);
    [[nodiscard]] Bytes write() const;
    [[nodiscard]] std::vector<JointPose> pose(const Skeleton& skeleton, float frame) const;
};

struct TextureTransform {
    Vec2 scale{1, 1};
    float angle = 0;
    Vec2 offset;
    bool operator==(const TextureTransform&) const = default;
};

struct TextureAnimation {
    struct Target {
        std::string material;
        std::size_t matrix = 0;
        std::array<AxisTracks, 3> axes;
    };

    Playback playback;
    std::vector<Target> targets;

    [[nodiscard]] static TextureAnimation read(ByteView data);
    [[nodiscard]] Bytes write() const;
    [[nodiscard]] static TextureTransform at(const Target& target, float frame);
};

[[nodiscard]] std::vector<std::string> recoloredMaterials(ByteView colorAnimation);

struct PictureMove {
    std::size_t matrix = 0;
    std::vector<TextureTransform> frames;

    [[nodiscard]] Playback playback() const;
    [[nodiscard]] TextureAnimation::Target target(std::string material) const;
    bool operator==(const PictureMove&) const = default;
};

}  // namespace stagekit
