#pragma once

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "stagekit/utility/bytes.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

inline constexpr std::size_t kActorSize = 0x20;
inline constexpr std::size_t kScaledActorSize = 0x24;
inline constexpr std::size_t kExitSize = 0xD;
inline constexpr std::size_t kPathSize = 0xC;
inline constexpr std::size_t kPathPointSize = 0x10;
inline constexpr std::size_t kEnvironmentSize = 65;
inline constexpr std::size_t kLayoutNodeSize = 12;
inline constexpr std::string_view kRoomTag = "RTBL";

struct RoomEntry {
    std::vector<std::uint8_t> loads;
    std::uint8_t reverb = 0;
    std::uint8_t flags = 0;
};

struct LayoutNode {
    std::size_t at = 0;
    std::string tag;
    std::uint32_t count = 0;
    std::size_t offset = 0;
};

[[nodiscard]] std::vector<LayoutNode> readNodes(ByteView layout);
[[nodiscard]] std::vector<RoomEntry> readRooms(ByteView layout);
[[nodiscard]] Bytes writeRooms(const std::vector<RoomEntry>& rooms, std::size_t start);

class Layout {
public:
    struct Chunk {
        std::string tag;
        std::uint32_t count = 0;
        Bytes data;

        [[nodiscard]] ByteView record(std::size_t index, std::size_t size) const {
            return Reader(data).slice(index * size, size);
        }
    };

    [[nodiscard]] static Layout read(ByteView data);
    [[nodiscard]] Bytes write() const;

    void add(std::string_view tag, std::uint32_t count, Bytes data);
    void setRooms(std::vector<RoomEntry> rooms) { rooms_ = std::move(rooms); }
    [[nodiscard]] const Chunk* find(std::string_view tag) const;
    [[nodiscard]] const std::vector<Chunk>& chunks() const { return chunks_; }

private:
    std::vector<Chunk> chunks_;
    std::vector<RoomEntry> rooms_;
};

struct ActorRecord {
    std::string name;
    std::uint32_t params = 0xFFFFFFFF;
    Vec3 position;
    std::array<std::int16_t, 3> angle{};
    std::uint16_t setId = 0xFFFF;

    [[nodiscard]] static ActorRecord read(ByteView data);
    void write(Writer& out) const;
};

[[nodiscard]] Vec3 readScale(ByteView actor);

struct PathRecord {
    std::size_t firstPoint = 0;
    std::size_t pointCount = 0;
    bool closed = false;

    [[nodiscard]] static PathRecord read(ByteView data);
};

inline constexpr std::uint8_t kSameHour = 31;
inline constexpr std::uint8_t kUsualLayer = 15;

struct ExitRecord {
    std::string stage;
    std::uint8_t spawn = 0;
    std::uint8_t room = 0;
    std::uint8_t hour = kSameHour;
    std::uint8_t layer = kUsualLayer;
    std::uint8_t fade = 0;
    std::uint8_t fadeSpeed = 0;

    [[nodiscard]] static ExitRecord read(ByteView data);
    void write(Writer& out) const;
    bool operator==(const ExitRecord&) const = default;
};

}  // namespace stagekit
