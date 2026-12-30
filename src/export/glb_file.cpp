#include "export/glb_file.hpp"

#include <algorithm>
#include <bit>
#include <limits>

#include "formats/gltf.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/little_endian.hpp"

namespace stagekit::exporter {
namespace {

void putChunk(Writer& out, std::uint32_t kind, ByteView data, std::uint8_t filler) {
    const std::size_t padding = (4 - data.size() % 4) % 4;
    putLittle<std::uint32_t>(out, data.size() + padding);
    putLittle<std::uint32_t>(out, kind);
    out.putBytes(data);
    out.fill(padding, filler);
}

const char* accessorType(std::size_t components) {
    switch (components) {
        case 1: return "SCALAR";
        case 2: return "VEC2";
        case 3: return "VEC3";
        case 4: return "VEC4";
        default: return "MAT4";
    }
}

}  // namespace

GlbFile::GlbFile() : root_{{"asset", {{"version", "2.0"}, {"generator", "stagekit"}}}} {}

std::size_t GlbFile::add(const char* list, Json item) {
    Json& items = root_[list];
    items.push_back(std::move(item));
    return items.size() - 1;
}

std::size_t GlbFile::addBufferView(ByteView data, Target target) {
    data_.resize((data_.size() + 3) / 4 * 4);
    Json view{{"buffer", 0}, {"byteOffset", data_.size()}, {"byteLength", data.size()}};
    if (target != Target::None) {
        view["target"] = target == Target::Indices ? gltf::kElementArrayBuffer : gltf::kArrayBuffer;
    }
    data_.insert(data_.end(), data.begin(), data.end());
    return add("bufferViews", std::move(view));
}

std::size_t GlbFile::addFloats(std::span<const float> values, std::size_t components,
                               Target target) {
    Writer data;
    std::vector<float> low(components, std::numeric_limits<float>::max());
    std::vector<float> high(components, std::numeric_limits<float>::lowest());
    for (std::size_t index = 0; index < values.size(); ++index) {
        putLittle<std::uint32_t>(data, std::bit_cast<std::uint32_t>(values[index]));
        const std::size_t part = index % components;
        low[part] = std::min(low[part], values[index]);
        high[part] = std::max(high[part], values[index]);
    }
    return add("accessors", {{"bufferView", addBufferView(data.view(), target)},
                             {"componentType", gltf::kFloat},
                             {"count", values.size() / components},
                             {"type", accessorType(components)},
                             {"min", low},
                             {"max", high}});
}

std::size_t GlbFile::addJoints(std::span<const std::uint16_t> values) {
    Writer data;
    for (const std::uint16_t value : values) {
        putLittle<std::uint16_t>(data, value);
    }
    return add("accessors", {{"bufferView", addBufferView(data.view(), Target::Vertices)},
                             {"componentType", gltf::kUnsignedShort},
                             {"count", values.size() / 4},
                             {"type", "VEC4"}});
}

std::size_t GlbFile::addIndices(std::span<const std::uint32_t> values) {
    Writer data;
    for (const std::uint32_t value : values) {
        putLittle<std::uint32_t>(data, value);
    }
    return add("accessors", {{"bufferView", addBufferView(data.view(), Target::Indices)},
                             {"componentType", gltf::kUnsignedInt},
                             {"count", values.size()},
                             {"type", "SCALAR"}});
}

std::size_t GlbFile::addImage(const Image& image) {
    return add("images", {{"bufferView", addBufferView(image.png(PngFormat::Rgba), Target::None)},
                          {"mimeType", "image/png"}});
}

void GlbFile::save(const std::filesystem::path& file) {
    root_["buffers"] = Json::array({{{"byteLength", data_.size()}}});
    const std::string text = root_.dump();
    Writer chunks;
    putChunk(chunks, gltf::kJsonChunk, Bytes(text.begin(), text.end()), ' ');
    putChunk(chunks, gltf::kBinChunk, data_, 0);
    Writer out;
    putLittle<std::uint32_t>(out, gltf::kMagic);
    putLittle<std::uint32_t>(out, 2);
    putLittle<std::uint32_t>(out, chunks.size() + 12);
    out.putBytes(chunks.view());
    writeFile(file, out.view());
}

}  // namespace stagekit::exporter
