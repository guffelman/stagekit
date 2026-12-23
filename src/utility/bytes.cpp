#include "stagekit/utility/bytes.hpp"

#include <algorithm>

namespace stagekit {

std::string Reader::text(std::size_t offset) const {
    const ByteView rest = data_.subspan(std::min(offset, data_.size()));
    const auto end = std::ranges::find(rest, std::uint8_t{0});
    if (end == rest.end()) {
        fail("text at {} has no end", offset);
    }
    return {rest.begin(), end};
}

std::string Reader::text(std::size_t offset, std::size_t limit) const {
    const ByteView field = slice(offset, limit);
    return {field.begin(), std::ranges::find(field, std::uint8_t{0})};
}

bool Reader::hasMagic(std::string_view magic) const {
    return data_.size() >= magic.size() &&
           std::ranges::equal(data_.first(magic.size()), magic, [](std::uint8_t a, char b) {
               return a == static_cast<std::uint8_t>(b);
           });
}

void Writer::putFixedText(std::string_view value, std::size_t size, char fill) {
    if (value.size() > size) {
        fail("'{}' is longer than {} bytes", value, size);
    }
    putText(value);
    this->fill(size - value.size(), static_cast<std::uint8_t>(fill));
}

void Writer::align(std::size_t boundary, std::uint8_t value) {
    fill((boundary - size() % boundary) % boundary, value);
}

}  // namespace stagekit
