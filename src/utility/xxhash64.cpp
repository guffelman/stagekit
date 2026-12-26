#include "stagekit/utility/xxhash64.hpp"

#include <array>
#include <bit>
#include <cstddef>

namespace stagekit {
namespace {

constexpr std::uint64_t kPrime1 = 0x9E3779B185EBCA87;
constexpr std::uint64_t kPrime2 = 0xC2B2AE3D27D4EB4F;
constexpr std::uint64_t kPrime3 = 0x165667B19E3779F9;
constexpr std::uint64_t kPrime4 = 0x85EBCA77C2B2AE63;
constexpr std::uint64_t kPrime5 = 0x27D4EB2F165667C5;
constexpr std::size_t kLanes = 4;
constexpr std::size_t kStripe = 32;

std::uint64_t littleEndian(ByteView data, std::size_t size) {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < size; ++index) {
        value |= std::uint64_t{data[index]} << (8 * index);
    }
    return value;
}

std::uint64_t mix(std::uint64_t lane, std::uint64_t word) {
    return std::rotl(lane + word * kPrime2, 31) * kPrime1;
}

std::uint64_t mixStripes(ByteView& data) {
    std::array<std::uint64_t, kLanes> lanes{kPrime1 + kPrime2, kPrime2, 0, 0 - kPrime1};
    for (; data.size() >= kStripe; data = data.subspan(kStripe)) {
        for (std::size_t lane = 0; lane < kLanes; ++lane) {
            lanes[lane] = mix(lanes[lane], littleEndian(data.subspan(lane * 8), 8));
        }
    }
    std::uint64_t hash = std::rotl(lanes[0], 1) + std::rotl(lanes[1], 7) + std::rotl(lanes[2], 12) +
                         std::rotl(lanes[3], 18);
    for (const std::uint64_t lane : lanes) {
        hash = (hash ^ mix(0, lane)) * kPrime1 + kPrime4;
    }
    return hash;
}

std::uint64_t mixRest(std::uint64_t hash, ByteView data) {
    for (; data.size() >= 8; data = data.subspan(8)) {
        hash = std::rotl(hash ^ mix(0, littleEndian(data, 8)), 27) * kPrime1 + kPrime4;
    }
    if (data.size() >= 4) {
        hash = std::rotl(hash ^ littleEndian(data, 4) * kPrime1, 23) * kPrime2 + kPrime3;
        data = data.subspan(4);
    }
    for (const std::uint8_t byte : data) {
        hash = std::rotl(hash ^ byte * kPrime5, 11) * kPrime1;
    }
    return hash;
}

}  // namespace

std::uint64_t xxHash64(ByteView data) {
    const std::uint64_t size = data.size();
    std::uint64_t hash = data.size() >= kStripe ? mixStripes(data) : kPrime5;
    hash = mixRest(hash + size, data);
    hash = (hash ^ hash >> 33U) * kPrime2;
    hash = (hash ^ hash >> 29U) * kPrime3;
    return hash ^ hash >> 32U;
}

}  // namespace stagekit
