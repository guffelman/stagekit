#include "formats/model_blocks.hpp"

#include "stagekit/utility/text.hpp"

namespace stagekit::model {

std::size_t arrayField(std::uint32_t attribute) {
    const std::size_t slot =
        attribute - attribute::kPosition + (attribute < attribute::kColor0 ? 0 : 1);
    return 0x0C + slot * 4;
}

std::vector<Block> blocksOf(ByteView file) {
    const Reader in(file);
    if (!in.hasMagic("J3D2bmd3") && !in.hasMagic("J3D2bdl4")) {
        fail("not a J3D version 3 model");
    }
    std::vector<Block> out;
    const std::size_t count = in.at<std::uint32_t>(0x0C);
    std::size_t offset = kFileHeaderSize;
    while (out.size() < count) {
        const std::size_t size = in.at<std::uint32_t>(offset + 4);
        if (size == 0) {
            fail("the model has an empty block");
        }
        out.push_back({in.text(offset, 4), in.slice(offset, size)});
        offset += size;
    }
    return out;
}

Writer beginBlock(std::string_view tag) {
    Writer block;
    block.putText(tag);
    block.put<std::uint32_t>(0);
    return block;
}

Bytes finishBlock(Writer block) {
    block.align(kAlignment);
    block.patch<std::uint32_t>(4, block.size());
    return block.take();
}

std::vector<std::string> readNames(const Reader& block, std::size_t offset) {
    std::vector<std::string> names;
    if (offset == 0) {
        return names;
    }
    const std::size_t count = block.at<std::uint16_t>(offset);
    for (std::size_t index = 0; index < count; ++index) {
        names.push_back(block.text(offset + block.at<std::uint16_t>(offset + 6 + index * 4)));
    }
    return names;
}

Bytes writeNames(const std::vector<std::string>& names) {
    Writer out;
    out.put<std::uint16_t>(names.size());
    out.put<std::uint16_t>(0xFFFF);
    std::size_t offset = 4 + names.size() * 4;
    for (const std::string& name : names) {
        if (offset > 0xFFFF) {
            fail("the model has too many names");
        }
        out.put<std::uint16_t>(nameHash(name));
        out.put<std::uint16_t>(offset);
        offset += name.size() + 1;
    }
    for (const std::string& name : names) {
        out.putText(name);
        out.fill(1);
    }
    return out.take();
}

}  // namespace stagekit::model
