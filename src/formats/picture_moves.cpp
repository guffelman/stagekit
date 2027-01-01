#include "stagekit/formats/picture_moves.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>

namespace stagekit {
namespace {

constexpr long kLongestLoop = 32767;
constexpr float kPictureTolerance = 0.0005F;
constexpr float kAngleTolerance = 10;

Track repeated(const Track& track, float period, long times) {
    if (track.keys().size() < 2) {
        return track;
    }
    std::vector<Track::Key> out;
    for (long time = 0; time < times; ++time) {
        for (Track::Key key : track.keys()) {
            key.frame += static_cast<float>(time) * period;
            if (key.frame <= kLongestLoop) {
                out.push_back(key);
            }
        }
    }
    return Track(std::move(out));
}

long framesOf(const PictureMove& move) { return std::lround(move.playback().frames); }

}  // namespace

Playback PictureMove::playback() const { return {static_cast<float>(frames.size() - 1), true}; }

TextureAnimation::Target PictureMove::target(std::string material) const {
    const auto track = [&](const auto& read, float tolerance) {
        std::vector<float> samples(frames.size());
        std::ranges::transform(frames, samples.begin(), read);
        return Track::fit(samples, tolerance);
    };
    TextureAnimation::Target out{std::move(material), matrix, {}};
    auto& [x, y, z] = out.axes;
    x.scale = track([](const auto& at) { return at.scale.u; }, kPictureTolerance);
    y.scale = track([](const auto& at) { return at.scale.v; }, kPictureTolerance);
    z.angle = track([](const auto& at) { return at.angle; }, kAngleTolerance);
    x.position = track([](const auto& at) { return at.offset.u; }, kPictureTolerance);
    y.position = track([](const auto& at) { return at.offset.v; }, kPictureTolerance);
    return out;
}

bool hasMoves(const Model& model) {
    return std::ranges::any_of(model.materials,
                               [](const Material& material) { return !material.moves.empty(); });
}

Model withMoveNames(Model model) {
    for (std::size_t index = 0; index < model.materials.size(); ++index) {
        Material& material = model.materials[index];
        if (!material.moves.empty()) {
            material.name = std::format("{}_{}", material.name, index);
        }
    }
    return model;
}

TextureAnimation movesOf(const Model& named) {
    long loop = 1;
    for (const Material& material : named.materials) {
        for (const PictureMove& move : material.moves) {
            loop = std::min(std::lcm(loop, framesOf(move)), kLongestLoop);
        }
    }
    TextureAnimation out{{static_cast<float>(loop), true}, {}};
    for (const Material& material : named.materials) {
        for (const PictureMove& move : material.moves) {
            const auto period = static_cast<float>(framesOf(move));
            const long times = (loop + framesOf(move) - 1) / framesOf(move);
            auto& target = out.targets.emplace_back(move.target(material.name));
            for (AxisTracks& axis : target.axes) {
                axis.scale = repeated(axis.scale, period, times);
                axis.angle = repeated(axis.angle, period, times);
                axis.position = repeated(axis.position, period, times);
            }
        }
    }
    return out;
}

}  // namespace stagekit
