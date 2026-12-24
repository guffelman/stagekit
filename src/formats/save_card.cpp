#include "stagekit/formats/save_card.hpp"

#include <algorithm>
#include <array>

namespace stagekit {
namespace {

constexpr std::array<std::size_t, 2> kCopies{0x4048, 0x6048};
constexpr std::size_t kSlotSize = 0xA94;
constexpr std::size_t kChecksum = kSlotSize - 8;
constexpr unsigned kSlots = 3;
constexpr std::size_t kReturnStage = 0x58;
constexpr std::size_t kStageLength = 8;
constexpr std::size_t kPlayerName = 0x1B4;
constexpr std::size_t kPlayerLength = 16;

struct Numbers {
    std::size_t offset;
    std::size_t size;
    std::size_t count = 1;
};

constexpr std::array kNumbers{
    Numbers{0x000, 2, 5},   Numbers{0x028, 8},    Numbers{0x034, 4},     Numbers{0x038, 2},
    Numbers{0x040, 4, 3},   Numbers{0x04C, 2},    Numbers{0x064, 4, 3},  Numbers{0x070, 2},
    Numbers{0x080, 4, 3},   Numbers{0x08C, 2},    Numbers{0x0CC, 4, 8},  Numbers{0x11C, 4, 4},
    Numbers{0x16C, 2, 16},  Numbers{0x1A0, 8, 2}, Numbers{0x1B0, 2, 2},  Numbers{0x1E6, 2},
    Numbers{0x5F0, 4, 128}, Numbers{0x944, 4, 5}, Numbers{kChecksum, 8},
};
constexpr std::size_t kStageFlags = 0x1F0;
constexpr std::size_t kStageFlagsSize = 0x20;
constexpr std::size_t kStages = 32;
constexpr std::size_t kStageNumbers = 7;

std::string latinToUtf8(std::string_view text) {
    std::string out;
    for (const char letter : text) {
        const auto code = static_cast<std::uint8_t>(letter);
        if (code < 0x80) {
            out += letter;
        } else {
            out += static_cast<char>(0xC0 | code >> 6);
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }
    return out;
}

bool isIntact(ByteView slot) {
    std::uint32_t sum = 0;
    std::uint32_t inverse = 0;
    for (const std::uint8_t byte : slot.first(kChecksum)) {
        sum += byte;
        inverse += ~std::uint32_t{byte};
    }
    const Reader in(slot);
    return in.at<std::uint32_t>(kChecksum) == sum && in.at<std::uint32_t>(kChecksum + 4) == inverse;
}

void swapNumbers(Bytes& data, const Numbers& numbers) {
    for (std::size_t index = 0; index < numbers.count; ++index) {
        const auto first =
            data.begin() + static_cast<std::ptrdiff_t>(numbers.offset + index * numbers.size);
        std::reverse(first, first + static_cast<std::ptrdiff_t>(numbers.size));
    }
}

}  // namespace

SaveCard SaveCard::read(ByteView file) {
    const Reader in(file);
    if (!in.hasMagic("GZ2")) {
        fail("this is not a Twilight Princess save file");
    }
    SaveCard card;
    for (unsigned slot = 0; slot < kSlots; ++slot) {
        Bytes& kept = card.slots_.emplace_back();
        for (const std::size_t copy : kCopies) {
            const ByteView data = in.slice(copy + slot * kSlotSize, kSlotSize);
            if (isIntact(data)) {
                kept.assign(data.begin(), data.end());
                break;
            }
        }
        if (kept.empty()) {
            continue;
        }
        const Reader game(kept);
        if (std::string player = latinToUtf8(game.text(kPlayerName, kPlayerLength));
            !player.empty()) {
            card.games_.push_back(
                {slot, std::move(player), latinToUtf8(game.text(kReturnStage, kStageLength))});
        }
    }
    return card;
}

Bytes SaveCard::nativeGame(unsigned slot) const {
    if (std::ranges::find(games_, slot, &SavedGame::slot) == games_.end()) {
        fail("there is no saved game in slot {}", slot + 1);
    }
    Bytes data = slots_[slot];
    for (const Numbers& numbers : kNumbers) {
        swapNumbers(data, numbers);
    }
    for (std::size_t stage = 0; stage < kStages; ++stage) {
        swapNumbers(data, {kStageFlags + stage * kStageFlagsSize, 4, kStageNumbers});
    }
    return data;
}

}  // namespace stagekit
