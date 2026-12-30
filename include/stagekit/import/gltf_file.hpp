#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "stagekit/formats/image.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit::importer {

using Json = nlohmann::json;
using Vec4 = std::array<float, 4>;

inline Vec3 toVec3(const Vec4& v) { return {v[0], v[1], v[2]}; }

[[nodiscard]] const Json& list(const Json& object, const char* name);
[[nodiscard]] bool isEnabled(const Json& extras, const char* key);
[[nodiscard]] std::filesystem::path partPath(std::string_view uri);
[[nodiscard]] std::vector<std::filesystem::path> modelParts(const std::filesystem::path& path);

class GltfFile {
public:
    explicit GltfFile(const std::filesystem::path& path);
    GltfFile(Bytes data, const std::string& name);
    GltfFile(const GltfFile&) = delete;
    GltfFile& operator=(const GltfFile&) = delete;

    [[nodiscard]] const Json& root() const { return root_; }
    [[nodiscard]] const Json& item(const char* name, std::size_t index) const;
    [[nodiscard]] std::vector<Vec4> vectors(std::size_t accessor) const;
    [[nodiscard]] std::vector<Matrix> matrices(std::size_t accessor) const;
    [[nodiscard]] std::vector<std::size_t> indices(std::size_t accessor) const;
    [[nodiscard]] Image image(std::size_t index) const;

private:
    struct AccessorView {
        ByteView data;
        std::size_t stride = 0;
        std::size_t components = 0;
        std::size_t count = 0;
        unsigned componentType = 0;
        bool normalized = false;
    };

    void read();
    void readBinary();
    void checkExtensions() const;
    [[nodiscard]] Bytes readUri(const std::string& text) const;
    [[nodiscard]] ByteView bufferView(std::size_t index) const;
    [[nodiscard]] float component(const AccessorView& in, std::size_t index,
                                  std::size_t part) const;
    [[nodiscard]] AccessorView readAccessor(std::size_t accessor) const;
    [[nodiscard]] AccessorView readFull(const Json& entry) const;
    [[nodiscard]] std::size_t readIndex(const AccessorView& in, std::size_t index) const;
    [[nodiscard]] AccessorView readView(const Json& entry, std::size_t count, unsigned type,
                                        std::size_t components) const;
    void replaceSome(std::vector<Vec4>& out, const Json& accessor) const;

    std::filesystem::path path_;
    bool isAlone_ = false;
    Json root_;
    Bytes data_;
    std::vector<Bytes> parts_;
    std::vector<ByteView> buffers_;
};

}  // namespace stagekit::importer
