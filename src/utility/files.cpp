#include "stagekit/utility/files.hpp"
#include "stagekit/utility/new_file.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <random>

namespace stagekit {
namespace {

struct CloseFile {
    void operator()(std::FILE* file) const { std::fclose(file); }
};
using OpenFile = std::unique_ptr<std::FILE, CloseFile>;

OpenFile createNew(const std::filesystem::path& path) {
#ifdef _WIN32
    return OpenFile(_wfopen(path.c_str(), L"wbx"));
#else
    return OpenFile(std::fopen(path.c_str(), "wbx"));
#endif
}

class Draft {
public:
    explicit Draft(const std::filesystem::path& folder) {
        std::random_device random;
        path_ = folder / std::format(".{:08x}{:08x}.new", random(), random());
        file_ = createNew(path_);
        if (!file_) {
            fail("cannot write into {}", folder.string());
        }
    }
    ~Draft() {
        file_.reset();
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    Draft(const Draft&) = delete;
    Draft& operator=(const Draft&) = delete;

    void replace(const std::filesystem::path& target, ByteView data) {
        const bool written = std::fwrite(data.data(), 1, data.size(), file_.get()) == data.size();
        const bool closed = std::fclose(file_.release()) == 0;
        if (!written || !closed) {
            fail("cannot write {}", target.string());
        }
        std::filesystem::rename(path_, target);
    }

private:
    std::filesystem::path path_;
    OpenFile file_;
};

}  // namespace

Bytes readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        fail("cannot open {}", path.string());
    }
    std::error_code unknown;
    const auto size = std::filesystem::file_size(path, unknown);
    if (unknown) {
        fail("{} is not a readable file", path.string());
    }
    Bytes out(size);
    if (!in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()))) {
        fail("cannot read {}", path.string());
    }
    return out;
}

void writeFile(const std::filesystem::path& path, ByteView data) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out.flush()) {
        fail("cannot write {}", path.string());
    }
}

std::string readText(const std::filesystem::path& path) {
    const Bytes data = readFile(path);
    return {data.begin(), data.end()};
}

void writeText(const std::filesystem::path& path, std::string_view text) {
    writeFile(path, Bytes(text.begin(), text.end()));
}

void replaceFile(const std::filesystem::path& path, ByteView data) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    Draft(path.parent_path()).replace(path, data);
}

bool createFile(const std::filesystem::path& path, ByteView data) {
    std::filesystem::create_directories(path.parent_path());
    OpenFile file = createNew(path);
    if (!file) {
        if (std::filesystem::exists(path)) {
            return false;
        }
        fail("cannot write {}", path.string());
    }
    const bool written = std::fwrite(data.data(), 1, data.size(), file.get()) == data.size();
    if (std::fclose(file.release()) != 0 || !written) {
        std::filesystem::remove(path);
        fail("cannot write {}", path.string());
    }
    return true;
}

void replaceText(const std::filesystem::path& path, std::string_view text) {
    replaceFile(path, Bytes(text.begin(), text.end()));
}

bool isFolderName(std::string_view name) {
    const auto isPlain = [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
               (letter >= '0' && letter <= '9') || letter == '-' || letter == '_';
    };
    return !name.empty() && std::ranges::all_of(name, isPlain);
}

std::filesystem::path safePath(const std::filesystem::path& folder,
                               const std::filesystem::path& name) {
    const bool cutShort = std::ranges::find(name.native(), '\0') != name.native().end();
    if (name.empty() || cutShort || name.has_root_path() ||
        std::ranges::find(name, "..") != name.end()) {
        fail("\"{}\" is not a file inside {}", name.string(), folder.string());
    }
    return folder / name;
}

void requireNoLinks(const std::filesystem::path& folder) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_symlink()) {
            fail("{} is a link to another place, so {} was not copied", entry.path().string(),
                 folder.filename().string());
        }
    }
}

void replaceAll(std::string& text, std::string_view key, std::string_view value) {
    for (std::size_t at = text.find(key); at != std::string::npos;
         at = text.find(key, at + value.size())) {
        text.replace(at, key.size(), value);
    }
}

std::filesystem::path cacheFolder() {
    const char* chosen = std::getenv("STAGEKIT_CACHE");
    return chosen != nullptr ? chosen : STAGEKIT_DEFAULT_CACHE;
}

TemporaryFolder::TemporaryFolder(const std::filesystem::path& parent) {
    std::random_device random;
    do {
        path_ = parent / std::format("stagekit-{:08x}", random());
    } while (!std::filesystem::create_directory(path_));
}

TemporaryFolder::~TemporaryFolder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
}

}  // namespace stagekit
