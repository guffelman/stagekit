#include "stagekit/formats/surface.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kHeaderSize = 8;
constexpr std::size_t kRowSize = 0x14;
constexpr std::uint32_t kWaterFlag = 1U << 8U;
constexpr std::array<std::uint8_t, 16> kFootsteps{0, 1,  2, 3, 4,  5,  1, 6,
                                                  7, 14, 9, 6, 10, 25, 5, 2};

struct CodeField {
    std::size_t word;
    unsigned shift;
    unsigned bits;
    std::string_view name;
};

constexpr CodeField kExit{0, 0, 6, "exit"};
constexpr CodeField kSpecial{0, 24, 4, "special code"};
constexpr CodeField kMagnet{0, 28, 2, "magnet code"};
constexpr CodeField kWall{1, 8, 4, "wall code"};
constexpr CodeField kMaterial{1, 12, 4, "material"};
constexpr CodeField kVariant{1, 16, 3, "variant"};
constexpr CodeField kGround{1, 19, 5, "ground code"};
constexpr CodeField kCamera{2, 8, 8, "camera code"};

Surface replace(Surface surface, const CodeField& field, unsigned value) {
    const std::uint32_t mask = (1U << field.bits) - 1;
    if (value > mask) {
        fail("surface {} must be 0 to {}, not {}", field.name, mask, value);
    }
    std::uint32_t& code = surface.codes[field.word];
    code = (code & ~(mask << field.shift)) | value << field.shift;
    return surface;
}

}  // namespace

Surface Surface::withExit(unsigned index) const { return replace(*this, kExit, index); }

Surface Surface::withMaterial(unsigned material, unsigned variant) const {
    return replace(replace(*this, kMaterial, material), kVariant, variant);
}

Surface Surface::withGround(unsigned code) const { return replace(*this, kGround, code); }

unsigned Surface::ground() const {
    return codes[kGround.word] >> kGround.shift & ((1U << kGround.bits) - 1);
}

Surface Surface::withWall(unsigned code) const { return replace(*this, kWall, code); }

bool Surface::passes(PassFlag flag) const {
    return (codes[0] & static_cast<std::uint32_t>(flag)) != 0;
}

Surface Surface::withPass(PassFlag flag) const {
    Surface out = *this;
    out.codes[0] |= static_cast<std::uint32_t>(flag);
    return out;
}

Surface Surface::withFlag(SurfaceFlag flag) const {
    Surface out = *this;
    out.codes[0] |= static_cast<std::uint32_t>(flag);
    return out;
}

Surface Surface::withSpecial(unsigned code) const { return replace(*this, kSpecial, code); }

Surface Surface::withMagnet(unsigned code) const { return replace(*this, kMagnet, code); }

Surface Surface::withCamera(unsigned code) const { return replace(*this, kCamera, code); }

Surface Surface::asWater() const {
    Surface out = *this;
    out.water = true;
    return out;
}

Surface Surface::withoutLinks() const {
    Surface out = withExit(kNoExit);
    out.codes[0] |= 0xFFU << 6U;
    out.codes[1] |= 0xFFU;
    out.codes[2] |= 0xFFFFFF00U;
    return out;
}

SurfaceTable SurfaceTable::read(ByteView data) {
    const Reader in(data);
    if (!in.hasMagic("SPLC") || in.at<std::uint16_t>(4) != kRowSize) {
        fail("corrupt surface table");
    }
    SurfaceTable table;
    for (std::size_t index = 0; index < in.at<std::uint16_t>(6); ++index) {
        const std::size_t row = kHeaderSize + index * kRowSize;
        Surface surface;
        for (std::size_t word = 0; word < surface.codes.size(); ++word) {
            surface.codes[word] = in.at<std::uint32_t>(row + word * 4);
        }
        surface.water = (in.at<std::uint32_t>(row + 0x10) & kWaterFlag) != 0;
        table.rows.push_back(surface);
    }
    return table;
}

Bytes SurfaceTable::write(unsigned room) const {
    if (rows.size() > 0xFFFF) {
        fail("a room can have at most 65535 surfaces");
    }
    Writer out;
    out.putText("SPLC");
    out.put<std::uint16_t>(kRowSize);
    out.put<std::uint16_t>(rows.size());
    for (const Surface& surface : rows) {
        for (const std::uint32_t code : surface.codes) {
            out.put<std::uint32_t>(code);
        }
        out.put<std::uint32_t>(room << 20U | (surface.water ? kWaterFlag : 0U) | 0xFFU);
    }
    return out.take();
}

Bytes defaultFootsteps() {
    Bytes out;
    for (const std::uint8_t sound : kFootsteps) {
        out.insert(out.end(), kFootstepVariants, sound);
    }
    return out;
}

}  // namespace stagekit
