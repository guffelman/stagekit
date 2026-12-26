#pragma once

#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <string_view>

#include "stagekit/formats/archive.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

class DiscSource;

class Disc {
public:
    explicit Disc(const std::filesystem::path& path);
    ~Disc();

    [[nodiscard]] const std::set<std::string, std::less<>>& files() const { return files_; }
    [[nodiscard]] bool has(std::string_view path) const;
    [[nodiscard]] Bytes read(std::string_view path);
    [[nodiscard]] Archive archive(std::string_view path);

private:
    [[nodiscard]] const std::string* find(std::string_view path) const;

    std::unique_ptr<DiscSource> source_;
    std::set<std::string, std::less<>> files_;
};

}  // namespace stagekit
