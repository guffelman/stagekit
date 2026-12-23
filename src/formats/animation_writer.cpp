#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "formats/animation_blocks.hpp"
#include "formats/model_blocks.hpp"
#include "stagekit/formats/animation.hpp"

namespace stagekit {
namespace {

using model::kAlignment;

constexpr std::size_t kMaxValues = 0xFFFF;
constexpr float kMaxAngle = 32767;
constexpr float kMinAngle = -32768;
constexpr std::string_view kPadding = "This is padding data to alignment";

template <Scalar T>
class ValueTable {
public:
    explicit ValueTable(float scale) : scale_(scale) {}

    void put(const Track& track, float fallback, Writer& out) {
        const auto& keys = track.keys();
        const bool split = std::ranges::any_of(
            keys, [](const Track::Key& key) { return key.slopeIn != key.slopeOut; });
        std::vector<T> run;
        if (keys.size() < 2) {
            run.push_back(quantize(keys.empty() ? fallback : keys.front().value));
        } else {
            for (const Track::Key& key : keys) {
                run.push_back(static_cast<T>(key.frame));
                run.push_back(quantize(key.value));
                run.push_back(quantize(key.slopeIn));
                if (split) {
                    run.push_back(quantize(key.slopeOut));
                }
            }
        }
        out.put<std::uint16_t>(std::max<std::size_t>(keys.size(), 1));
        out.put<std::uint16_t>(add(run));
        out.put<std::uint16_t>(split ? 1 : 0);
    }

    [[nodiscard]] const std::vector<T>& values() const { return values_; }

private:
    [[nodiscard]] T quantize(float value) const {
        if constexpr (std::same_as<T, float>) {
            return value;
        } else {
            return static_cast<T>(std::lround(std::clamp(value / scale_, kMinAngle, kMaxAngle)));
        }
    }

    [[nodiscard]] std::size_t add(const std::vector<T>& run) {
        const auto found = std::ranges::search(values_, run);
        const auto index = static_cast<std::size_t>(found.begin() - values_.begin());
        if (found.empty()) {
            values_.insert(values_.end(), run.begin(), run.end());
        }
        if (values_.size() > kMaxValues) {
            fail("the animation has too many keys, make it shorter or simpler");
        }
        return index;
    }

    float scale_;
    std::vector<T> values_;
};

unsigned chooseShift(const JointAnimation& animation) {
    float low = 0;
    float high = 0;
    for (const auto& axes : animation.joints) {
        for (const AxisTracks& axis : axes) {
            for (const Track::Key& key : axis.angle.keys()) {
                low = std::min({low, key.value, key.slopeIn, key.slopeOut});
                high = std::max({high, key.value, key.slopeIn, key.slopeOut});
            }
        }
    }
    return angleShift(low, high);
}

void pad(Writer& out) {
    const std::size_t used = out.size() % kAlignment;
    if (used != 0) {
        out.putText(kPadding.substr(used, kAlignment - used));
    }
}

template <Scalar T>
void addTable(Writer& block, std::size_t field, const std::vector<T>& values) {
    pad(block);
    block.patch<std::uint32_t>(field, block.size());
    for (const T value : values) {
        block.put<T>(value);
    }
}

std::vector<float> estimateSlopes(std::span<const float> samples) {
    std::vector<float> out(samples.size());
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const std::size_t before = index == 0 ? 0 : index - 1;
        const std::size_t after = std::min(index + 1, samples.size() - 1);
        out[index] = (samples[after] - samples[before]) / static_cast<float>(after - before);
    }
    return out;
}

std::optional<std::size_t> worstFrame(const Track& curve, std::span<const float> samples,
                                      std::size_t from, std::size_t to, float tolerance) {
    std::optional<std::size_t> out;
    for (std::size_t frame = from + 1; frame < to; ++frame) {
        const float error = std::abs(curve.at(static_cast<float>(frame), 0) - samples[frame]);
        if (error > tolerance) {
            tolerance = error;
            out = frame;
        }
    }
    return out;
}

Bytes packFile(ByteView block) {
    Writer out;
    out.putText("J3D1bck1");
    out.put<std::uint32_t>(model::kFileHeaderSize + block.size());
    out.put<std::uint32_t>(1);
    out.fill(16, 0xFF);
    out.putBytes(block);
    return out.take();
}

}  // namespace

unsigned angleShift(float low, float high) {
    int shift = 0;
    while (std::ldexp(kMaxAngle, shift) < high || std::ldexp(kMinAngle, shift) > low) {
        ++shift;
    }
    return static_cast<unsigned>(shift);
}

Track Track::fit(std::span<const float> samples, float tolerance, float step) {
    if (samples.empty()) {
        return {};
    }
    const auto [low, high] = std::ranges::minmax(samples);
    if (high - low <= tolerance) {
        return Track({{0, samples.front(), 0, 0}});
    }
    const std::vector<float> slopes = estimateSlopes(samples);
    const auto rounded = [&](float value) {
        return step > 0 ? std::round(value / step) * step : value;
    };
    const auto keyAt = [&](std::size_t index) {
        const float slope = rounded(slopes[index]);
        return Key{static_cast<float>(index), rounded(samples[index]), slope, slope};
    };
    std::set<std::size_t> frames{0, samples.size() - 1};
    std::vector<std::pair<std::size_t, std::size_t>> spans{{0, samples.size() - 1}};
    while (!spans.empty()) {
        const auto [from, to] = spans.back();
        spans.pop_back();
        const Track curve({keyAt(from), keyAt(to)});
        if (const auto worst = worstFrame(curve, samples, from, to, tolerance)) {
            frames.insert(*worst);
            spans.push_back({from, *worst});
            spans.push_back({*worst, to});
        }
    }
    std::vector<Key> keys;
    for (const std::size_t frame : frames) {
        keys.push_back(keyAt(frame));
    }
    return Track(std::move(keys));
}

Bytes JointAnimation::write() const {
    const unsigned shift = chooseShift(*this);
    ValueTable<float> scales(1);
    ValueTable<std::int16_t> angles(std::ldexp(1.0F, static_cast<int>(shift)));
    ValueTable<float> positions(1);
    Writer tracks;
    for (const auto& axes : joints) {
        for (const AxisTracks& axis : axes) {
            scales.put(axis.scale, 1, tracks);
            angles.put(axis.angle, 0, tracks);
            positions.put(axis.position, 0, tracks);
        }
    }
    Writer block = model::beginBlock("ANK1");
    block.put<std::uint8_t>(playback.loops ? 2 : 0);
    block.put<std::uint8_t>(shift);
    block.put<std::int16_t>(std::lround(playback.frames));
    block.put<std::uint16_t>(joints.size());
    block.put<std::uint16_t>(scales.values().size());
    block.put<std::uint16_t>(angles.values().size());
    block.put<std::uint16_t>(positions.values().size());
    block.align(0x40);
    block.patch<std::uint32_t>(ank1::kTracks, block.size());
    block.putBytes(tracks.view());
    addTable(block, ank1::kScales, scales.values());
    addTable(block, ank1::kAngles, angles.values());
    addTable(block, ank1::kPositions, positions.values());
    pad(block);
    return packFile(model::finishBlock(std::move(block)));
}

}  // namespace stagekit
