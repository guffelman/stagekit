#include "game/disc_source.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kDiscMagic = 0xC2339F3D;
constexpr std::size_t kMagicAt = 0x1C;
constexpr const char* kConvertedMarker = ".gcesfa_schema";

class DiscFolder final : public DiscSource {
public:
    explicit DiscFolder(const std::filesystem::path& folder) : root_(folder / "files") {
        const Bytes header = readFile(folder / "sys/boot.bin");
        if (Reader(header).at<std::uint32_t>(kMagicAt) != kDiscMagic) {
            fail("{} is not an unpacked GameCube disc", folder.string());
        }
    }

    [[nodiscard]] Files files() const override {
        Files out;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root_)) {
            if (entry.is_regular_file()) {
                out.insert("/" + entry.path().lexically_relative(root_).generic_string());
            }
        }
        return out;
    }

    [[nodiscard]] Bytes read(const std::string& path) const override {
        return readFile(root_ / path.substr(1));
    }

private:
    std::filesystem::path root_;
};

}  // namespace

std::unique_ptr<DiscSource> openFolder(const std::filesystem::path& folder) {
    if (std::filesystem::exists(folder / kConvertedMarker)) {
        fail("{} holds files already converted for the game, use the disc image", folder.string());
    }
    return std::make_unique<DiscFolder>(folder);
}

}  // namespace stagekit
