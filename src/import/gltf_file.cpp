#include "stagekit/import/gltf_file.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <utility>

#include "formats/gltf.hpp"
#include "stagekit/import/image_file.hpp"
#include "stagekit/utility/base64.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit::importer {
namespace {

constexpr std::size_t kMatrixComponents = 16;
constexpr std::size_t kMostValues = 1U << 22U;

constexpr std::array<std::string_view, 8> kKnownExtensions{
    "KHR_materials_unlit",     "KHR_texture_transform", "KHR_mesh_quantization",
    "KHR_materials_specular",  "KHR_materials_ior",     "KHR_materials_emissive_strength",
    "KHR_materials_clearcoat", "KHR_lights_punctual"};

template <typename T>
T readLittle(ByteView data, std::size_t offset) {
    if (offset + sizeof(T) > data.size()) {
        fail("the glTF file is cut short");
    }
    std::uint64_t raw = 0;
    for (std::size_t index = sizeof(T); index-- > 0;) {
        raw = raw << 8U | data[offset + index];
    }
    if constexpr (std::is_same_v<T, float>) {
        return std::bit_cast<float>(static_cast<std::uint32_t>(raw));
    } else {
        return static_cast<T>(raw);
    }
}

std::string_view textOf(ByteView data) {
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

std::string decodePercent(std::string_view text) {
    std::string out;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (text[at] == '%' && at + 2 < text.size()) {
            unsigned value = 0;
            const char* const end = text.data() + at + 3;
            if (std::from_chars(text.data() + at + 1, end, value, 16).ptr != end) {
                fail("the file name {} is not usable", text);
            }
            out += static_cast<char>(value);
            at += 2;
        } else {
            out += text[at];
        }
    }
    return out;
}

std::size_t componentSize(unsigned type) {
    switch (type) {
        case gltf::kByte:
        case gltf::kUnsignedByte: return 1;
        case gltf::kShort:
        case gltf::kUnsignedShort: return 2;
        case gltf::kUnsignedInt:
        case gltf::kFloat: return 4;
        default: fail("glTF number type {} is not known", type);
    }
}

std::size_t componentCount(const std::string& type) {
    if (type == "MAT4") {
        return kMatrixComponents;
    }
    constexpr std::array<std::string_view, 4> kTypes{"SCALAR", "VEC2", "VEC3", "VEC4"};
    const auto found = std::ranges::find(kTypes, type);
    if (found == kTypes.end()) {
        fail("glTF value shape {} is not supported", type);
    }
    return static_cast<std::size_t>(found - kTypes.begin()) + 1;
}

float readComponent(ByteView data, std::size_t offset, unsigned type, bool normalized) {
    const auto scaled = [&](float value, float max) {
        return normalized ? std::max(value / max, -1.0F) : value;
    };
    switch (type) {
        case gltf::kByte: return scaled(readLittle<std::int8_t>(data, offset), 127);
        case gltf::kUnsignedByte: return scaled(readLittle<std::uint8_t>(data, offset), 255);
        case gltf::kShort: return scaled(readLittle<std::int16_t>(data, offset), 32767);
        case gltf::kUnsignedShort: return scaled(readLittle<std::uint16_t>(data, offset), 65535);
        case gltf::kUnsignedInt: return static_cast<float>(readLittle<std::uint32_t>(data, offset));
        default: return readLittle<float>(data, offset);
    }
}

}  // namespace

bool isEnabled(const Json& extras, const char* key) {
    const auto found = extras.find(key);
    if (found == extras.end()) {
        return true;
    }
    return found->is_boolean() ? found->get<bool>() : found->get<double>() != 0;
}

std::filesystem::path partPath(std::string_view uri) {
    const std::string name = decodePercent(uri);
    return std::u8string(name.begin(), name.end());
}

const Json& list(const Json& object, const char* name) {
    static const Json kEmpty = Json::array();
    const auto found = object.find(name);
    return found == object.end() ? kEmpty : *found;
}

std::vector<std::filesystem::path> modelParts(const std::filesystem::path& path) {
    std::vector<std::filesystem::path> out;
    if (lowerExtension(path) != ".gltf") {
        return out;
    }
    const auto root = parseJson(readText(path), DamagedJson::IsDiscarded);
    if (root.is_discarded()) {
        fail("{} is not a usable glTF file", path.string());
    }
    for (const char* name : {"buffers", "images"}) {
        for (const auto& part : list(root, name)) {
            const std::string uri = part.value("uri", "");
            if (!uri.empty() && !uri.starts_with("data:")) {
                out.push_back(partPath(uri));
            }
        }
    }
    return out;
}

GltfFile::GltfFile(const std::filesystem::path& path) : path_(path), data_(readFile(path)) {
    read();
}

GltfFile::GltfFile(Bytes data, const std::string& name)
    : path_(name), isAlone_(true), data_(std::move(data)) {
    read();
}

void GltfFile::read() {
    if (data_.size() >= 12 && readLittle<std::uint32_t>(data_, 0) == gltf::kMagic) {
        readBinary();
    } else {
        root_ = parseJson(textOf(data_));
    }
    if (!root_.is_object()) {
        fail("this is not a glTF scene");
    }
    checkExtensions();
    const Json& buffers = list(root_, "buffers");
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        if (buffers[index].contains("uri")) {
            buffers_.resize(std::max(buffers_.size(), index + 1));
            buffers_[index] =
                parts_.emplace_back(readUri(buffers[index]["uri"].get_ref<const std::string&>()));
        } else if (index >= buffers_.size()) {
            fail("{} has no data for buffer {}", path_.string(), index);
        }
    }
}

void GltfFile::readBinary() {
    const ByteView data = data_;
    std::size_t at = 12;
    while (at + 8 <= data.size()) {
        const std::size_t size = readLittle<std::uint32_t>(data, at);
        const auto kind = readLittle<std::uint32_t>(data, at + 4);
        if (size > data.size() - at - 8) {
            fail("{} is cut short", path_.string());
        }
        const ByteView chunk = data.subspan(at + 8, size);
        if (kind == gltf::kJsonChunk) {
            root_ = parseJson(textOf(chunk));
        } else if (kind == gltf::kBinChunk) {
            buffers_.push_back(chunk);
        }
        at += 8 + size;
    }
}

void GltfFile::checkExtensions() const {
    for (const Json& name : list(root_, "extensionsRequired")) {
        const auto text = name.get<std::string>();
        if (std::ranges::find(kKnownExtensions, text) == kKnownExtensions.end()) {
            fail("{} needs the glTF extension {}, export it without that option", path_.string(),
                 text);
        }
    }
}

Bytes GltfFile::readUri(const std::string& text) const {
    if (text.starts_with("data:")) {
        return decodeBase64(std::string_view(text).substr(text.find(',') + 1));
    }
    if (isAlone_) {
        fail("{} uses {}, but a scene from memory must hold everything", path_.string(), text);
    }
    const std::filesystem::path relative = partPath(text);
    if (relative.has_root_path()) {
        fail("{} uses {} by its full path, keep it in the scene's folder", path_.string(), text);
    }
    const auto folder =
        std::filesystem::weakly_canonical(std::filesystem::absolute(path_).parent_path());
    const auto file = std::filesystem::weakly_canonical(folder / relative);
    const auto inside = file.lexically_relative(folder);
    if (inside.empty() || *inside.begin() == "..") {
        fail("{} uses {} outside the scene's folder, move it there", path_.string(), text);
    }
    return readFile(file);
}

const Json& GltfFile::item(const char* name, std::size_t index) const {
    const Json& items = list(root_, name);
    if (index >= items.size()) {
        fail("{} refers to {} {}, which is missing", path_.string(), name, index);
    }
    return items[index];
}

ByteView GltfFile::bufferView(std::size_t index) const {
    const Json& entry = item("bufferViews", index);
    const ByteView buffer = buffers_.at(entry.at("buffer").get<std::size_t>());
    const auto offset = entry.value("byteOffset", std::size_t{0});
    const auto size = entry.at("byteLength").get<std::size_t>();
    if (offset > buffer.size() || size > buffer.size() - offset) {
        fail("{} is cut short", path_.string());
    }
    return buffer.subspan(offset, size);
}

GltfFile::AccessorView GltfFile::readAccessor(std::size_t accessor) const {
    const Json& entry = item("accessors", accessor);
    if (entry.contains("sparse") || !entry.contains("bufferView")) {
        fail("{} uses sparse data where a full list is needed", path_.string());
    }
    return readFull(entry);
}

GltfFile::AccessorView GltfFile::readFull(const Json& entry) const {
    AccessorView out = readView(entry, entry.at("count").get<std::size_t>(),
                                entry.at("componentType").get<unsigned>(),
                                componentCount(entry.at("type").get<std::string>()));
    out.normalized = entry.value("normalized", false);
    return out;
}

GltfFile::AccessorView GltfFile::readView(const Json& entry, std::size_t count, unsigned type,
                                          std::size_t components) const {
    const auto view = entry.at("bufferView").get<std::size_t>();
    AccessorView out;
    out.componentType = type;
    out.components = components;
    out.count = count;
    const std::size_t size = componentSize(out.componentType) * out.components;
    out.stride = item("bufferViews", view).value("byteStride", size);
    const ByteView data = bufferView(view);
    const auto offset = entry.value("byteOffset", std::size_t{0});
    if (out.stride < size) {
        fail("{} has numbers that overlap", path_.string());
    }
    if (offset > data.size()) {
        fail("{} is cut short", path_.string());
    }
    const std::size_t room = data.size() - offset;
    if (out.count > 0 && (room < size || out.count - 1 > (room - size) / out.stride)) {
        fail("{} is cut short", path_.string());
    }
    out.data = data.subspan(offset);
    return out;
}

std::size_t GltfFile::readIndex(const AccessorView& in, std::size_t index) const {
    const std::size_t at = index * in.stride;
    switch (in.componentType) {
        case gltf::kUnsignedByte: return readLittle<std::uint8_t>(in.data, at);
        case gltf::kUnsignedShort: return readLittle<std::uint16_t>(in.data, at);
        case gltf::kUnsignedInt: return readLittle<std::uint32_t>(in.data, at);
        default: fail("{} has an index list of the wrong type", path_.string());
    }
}

float GltfFile::component(const AccessorView& in, std::size_t index, std::size_t part) const {
    const std::size_t at = index * in.stride + part * componentSize(in.componentType);
    const float value = readComponent(in.data, at, in.componentType, in.normalized);
    if (!std::isfinite(value)) {
        fail("{} has a value that is not a number", path_.string());
    }
    return value;
}

std::vector<Matrix> GltfFile::matrices(std::size_t accessor) const {
    const AccessorView in = readAccessor(accessor);
    if (in.components != kMatrixComponents) {
        fail("{} has a list of matrices of the wrong type", path_.string());
    }
    std::vector<Matrix> out;
    for (std::size_t index = 0; index < in.count; ++index) {
        const auto column = [&](std::size_t at) {
            return Vec3{component(in, index, at * 4), component(in, index, at * 4 + 1),
                        component(in, index, at * 4 + 2)};
        };
        out.emplace_back(column(0), column(1), column(2), column(3));
    }
    return out;
}

void GltfFile::replaceSome(std::vector<Vec4>& out, const Json& accessor) const {
    const Json& sparse = accessor.at("sparse");
    const auto count = sparse.at("count").get<std::size_t>();
    const Json& places = sparse.at("indices");
    const AccessorView at = readView(places, count, places.at("componentType").get<unsigned>(), 1);
    AccessorView in =
        readView(sparse.at("values"), count, accessor.at("componentType").get<unsigned>(),
                 componentCount(accessor.at("type").get<std::string>()));
    in.normalized = accessor.value("normalized", false);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t place = readIndex(at, index);
        if (place >= out.size()) {
            fail("{} is cut short", path_.string());
        }
        for (std::size_t part = 0; part < in.components; ++part) {
            out[place][part] = component(in, index, part);
        }
    }
}

std::vector<Vec4> GltfFile::vectors(std::size_t accessor) const {
    const Json& entry = item("accessors", accessor);
    if (componentCount(entry.at("type").get<std::string>()) > 4) {
        fail("{} has a list of vectors of the wrong type", path_.string());
    }
    AccessorView in;
    const auto count = entry.at("count").get<std::size_t>();
    if (entry.contains("bufferView")) {
        in = readFull(entry);
    } else if (count > kMostValues) {
        fail("{} has a list of {} values, and it can hold at most {}", path_.string(), count,
             kMostValues);
    }
    std::vector<Vec4> out(count, Vec4{0, 0, 0, 1});
    if (in.count > 0) {
        for (std::size_t index = 0; index < in.count; ++index) {
            for (std::size_t part = 0; part < in.components; ++part) {
                out[index][part] = component(in, index, part);
            }
        }
    }
    if (entry.contains("sparse")) {
        replaceSome(out, entry);
    }
    return out;
}

std::vector<std::size_t> GltfFile::indices(std::size_t accessor) const {
    const AccessorView in = readAccessor(accessor);
    std::vector<std::size_t> out(in.count);
    for (std::size_t index = 0; index < in.count; ++index) {
        out[index] = readIndex(in, index);
    }
    return out;
}

Image GltfFile::image(std::size_t index) const {
    const Json& entry = item("images", index);
    if (entry.contains("bufferView")) {
        return decodeImage(bufferView(entry["bufferView"].get<std::size_t>()));
    }
    return decodeImage(readUri(entry.at("uri").get_ref<const std::string&>()));
}

}  // namespace stagekit::importer
