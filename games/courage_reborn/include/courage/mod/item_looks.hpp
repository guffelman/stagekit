#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct ItemLooks {
    std::map<std::string, Bytes> overrides;
    std::map<std::string, Bytes> pictures;
};

[[nodiscard]] std::string itemArchive(int number);
[[nodiscard]] std::string itemPicture(int number);
[[nodiscard]] ItemLooks itemLooks(std::string_view items, const std::filesystem::path& assets);

}  // namespace stagekit
