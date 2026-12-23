#include <algorithm>
#include <array>
#include <span>

#include "formats/model_blocks.hpp"
#include "stagekit/formats/material_fields.hpp"

namespace stagekit::model {
namespace {

enum class Table : std::uint8_t {
    Records,
    Ids,
    Names,
    Indirect,
    CullMode,
    MatColor,
    ColorChanNum,
    ColorChan,
    AmbColor,
    Light,
    TexGenNum,
    TexCoord,
    TexCoord2,
    TexMtx,
    PostTexMtx,
    TexNo,
    TevOrder,
    TevColor,
    TevKColor,
    TevStageNum,
    TevStage,
    TevSwap,
    TevSwapTable,
    Fog,
    AlphaComp,
    Blend,
    ZMode,
    ZCompLoc,
    Dither,
    NbtScale,
};

constexpr std::size_t kTableCount = 30;
constexpr std::size_t kTablesAt = 0x0C;
constexpr std::size_t kIndirectSize = 0x138;

std::size_t tableField(Table table) { return kTablesAt + static_cast<std::size_t>(table) * 4; }

struct Field {
    std::size_t offset;
    std::size_t count;
    std::size_t width;
    Table table;
    std::size_t size;
};

constexpr std::array<Field, 25> kFields{{
    {field::kCullMode, 1, 1, Table::CullMode, 4},
    {field::kColorChanNum, 1, 1, Table::ColorChanNum, 1},
    {field::kTexGenNum, 1, 1, Table::TexGenNum, 1},
    {field::kTevStageNum, 1, 1, Table::TevStageNum, 1},
    {field::kZCompLoc, 1, 1, Table::ZCompLoc, 1},
    {field::kZMode, 1, 1, Table::ZMode, 4},
    {field::kDither, 1, 1, Table::Dither, 1},
    {field::kMatColor, 2, 2, Table::MatColor, 4},
    {field::kColorChan, 4, 2, Table::ColorChan, 8},
    {field::kAmbColor, 2, 2, Table::AmbColor, 4},
    {field::kLight, 8, 2, Table::Light, 0x34},
    {field::kTexCoord, 8, 2, Table::TexCoord, 4},
    {field::kTexCoord2, 8, 2, Table::TexCoord2, 4},
    {field::kTexMtx, 10, 2, Table::TexMtx, 0x64},
    {field::kPostTexMtx, 20, 2, Table::PostTexMtx, 0x64},
    {field::kTevKColor, 4, 2, Table::TevKColor, 4},
    {field::kTevOrder, 16, 2, Table::TevOrder, 4},
    {field::kTevColor, 4, 2, Table::TevColor, 8},
    {field::kTevStage, 16, 2, Table::TevStage, 0x14},
    {field::kTevSwap, 16, 2, Table::TevSwap, 4},
    {field::kTevSwapTable, 4, 2, Table::TevSwapTable, 4},
    {field::kFog, 1, 2, Table::Fog, 0x2C},
    {field::kAlphaComp, 1, 2, Table::AlphaComp, 8},
    {field::kBlend, 1, 2, Table::Blend, 4},
    {field::kNbtScale, 1, 2, Table::NbtScale, 0x10},
}};

class Tables {
public:
    Bytes& operator[](Table table) { return tables_[static_cast<std::size_t>(table)]; }

    std::size_t add(Table table, ByteView value) {
        Bytes& data = (*this)[table];
        const std::size_t size = value.size();
        for (std::size_t at = 0; at < data.size(); at += size) {
            if (std::ranges::equal(ByteView(data).subspan(at, size), value)) {
                return at / size;
            }
        }
        data.insert(data.end(), value.begin(), value.end());
        return data.size() / size - 1;
    }

    [[nodiscard]] Bytes write(std::size_t materials) const {
        Writer block = beginBlock("MAT3");
        block.put<std::uint16_t>(materials);
        block.put<std::uint16_t>(0xFFFF);
        block.fill(kTableCount * 4);
        for (std::size_t index = 0; index < kTableCount; ++index) {
            if (!tables_[index].empty()) {
                block.align(4);
                block.patch<std::uint32_t>(kTablesAt + index * 4, block.size());
                block.putBytes(tables_[index]);
            }
        }
        return finishBlock(std::move(block));
    }

private:
    std::array<Bytes, kTableCount> tables_;
};

std::size_t noIndex(std::size_t width) { return width == 1 ? 0xFF : 0xFFFF; }

void setIndex(Writer& record, std::size_t offset, std::size_t width, std::size_t index,
              const std::string& material) {
    if (index >= noIndex(width)) {
        fail("material {} needs too many distinct settings", material);
    }
    if (width == 1) {
        record.patch<std::uint8_t>(offset, index);
    } else {
        record.patch<std::uint16_t>(offset, index);
    }
}

Bytes packRecord(const Material& material, Tables& tables) {
    Writer record;
    record.putBytes(material.record);
    for (const Field& field : kFields) {
        for (std::size_t index = 0; index < field.count; ++index) {
            const std::size_t offset = field.offset + index * field.width;
            if (const auto found = material.values.find(offset); found != material.values.end()) {
                setIndex(record, offset, field.width, tables.add(field.table, found->second),
                         material.name);
            }
        }
    }
    for (std::size_t slot = 0; slot < kTextureSlots; ++slot) {
        if (const auto texture = material.textures[slot]) {
            Writer number;
            number.put<std::uint16_t>(*texture);
            setIndex(record, field::kTexNo + slot * 2, 2, tables.add(Table::TexNo, number.view()),
                     material.name);
        }
    }
    return record.take();
}

class MaterialReader {
public:
    explicit MaterialReader(const Reader& block)
        : block_(block), names_(readNames(block, offset(Table::Names))) {}

    [[nodiscard]] std::vector<Material> read() const {
        std::vector<Material> out;
        const std::size_t count = block_.at<std::uint16_t>(kCountAt);
        for (std::size_t index = 0; index < count; ++index) {
            out.push_back(readMaterial(index));
        }
        return out;
    }

private:
    [[nodiscard]] std::size_t offset(Table table) const {
        return block_.at<std::uint32_t>(tableField(table));
    }

    [[nodiscard]] Material readMaterial(std::size_t index) const {
        const std::size_t id = block_.at<std::uint16_t>(offset(Table::Ids) + index * 2);
        Material out;
        out.name = index < names_.size() ? names_[index] : std::format("material{}", index);
        std::ranges::copy(
            block_.slice(offset(Table::Records) + id * kMaterialRecordSize, kMaterialRecordSize),
            out.record.begin());
        readValues(out);
        readTextures(out);
        const std::size_t indirect = offset(Table::Indirect);
        if (indirect != 0 && indirect != offset(Table::Names)) {
            const ByteView value = block_.slice(indirect + index * kIndirectSize, kIndirectSize);
            out.indirect.assign(value.begin(), value.end());
        }
        return out;
    }

    void readValues(Material& out) const {
        for (const Field& field : kFields) {
            const std::size_t table = offset(field.table);
            for (std::size_t index = 0; index < field.count; ++index) {
                const std::size_t at = field.offset + index * field.width;
                const auto entry = takeIndex(out, at, field.width);
                if (entry && table != 0) {
                    const ByteView value = block_.slice(table + *entry * field.size, field.size);
                    out.values[at].assign(value.begin(), value.end());
                }
            }
        }
    }

    void readTextures(Material& out) const {
        for (std::size_t slot = 0; slot < kTextureSlots; ++slot) {
            if (const auto entry = takeIndex(out, field::kTexNo + slot * 2, 2)) {
                out.textures[slot] = block_.at<std::uint16_t>(offset(Table::TexNo) + *entry * 2);
            }
        }
    }

    static std::optional<std::size_t> takeIndex(Material& material, std::size_t offset,
                                                std::size_t width) {
        const Reader record(material.record);
        const std::size_t value =
            width == 1 ? record.at<std::uint8_t>(offset) : record.at<std::uint16_t>(offset);
        std::ranges::fill(std::span(material.record).subspan(offset, width), std::uint8_t{0xFF});
        if (value == noIndex(width)) {
            return std::nullopt;
        }
        return value;
    }

    const Reader& block_;
    std::vector<std::string> names_;
};

Bytes packIndirect(const std::vector<Material>& materials) {
    if (std::ranges::all_of(materials, [](const Material& m) { return m.indirect.empty(); })) {
        return {};
    }
    Bytes out;
    for (const Material& material : materials) {
        Bytes value = material.indirect;
        value.resize(kIndirectSize);
        out.insert(out.end(), value.begin(), value.end());
    }
    return out;
}

}  // namespace

std::vector<Material> readMaterials(const Reader& block) { return MaterialReader(block).read(); }

Bytes writeMaterials(const std::vector<Material>& materials) {
    Tables tables;
    Writer ids;
    std::vector<std::string> names;
    for (const Material& material : materials) {
        ids.put<std::uint16_t>(tables.add(Table::Records, packRecord(material, tables)));
        names.push_back(material.name);
    }
    tables[Table::Ids] = ids.take();
    tables[Table::Names] = writeNames(names);
    tables[Table::Indirect] = packIndirect(materials);
    return tables.write(materials.size());
}

}  // namespace stagekit::model

namespace stagekit {

std::uint8_t Material::byte(std::size_t field, std::size_t at) const {
    const auto found = values.find(field);
    if (found == values.end() || at >= found->second.size()) {
        return 0;
    }
    return found->second[at];
}

std::optional<std::size_t> Material::baseTexture() const {
    const std::size_t slot = byte(field::kTevOrder, 1);
    return textures[slot < textures.size() ? slot : 0];
}

}  // namespace stagekit
