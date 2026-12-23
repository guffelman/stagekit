#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/math.hpp"

namespace stagekit {

using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;

template <typename T>
concept Scalar = std::integral<T> || std::same_as<T, float>;

class Reader {
public:
    explicit Reader(ByteView data) : data_(data) {}

    [[nodiscard]] std::size_t size() const { return data_.size(); }
    [[nodiscard]] ByteView slice(std::size_t offset, std::size_t size) const {
        if (offset > data_.size() || size > data_.size() - offset) {
            fail("read of {} bytes at {} is past the end of {} bytes", size, offset, data_.size());
        }
        return data_.subspan(offset, size);
    }
    [[nodiscard]] std::string text(std::size_t offset) const;
    [[nodiscard]] std::string text(std::size_t offset, std::size_t limit) const;
    [[nodiscard]] bool hasMagic(std::string_view magic) const;

    template <Scalar T>
    [[nodiscard]] T at(std::size_t offset) const {
        if constexpr (std::same_as<T, float>) {
            return std::bit_cast<float>(at<std::uint32_t>(offset));
        } else {
            std::uint64_t value = 0;
            for (const std::uint8_t byte : slice(offset, sizeof(T))) {
                value = value << 8U | byte;
            }
            return static_cast<T>(value);
        }
    }

    [[nodiscard]] Vec3 vec3(std::size_t offset) const {
        return {at<float>(offset), at<float>(offset + 4), at<float>(offset + 8)};
    }

private:
    ByteView data_;
};

class Writer {
public:
    [[nodiscard]] std::size_t size() const { return data_.size(); }
    [[nodiscard]] Bytes take() { return std::move(data_); }
    [[nodiscard]] ByteView view() const { return data_; }

    void putBytes(ByteView data) { data_.insert(data_.end(), data.begin(), data.end()); }
    void putText(std::string_view value) { data_.insert(data_.end(), value.begin(), value.end()); }
    void putFixedText(std::string_view value, std::size_t size, char fill = '\0');
    void fill(std::size_t count, std::uint8_t value = 0) { data_.resize(size() + count, value); }
    void align(std::size_t boundary, std::uint8_t value = 0);

    template <Scalar T, Scalar V>
    void put(V value) {
        const std::size_t offset = size();
        fill(sizeof(T));
        patch<T>(offset, value);
    }

    template <typename E>
        requires std::is_enum_v<E>
    void put(E value) {
        put<std::underlying_type_t<E>>(static_cast<std::underlying_type_t<E>>(value));
    }

    void put(const Vec3& v) {
        put<float>(v.x);
        put<float>(v.y);
        put<float>(v.z);
    }

    template <Scalar T, Scalar V>
    void patch(std::size_t offset, V value) {
        if constexpr (std::same_as<T, float>) {
            patch<std::uint32_t>(offset, std::bit_cast<std::uint32_t>(static_cast<float>(value)));
        } else {
            static_assert(std::integral<V>);
            if (!std::in_range<T>(value)) {
                fail("{} does not fit in {} bytes", value, sizeof(T));
            }
            if (offset + sizeof(T) > size()) {
                fail("write at {} is past the end of {} bytes", offset, size());
            }
            const auto bits = static_cast<std::uint64_t>(value);
            for (std::size_t index = 0; index < sizeof(T); ++index) {
                const std::size_t shift = 8 * (sizeof(T) - 1 - index);
                data_[offset + index] = static_cast<std::uint8_t>(bits >> shift);
            }
        }
    }

private:
    Bytes data_;
};

}  // namespace stagekit
