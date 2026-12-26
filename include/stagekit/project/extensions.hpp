#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stagekit/framework/plugin.hpp"
#include "stagekit/framework/script_modules.hpp"

namespace stagekit {

[[nodiscard]] bool isFromPlugin(std::string_view script);

class Extensions {
public:
    Extensions() = default;
    Extensions(std::filesystem::path root, std::filesystem::path features)
        : root_(std::move(root)), features_(std::move(features)) {}

    [[nodiscard]] const std::filesystem::path& root() const { return root_; }
    [[nodiscard]] std::filesystem::path plugin(std::string_view name) const;
    [[nodiscard]] std::optional<std::filesystem::path> feature(std::string_view name) const;
    [[nodiscard]] std::filesystem::path folder(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> featureNames() const;
    [[nodiscard]] std::vector<Plugin> features() const;

    [[nodiscard]] std::filesystem::path script(const std::filesystem::path& stage,
                                               std::string_view name) const;
    [[nodiscard]] ReadModule reader() const;

    bool operator==(const Extensions&) const = default;

private:
    std::filesystem::path root_;
    std::filesystem::path features_;
};

}  // namespace stagekit
