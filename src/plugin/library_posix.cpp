#include <dlfcn.h>

#ifdef __linux__
#include <link.h>

#include <cstring>
#endif

#include "plugin/library.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

#ifdef __linux__
template <typename T>
T partAt(const Bytes& data, std::size_t offset) {
    if (offset > data.size() || sizeof(T) > data.size() - offset) {
        fail("it is cut short");
    }
    T out{};
    std::memcpy(&out, data.data() + offset, sizeof(T));
    return out;
}

void requireWhole(const std::filesystem::path& file) {
    const Bytes data = readFile(file);
    const auto header = partAt<ElfW(Ehdr)>(data, 0);
    if (std::memcmp(header.e_ident, ELFMAG, SELFMAG) != 0) {
        fail("it is not a library");
    }
    for (std::size_t index = 0; index < header.e_phnum; ++index) {
        const auto part = partAt<ElfW(Phdr)>(data, header.e_phoff + index * sizeof(ElfW(Phdr)));
        if (part.p_offset > data.size() || part.p_filesz > data.size() - part.p_offset) {
            fail("it is cut short");
        }
    }
}
#else
void requireWhole(const std::filesystem::path&) {}
#endif

void* open(const std::filesystem::path& file) {
    requireWhole(file);
    void* handle = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        fail("{}", dlerror());
    }
    return handle;
}

}  // namespace

Library::Library(const std::filesystem::path& file) {
    try {
        handle_ = open(file);
    } catch (const Error& error) {
        fail("{} does not open: {}", file.filename().string(), error.what());
    }
}

void* Library::find(const char* name) const { return dlsym(handle_, name); }

}  // namespace stagekit
