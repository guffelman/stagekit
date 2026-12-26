#include "stagekit/formats/still_animation.hpp"

#include <array>

#include "formats/animation_blocks.hpp"
#include "formats/model_blocks.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kTables = 0x60;
constexpr std::array kAllTables{ttk1::kTracks,  ttk1::kMaterials, ttk1::kNames,  ttk1::kMatrices,
                                ttk1::kCenters, ttk1::kScales,    ttk1::kAngles, ttk1::kPositions};
constexpr std::uint8_t kLoops = 2;
constexpr std::size_t kTrackSize = 6;
constexpr std::size_t kTracksPerAxis = 3;
constexpr std::size_t kPositionTrack = 2;

Writer animationBlock(std::uint16_t frames, std::uint16_t tracks) {
    Writer out;
    out.putText("TTK1");
    out.put<std::uint32_t>(0);
    out.put<std::uint8_t>(kLoops);
    out.put<std::uint8_t>(0);
    out.put<std::uint16_t>(frames);
    out.put<std::uint16_t>(tracks);
    out.fill(kTables - out.size());
    return out;
}

Bytes animationFile(Writer block) {
    const Bytes body = model::finishBlock(std::move(block));
    Writer out;
    out.putText("J3D1btk1");
    out.put<std::uint32_t>(model::kFileHeaderSize + body.size());
    out.put<std::uint32_t>(1);
    out.putText("SVR1");
    out.fill(12, 0xFF);
    out.putBytes(body);
    return out.take();
}

void startTable(Writer& block, std::size_t field) {
    block.align(4);
    block.patch<std::uint32_t>(field, block.size());
}

}  // namespace

Bytes stillAnimation() {
    Writer block = animationBlock(1, 0);
    for (const std::size_t field : kAllTables) {
        startTable(block, field);
    }
    block.putBytes(model::writeNames({}));
    return animationFile(std::move(block));
}

Bytes rollingAnimation(const std::string& material, std::uint16_t frames) {
    const std::array<float, 6> keys{
        0, 0, 1.0F / frames, static_cast<float>(frames), 1, 1.0F / frames};
    Writer block = animationBlock(frames, 3);
    block.patch<std::uint16_t>(ttk1::kPositionCount, keys.size());
    startTable(block, ttk1::kTracks);
    const std::size_t tracks = block.size();
    block.fill(3 * kTracksPerAxis * kTrackSize);
    block.patch<std::uint16_t>(tracks + kPositionTrack * kTrackSize, 2);
    startTable(block, ttk1::kMaterials);
    block.put<std::uint16_t>(0);
    startTable(block, ttk1::kNames);
    block.putBytes(model::writeNames({material}));
    startTable(block, ttk1::kMatrices);
    block.put<std::uint8_t>(0);
    startTable(block, ttk1::kCenters);
    block.put(Vec3{0.5F, 0.5F, 0.5F});
    startTable(block, ttk1::kScales);
    startTable(block, ttk1::kAngles);
    startTable(block, ttk1::kPositions);
    for (const float value : keys) {
        block.put<float>(value);
    }
    return animationFile(std::move(block));
}

}  // namespace stagekit
