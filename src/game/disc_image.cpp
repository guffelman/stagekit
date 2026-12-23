#include <siphon.h>

#include "game/disc_source.hpp"
#include "utility/c_memory.hpp"

namespace stagekit {
namespace {

void ignoreLog(void*, const char*) {}

const char* reason(SiphonError error) {
    switch (error) {
        case SIPHON_ERR_FORMAT: return "it is not a GameCube disc image";
        case SIPHON_ERR_CORRUPT: return "it is damaged";
        case SIPHON_ERR_NOT_FOUND: return "the file is not on it";
        default: return "it cannot be read";
    }
}

class DiscImage final : public DiscSource {
public:
    explicit DiscImage(const std::filesystem::path& image)
        : name_(std::filesystem::absolute(image).string()) {
        SiphonDiscInfo info{};
        check(siphon_disc_inspect(name_.c_str(), &info, ignoreLog, nullptr));
        SiphonDisc* disc = nullptr;
        check(siphon_disc_open(name_.c_str(), &disc));
        disc_.reset(disc);
    }

    [[nodiscard]] Files files() const override {
        Files out;
        check(siphon_disc_list(
            disc_.get(),
            [](void* files, const char* path, std::size_t, int isFolder) {
                if (isFolder == 0) {
                    static_cast<Files*>(files)->insert(std::string("/") + path);
                }
            },
            &out));
        return out;
    }

    [[nodiscard]] Bytes read(const std::string& path) const override {
        void* data = nullptr;
        std::size_t size = 0;
        check(siphon_disc_read(disc_.get(), path.c_str() + 1, &data, &size));
        return takeBytes(data, size);
    }

private:
    struct Close {
        void operator()(SiphonDisc* disc) const { siphon_disc_close(disc); }
    };

    void check(SiphonError error) const {
        if (error != SIPHON_OK) {
            fail("cannot use {}: {}", name_, reason(error));
        }
    }

    std::string name_;
    std::unique_ptr<SiphonDisc, Close> disc_;
};

}  // namespace

std::unique_ptr<DiscSource> openImage(const std::filesystem::path& image) {
    if (!std::filesystem::is_regular_file(image)) {
        fail("cannot open {}", image.string());
    }
    return std::make_unique<DiscImage>(image);
}

}  // namespace stagekit
