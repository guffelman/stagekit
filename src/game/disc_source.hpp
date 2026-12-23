#pragma once

#include <filesystem>
#include <memory>
#include <set>
#include <string>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

class DiscSource {
public:
    using Files = std::set<std::string, std::less<>>;

    virtual ~DiscSource() = default;

    [[nodiscard]] virtual Files files() const = 0;
    [[nodiscard]] virtual Bytes read(const std::string& path) const = 0;
};

[[nodiscard]] std::unique_ptr<DiscSource> openImage(const std::filesystem::path& image);
[[nodiscard]] std::unique_ptr<DiscSource> openFolder(const std::filesystem::path& folder);

}  // namespace stagekit
