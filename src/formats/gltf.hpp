#pragma once

#include <cstdint>

namespace stagekit::gltf {

inline constexpr std::uint32_t kMagic = 0x46546C67;
inline constexpr std::uint32_t kJsonChunk = 0x4E4F534A;
inline constexpr std::uint32_t kBinChunk = 0x004E4942;

inline constexpr unsigned kByte = 5120;
inline constexpr unsigned kUnsignedByte = 5121;
inline constexpr unsigned kShort = 5122;
inline constexpr unsigned kUnsignedShort = 5123;
inline constexpr unsigned kUnsignedInt = 5125;
inline constexpr unsigned kFloat = 5126;

inline constexpr unsigned kArrayBuffer = 34962;
inline constexpr unsigned kElementArrayBuffer = 34963;

inline constexpr int kRepeat = 10497;
inline constexpr int kClampToEdge = 33071;
inline constexpr int kMirroredRepeat = 33648;

inline constexpr int kTriangles = 4;
inline constexpr int kTriangleStrip = 5;
inline constexpr int kTriangleFan = 6;

}  // namespace stagekit::gltf
