#include <windows.h>

#include <system_error>

#include "plugin/library.hpp"
#include "stagekit/utility/error.hpp"

namespace stagekit {

Library::Library(const std::filesystem::path& file)
    : handle_(LoadLibraryExW(std::filesystem::absolute(file).c_str(), nullptr,
                             LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)) {
    if (handle_ == nullptr) {
        fail("{} does not open: {}", file.filename().string(),
             std::system_category().message(static_cast<int>(GetLastError())));
    }
}

void* Library::find(const char* name) const {
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(handle_), name));
}

}  // namespace stagekit
