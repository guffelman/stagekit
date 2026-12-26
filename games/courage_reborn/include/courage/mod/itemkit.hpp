#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace stagekit {

struct BuiltItem {
    std::string name;
    int number = 0;
};

struct BuiltItems {
    std::filesystem::path source;
    std::vector<BuiltItem> items;
};

void createItemMod(const std::filesystem::path& mod, const std::string& name);
[[nodiscard]] BuiltItems buildItems(const std::filesystem::path& mod);

}  // namespace stagekit
