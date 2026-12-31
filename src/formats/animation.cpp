#include "stagekit/formats/animation.hpp"

#include <algorithm>
#include <cmath>

#include "formats/animation_blocks.hpp"
#include "formats/model_blocks.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kTrackSize = 6;
constexpr std::size_t kAxisSize = 3 * kTrackSize;

struct Tables {
    std::size_t tracks;
    std::size_t scales;
    std::size_t angles;
    std::size_t positions;
};

class TrackReader {
public:
    TrackReader(const Reader& block, const Tables& tables)
        : block_(block),
          tables_(tables),
          angleScale_(std::ldexp(1.0F, block.at<std::uint8_t>(9))) {}

    [[nodiscard]] std::array<AxisTracks, 3> axes(std::size_t index) const {
        return {axis(index * 3), axis(index * 3 + 1), axis(index * 3 + 2)};
    }

private:
    [[nodiscard]] AxisTracks axis(std::size_t index) const {
        const std::size_t at = tables_.tracks + index * kAxisSize;
        return {track<float>(at, tables_.scales, 1),
                track<std::int16_t>(at + kTrackSize, tables_.angles, angleScale_),
                track<float>(at + 2 * kTrackSize, tables_.positions, 1)};
    }

    template <typename T>
    [[nodiscard]] Track track(std::size_t at, std::size_t data, float scale) const {
        const std::size_t count = block_.at<std::uint16_t>(at);
        const std::size_t first = block_.at<std::uint16_t>(at + 2);
        const std::size_t width = block_.at<std::uint16_t>(at + 4) != 0 ? 4 : 3;
        const auto value = [&](std::size_t index) {
            return static_cast<float>(block_.at<T>(data + (first + index) * sizeof(T)));
        };
        if (count == 1) {
            return Track({{0, value(0) * scale, 0, 0}});
        }
        std::vector<Track::Key> keys;
        for (std::size_t key = 0; key < count; ++key) {
            const std::size_t start = key * width;
            keys.push_back({value(start), value(start + 1) * scale, value(start + 2) * scale,
                            value(start + width - 1) * scale});
        }
        return Track(std::move(keys));
    }

    const Reader& block_;
    Tables tables_;
    float angleScale_;
};

Reader openBlock(ByteView data, std::string_view magic, std::string_view tag) {
    const Reader file(data);
    if (!file.hasMagic(magic) || file.text(model::kFileHeaderSize, 4) != tag) {
        fail("not a {} animation", tag);
    }
    return Reader(data.subspan(model::kFileHeaderSize));
}

Playback readPlayback(const Reader& block) {
    return {static_cast<float>(block.at<std::int16_t>(0x0A)), block.at<std::uint8_t>(8) == 2};
}

}  // namespace

float Track::at(float frame, float fallback) const {
    if (keys_.empty()) {
        return fallback;
    }
    const auto after = std::ranges::upper_bound(keys_, frame, {}, &Key::frame);
    if (after == keys_.begin()) {
        return keys_.front().value;
    }
    if (after == keys_.end()) {
        return keys_.back().value;
    }
    const Key& a = *(after - 1);
    const Key& b = *after;
    const float span = b.frame - a.frame;
    const float t = (frame - a.frame) / span;
    const float u = t - 1;
    return a.value * (1 + 2 * t) * u * u + b.value * t * t * (3 - 2 * t) +
           span * t * u * (u * a.slopeOut + t * b.slopeIn);
}

float Playback::frameAt(float seconds) const {
    const float frame = seconds * kFramesPerSecond;
    if (frames <= 0) {
        return 0;
    }
    return loops ? std::fmod(frame, frames) : std::min(frame, frames);
}

JointAnimation JointAnimation::read(ByteView data) {
    const Reader block = openBlock(data, "J3D1bck1", "ANK1");
    const TrackReader tracks(
        block, {block.at<std::uint32_t>(ank1::kTracks), block.at<std::uint32_t>(ank1::kScales),
                block.at<std::uint32_t>(ank1::kAngles), block.at<std::uint32_t>(ank1::kPositions)});
    JointAnimation out{readPlayback(block), {}};
    for (std::size_t joint = 0; joint < block.at<std::uint16_t>(0x0C); ++joint) {
        out.joints.push_back(tracks.axes(joint));
    }
    return out;
}

std::vector<JointPose> JointAnimation::pose(const Skeleton& skeleton, float frame) const {
    std::vector<JointPose> out = skeleton.rest();
    for (std::size_t joint = 0; joint < std::min(out.size(), joints.size()); ++joint) {
        const auto& [x, y, z] = joints[joint];
        const auto angle = [&](const AxisTracks& axis) {
            return static_cast<std::int16_t>(std::lround(axis.angle.at(frame, 0)));
        };
        out[joint] = {{x.scale.at(frame, 1), y.scale.at(frame, 1), z.scale.at(frame, 1)},
                      {angle(x), angle(y), angle(z)},
                      {x.position.at(frame, 0), y.position.at(frame, 0), z.position.at(frame, 0)}};
    }
    return out;
}

TextureAnimation TextureAnimation::read(ByteView data) {
    const Reader block = openBlock(data, "J3D1btk1", "TTK1");
    const TrackReader tracks(
        block, {block.at<std::uint32_t>(ttk1::kTracks), block.at<std::uint32_t>(ttk1::kScales),
                block.at<std::uint32_t>(ttk1::kAngles), block.at<std::uint32_t>(ttk1::kPositions)});
    const std::vector<std::string> names =
        model::readNames(block, block.at<std::uint32_t>(ttk1::kNames));
    const std::size_t count = block.at<std::uint16_t>(ttk1::kTrackCount) / 3U;
    if (count > names.size()) {
        fail("the animation has an index out of range");
    }
    const std::size_t matrices = block.at<std::uint32_t>(ttk1::kMatrices);
    TextureAnimation out{readPlayback(block), {}};
    for (std::size_t index = 0; index < count; ++index) {
        out.targets.push_back(
            {names[index], block.at<std::uint8_t>(matrices + index), tracks.axes(index)});
    }
    return out;
}

std::vector<std::string> recoloredMaterials(ByteView colorAnimation) {
    const bool isKeyed = Reader(colorAnimation).hasMagic("J3D1bpk1");
    const Reader block = isKeyed ? openBlock(colorAnimation, "J3D1bpk1", "PAK1")
                                 : openBlock(colorAnimation, "J3D1bpa1", "PAF1");
    return model::readNames(block, block.at<std::uint32_t>(pak1::kNames));
}

TextureTransform TextureAnimation::at(const Target& target, float frame) {
    const auto& [x, y, z] = target.axes;
    return {{x.scale.at(frame, 1), y.scale.at(frame, 1)},
            z.angle.at(frame, 0),
            {x.position.at(frame, 0), y.position.at(frame, 0)}};
}

}  // namespace stagekit
