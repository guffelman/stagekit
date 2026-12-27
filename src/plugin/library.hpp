#pragma once

#include <filesystem>

namespace stagekit {

class Library {
public:
    explicit Library(const std::filesystem::path& file);

    [[nodiscard]] void* find(const char* name) const;

private:
    void* handle_;
};

}  // namespace stagekit
