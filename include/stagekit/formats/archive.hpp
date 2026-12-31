#pragma once

#include <map>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

class Archive {
public:
    using Folder = std::map<std::string, Bytes, std::less<>>;
    using Folders = std::map<std::string, Folder>;

    explicit Archive(std::string root = "archive") : root_(std::move(root)) {}

    [[nodiscard]] static Archive read(ByteView data);
    [[nodiscard]] Bytes write() const;

    void add(const std::string& folder, const std::string& name, Bytes data);
    void replace(std::string_view name, Bytes data);
    [[nodiscard]] const Bytes* find(std::string_view name) const;
    [[nodiscard]] const Bytes& get(std::string_view name) const;
    [[nodiscard]] const std::string& entryName(std::size_t index) const;
    [[nodiscard]] std::size_t entryOf(std::string_view name) const;
    [[nodiscard]] const std::string& root() const { return root_; }
    [[nodiscard]] const Folders& folders() const { return folders_; }
    [[nodiscard]] auto files() const { return folders_ | std::views::values | std::views::join; }

private:
    [[nodiscard]] std::string topFolder() const;

    std::string root_;
    Folders folders_;
    std::vector<std::string> entries_;
};

}  // namespace stagekit
